#!/usr/bin/env python3
"""Sign and notarize trusted Mac archives in a temporary, unsynced workspace.

Only the dedicated protected tag job supplies credentials. Never run for PRs.
"""
import argparse
import base64
import json
import os
from pathlib import Path
import secrets
import subprocess
import sys
import tarfile
import tempfile

from release import digest, verify


def run(*args):
    result = subprocess.run(list(map(str, args)), capture_output=True, text=True)
    if result.returncode:
        # Never render a command line containing keychain or certificate passwords.
        raise RuntimeError("Signing operation failed: " + str(args[0]))
    return result.stdout


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input-dir", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    args = parser.parse_args()
    if sys.platform != "darwin":
        raise ValueError("Signing requires macOS")
    required = ("MACOS_CERTIFICATE_P12_BASE64", "MACOS_CERTIFICATE_PASSWORD", "MACOS_SIGNING_IDENTITY",
                "ASC_API_KEY_P8", "ASC_KEY_ID", "ASC_ISSUER_ID")
    if any(not os.environ.get(name) for name in required):
        raise ValueError("Signing is enabled but required protected environment secrets are missing")
    archives = verify(args.input_dir)
    if len(archives) != 2 or any("-macos-" not in name or "-release.tar.gz" not in name for name in archives):
        raise ValueError("Expected two Release archives for one Mac architecture")
    args.output_dir.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="oberin-sign-") as temporary:
        work = Path(temporary)
        keychain = work / "signing.keychain-db"
        certificate = work / "certificate.p12"
        certificate.write_bytes(base64.b64decode(os.environ["MACOS_CERTIFICATE_P12_BASE64"], validate=True))
        api_key = work / "notary-key.p8"
        api_key.write_text(os.environ["ASC_API_KEY_P8"])
        certificate.chmod(0o600)
        api_key.chmod(0o600)
        password = secrets.token_hex(32)
        try:
            run("security", "create-keychain", "-p", password, keychain)
            run("security", "set-keychain-settings", "-lut", "21600", keychain)
            run("security", "unlock-keychain", "-p", password, keychain)
            run("security", "import", certificate, "-k", keychain, "-P",
                os.environ["MACOS_CERTIFICATE_PASSWORD"], "-T", "/usr/bin/codesign")
            run("security", "set-key-partition-list", "-S", "apple-tool:,apple:,codesign:",
                "-s", "-k", password, keychain)
            certificate.unlink()
            for name in archives:
                extracted = work / name.removesuffix(".tar.gz")
                extracted.mkdir()
                with tarfile.open(args.input_dir / name) as archive:
                    archive.extractall(extracted, filter="data")
                apps = list(extracted.rglob("*.app"))
                if len(apps) != 1:
                    raise ValueError("Expected one app per archive")
                app = apps[0]
                run("xattr", "-cr", app)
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
                        os.environ["MACOS_SIGNING_IDENTITY"], "--keychain", keychain, path)
                run("codesign", "--verify", "--deep", "--strict", app)
                submission = work / "submission.zip"
                run("ditto", "-c", "-k", "--keepParent", app, submission)
                result = json.loads(run("xcrun", "notarytool", "submit", submission,
                                        "--key", api_key, "--key-id", os.environ["ASC_KEY_ID"],
                                        "--issuer", os.environ["ASC_ISSUER_ID"], "--wait", "--output-format", "json"))
                if result.get("status") != "Accepted":
                    raise RuntimeError("Apple notarization was not accepted")
                run("xcrun", "stapler", "staple", app)
                run("xcrun", "stapler", "validate", app)
                run("codesign", "--verify", "--deep", "--strict", app)
                run("spctl", "--assess", "--type", "execute", app)
                with tarfile.open(args.output_dir / name, "w:gz") as archive:
                    archive.add(app.parent, arcname=app.parent.name)
            for manifest in args.input_dir.glob("SHA256SUMS-*.txt"):
                manifest_names = [line.split("  ", 1)[1] for line in manifest.read_text().splitlines()]
                (args.output_dir / manifest.name).write_text("".join(
                    f"{digest(args.output_dir / name)}  {name}\n" for name in manifest_names))
        finally:
            if keychain.exists():
                run("security", "delete-keychain", keychain)
    verify(args.output_dir)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, RuntimeError) as error:
        raise SystemExit(str(error))
