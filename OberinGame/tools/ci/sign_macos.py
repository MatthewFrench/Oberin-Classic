#!/usr/bin/env python3
"""Sign and notarize trusted Mac archives in a temporary, unsynced workspace.

Protected tag jobs supply credentials. Local runs can opt into an existing
Developer ID identity and notarytool keychain profile. Never run for PRs.
"""
import argparse
import base64
import json
import os
from pathlib import Path
import re
import secrets
import subprocess
import sys
import tarfile
import tempfile

from release import digest, verify


def execute(*args, operation):
    try:
        return subprocess.run(list(map(str, args)), capture_output=True, text=True)
    except OSError:
        raise RuntimeError(operation + " could not start") from None


def run(*args, operation="Signing operation"):
    result = execute(*args, operation=operation)
    if result.returncode:
        # Command lines and tool output can contain credentials or private paths.
        raise RuntimeError(f"{operation} failed (exit {result.returncode})")
    return result.stdout


def local_signing_identity(identity):
    """Resolve one valid Developer ID Application identity without exporting it."""
    if not identity.startswith("Developer ID Application: "):
        raise ValueError("Local signing requires an exact Developer ID Application identity")
    output = run("security", "find-identity", "-v", "-p", "codesigning",
                 operation="Checking the existing signing identity")
    matches = re.findall(r'^\s*\d+\) ([0-9A-Fa-f]{40}) "([^"\n]+)"\s*$', output, re.MULTILINE)
    fingerprints = {fingerprint for fingerprint, name in matches if name == identity}
    if len(fingerprints) != 1:
        raise ValueError("Expected one valid matching Developer ID Application identity in the keychain")
    return fingerprints.pop()


def notarize(submission, authentication):
    result = execute("xcrun", "notarytool", "submit", submission, *authentication,
                     "--wait", "--output-format", "json", operation="Apple notarization submission")
    try:
        response = json.loads(result.stdout)
    except (TypeError, ValueError):
        response = {}
    if not isinstance(response, dict):
        response = {}
    if result.returncode == 0 and response.get("status") == "Accepted":
        return
    details = []
    status = response.get("status")
    if status in ("Accepted", "Invalid", "Rejected", "In Progress"):
        details.append("status " + status)
    identifier = response.get("id")
    if isinstance(identifier, str) and re.fullmatch(
            r"[0-9a-fA-F]{8}(?:-[0-9a-fA-F]{4}){3}-[0-9a-fA-F]{12}", identifier):
        details.append("submission " + identifier)
    if result.returncode:
        details.append(f"exit {result.returncode}")
    suffix = " (" + ", ".join(details) + ")" if details else ""
    raise RuntimeError("Apple notarization was not accepted" + suffix)


def find_app(directory):
    apps = list(directory.rglob("*.app"))
    if len(apps) != 1:
        raise ValueError("Expected one app per archive")
    return apps[0]


def verify_final_archive(path):
    """Assess the actual shipped bytes after packaging, including the ticket."""
    with tempfile.TemporaryDirectory(prefix="oberin-signed-verify-") as temporary:
        extracted = Path(temporary)
        with tarfile.open(path) as archive:
            archive.extractall(extracted, filter="data")
        app = find_app(extracted)
        run("codesign", "--verify", "--deep", "--strict", app,
            operation="Verifying the archived app signature")
        run("xcrun", "stapler", "validate", app,
            operation="Verifying the archived app notarization ticket")
        run("spctl", "--assess", "--type", "execute", app,
            operation="Gatekeeper assessment of the archived app")


def sign_app(app, identity, keychain=None):
    """Sign an extracted distribution copy, working from nested code outwards."""
    run("xattr", "-cr", app, operation="Clearing app metadata before signing")
    # Sign Mach-O leaves, nested bundles/frameworks, then the main app.
    macho_magic = {b"\xfe\xed\xfa\xce", b"\xce\xfa\xed\xfe", b"\xfe\xed\xfa\xcf",
                   b"\xcf\xfa\xed\xfe", b"\xca\xfe\xba\xbe", b"\xbe\xba\xfe\xca"}
    leaves = []
    for path in app.rglob("*"):
        if path.is_file() and not path.is_symlink():
            with path.open("rb") as stream:
                if stream.read(4) in macho_magic:
                    leaves.append(path)
    containers = sorted((p for p in app.rglob("*") if p.is_dir() and not p.is_symlink()
                         and p.suffix in (".bundle", ".framework", ".app")),
                        key=lambda p: len(p.parts), reverse=True)
    for path in leaves + containers + [app]:
        run("codesign", "--force", "--options", "runtime", "--timestamp", "--sign",
            identity, *(("--keychain", keychain) if keychain else ()), path,
            operation="Signing bundled code")
    run("codesign", "--verify", "--deep", "--strict", app,
        operation="Verifying the signed app")


def notarize_and_package(app, work, authentication, destination):
    """Submit a single signed app, staple its ticket and repackage its enclosing folder."""
    submission = work / (app.stem + ".zip")
    run("ditto", "-c", "-k", "--keepParent", app, submission,
        operation="Preparing the notarization archive")
    notarize(submission, authentication)
    run("xcrun", "stapler", "staple", app, operation="Stapling the notarization ticket")
    run("xcrun", "stapler", "validate", app, operation="Validating the notarization ticket")
    run("codesign", "--verify", "--deep", "--strict", app,
        operation="Verifying the stapled app signature")
    run("spctl", "--assess", "--type", "execute", app,
        operation="Gatekeeper assessment of the stapled app")
    with tarfile.open(destination, "w:gz") as archive:
        archive.add(app.parent, arcname=app.parent.name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input-dir", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    parser.add_argument("--identity", help="Existing Developer ID Application identity for a local run")
    parser.add_argument("--keychain-profile", help="Existing notarytool keychain profile for a local run")
    args = parser.parse_args()
    if (args.identity is None) != (args.keychain_profile is None):
        parser.error("--identity and --keychain-profile must be supplied together")
    if sys.platform != "darwin":
        raise ValueError("Signing requires macOS")
    local = args.identity is not None
    if local:
        if any(os.environ.get(name, "").lower() not in ("", "0", "false", "no")
               for name in ("CI", "GITHUB_ACTIONS")):
            raise ValueError("Existing keychain signing is available only for local runs outside CI")
        if not args.keychain_profile.strip():
            raise ValueError("The existing notarytool keychain profile must not be empty")
        identity = local_signing_identity(args.identity)
    else:
        required = ("MACOS_CERTIFICATE_P12_BASE64", "MACOS_CERTIFICATE_PASSWORD", "MACOS_SIGNING_IDENTITY",
                    "ASC_API_KEY_P8", "ASC_KEY_ID", "ASC_ISSUER_ID")
        if any(not os.environ.get(name) for name in required):
            raise ValueError("Signing is enabled but required protected environment secrets are missing")
        identity = os.environ["MACOS_SIGNING_IDENTITY"]
    if args.input_dir.resolve() == args.output_dir.resolve():
        raise ValueError("Signed output must use a different directory from the input archives")
    archives = verify(args.input_dir)
    if len(archives) != 2 or any("-macos-" not in name or "-release.tar.gz" not in name for name in archives):
        raise ValueError("Expected two Release archives for one Mac architecture")
    args.output_dir.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="oberin-sign-") as temporary:
        work = Path(temporary)
        keychain = None if local else work / "signing.keychain-db"
        try:
            if local:
                authentication = ("--keychain-profile", args.keychain_profile)
            else:
                certificate = work / "certificate.p12"
                certificate.write_bytes(base64.b64decode(os.environ["MACOS_CERTIFICATE_P12_BASE64"], validate=True))
                api_key = work / "notary-key.p8"
                api_key.write_text(os.environ["ASC_API_KEY_P8"])
                certificate.chmod(0o600)
                api_key.chmod(0o600)
                password = secrets.token_hex(32)
                run("security", "create-keychain", "-p", password, keychain,
                    operation="Creating the temporary signing keychain")
                run("security", "set-keychain-settings", "-lut", "21600", keychain,
                    operation="Configuring the temporary signing keychain")
                run("security", "unlock-keychain", "-p", password, keychain,
                    operation="Unlocking the temporary signing keychain")
                run("security", "import", certificate, "-k", keychain, "-P",
                    os.environ["MACOS_CERTIFICATE_PASSWORD"], "-T", "/usr/bin/codesign",
                    operation="Importing the protected signing certificate")
                run("security", "set-key-partition-list", "-S", "apple-tool:,apple:,codesign:",
                    "-s", "-k", password, keychain, operation="Authorizing the temporary signing keychain")
                certificate.unlink()
                authentication = ("--key", api_key, "--key-id", os.environ["ASC_KEY_ID"],
                                  "--issuer", os.environ["ASC_ISSUER_ID"])
            for name in archives:
                extracted = work / name.removesuffix(".tar.gz")
                extracted.mkdir()
                with tarfile.open(args.input_dir / name) as archive:
                    archive.extractall(extracted, filter="data")
                app = find_app(extracted)
                sign_app(app, identity, keychain)
                notarize_and_package(app, work, authentication, args.output_dir / name)
            for manifest in args.input_dir.glob("SHA256SUMS-*.txt"):
                manifest_names = [line.split("  ", 1)[1] for line in manifest.read_text().splitlines()]
                (args.output_dir / manifest.name).write_text("".join(
                    f"{digest(args.output_dir / name)}  {name}\n" for name in manifest_names))
        finally:
            if keychain is not None and keychain.exists():
                unwinding = sys.exc_info()[0] is not None
                try:
                    run("security", "delete-keychain", keychain,
                        operation="Removing the temporary signing keychain")
                except RuntimeError:
                    if not unwinding:
                        raise
                    print("Temporary signing keychain removal failed during cleanup", file=sys.stderr)
    verify(args.output_dir)
    for name in archives:
        verify_final_archive(args.output_dir / name)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, RuntimeError) as error:
        raise SystemExit(str(error))
