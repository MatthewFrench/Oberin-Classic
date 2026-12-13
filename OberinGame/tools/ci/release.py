#!/usr/bin/env python3
"""Validate release inputs; publication and tag pushes are explicit subcommands."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tarfile
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(Path(__file__).resolve().parent))
import github_release
import shipping
REPOSITORY = "MatthewFrench/Oberin-Classic"
PLATFORMS = ("linux-x86_64", "macos-arm64", "macos-x86_64", "windows-x86_64")
TEST_DRIVER_MARKER = b"OBERIN_TEST_COMMAND"
ARCHIVE_READ_CHUNK = 64 * 1024


def command(*args, capture=False):
    result = subprocess.run(list(map(str, args)), cwd=ROOT, check=True,
                            text=True, stdout=subprocess.PIPE if capture else None)
    return result.stdout.strip() if capture else None


def version():
    content = (ROOT / "OberinGame/cmake/OberinVersion.cmake").read_text()
    return re.search(r'set\(OBERIN_APP_VERSION "([0-9]+\.[0-9]+\.[0-9]+)"\)', content)[1]


def validate_tag(tag, expected_version):
    if not re.fullmatch(r"v(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)", tag):
        raise ValueError("Release tags must be stable vMAJOR.MINOR.PATCH versions")
    if tag != "v" + expected_version:
        raise ValueError("Tag must match OberinVersion.cmake")


def trusted_tag(tag):
    validate_tag(tag, version())
    head = command("git", "rev-parse", "HEAD", capture=True)
    tagged = command("git", "rev-parse", "refs/tags/" + tag + "^{commit}", capture=True)
    if head != tagged:
        raise ValueError("Checkout is not the tagged commit")
    command("git", "merge-base", "--is-ancestor", head, "origin/main")


def verify_remote_tag(tag):
    value = json.loads(command("gh", "api", "repos/" + REPOSITORY + "/git/ref/tags/" + tag, capture=True))["object"]
    for _ in range(5):
        if value["type"] == "commit":
            if value["sha"] != command("git", "rev-parse", "HEAD", capture=True):
                raise ValueError("Remote release tag moved after the build")
            return
        if value["type"] != "tag":
            break
        value = json.loads(command("gh", "api", "repos/" + REPOSITORY + "/git/tags/" + value["sha"], capture=True))["object"]
    raise ValueError("Release tag does not resolve to a commit")


def digest(path):
    result = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            result.update(chunk)
    return result.hexdigest()


def check_macos_dependencies(app):
    for path in app.rglob("*"):
        if not path.is_file() or path.is_symlink():
            continue
        with path.open("rb") as stream:
            if stream.read(4) not in (b"\xcf\xfa\xed\xfe", b"\xfe\xed\xfa\xcf", b"\xca\xfe\xba\xbe"):
                continue
        output = command("otool", "-L", path, capture=True)
        for line in output.splitlines():
            if not line.startswith("\t"):
                continue  # universal binaries have a separate header per architecture
            dependency = line.strip().split(" (", 1)[0]
            if not dependency.startswith(("/usr/lib/", "/System/Library/", "@rpath/", "@loader_path/", "@executable_path/")):
                raise ValueError("Package depends on an external development library: " + dependency)


def check_shipping_archive(path, role, platform):
    """Read only the expected executable in bounded chunks, without extraction."""
    component = "Oberin " + role
    if platform.startswith("macos-"):
        executable = f"{component}/{component}.app/Contents/MacOS/{component}"
    else:
        executable = f"{component}/{component}" + (".exe" if platform.startswith("windows-") else "")

    def member_name(name):
        while name.startswith("./"):
            name = name[2:]
        return name

    def scan(stream):
        tail = b""
        for chunk in iter(lambda: stream.read(ARCHIVE_READ_CHUNK), b""):
            combined = tail + chunk
            if TEST_DRIVER_MARKER in combined:
                raise ValueError("Multiplayer test driver found in archive: " + path.name)
            tail = combined[-(len(TEST_DRIVER_MARKER) - 1):]

    matches = 0
    try:
        if path.suffix == ".zip":
            with zipfile.ZipFile(path) as archive:
                for member in archive.infolist():
                    if member_name(member.filename) != executable:
                        continue
                    matches += 1
                    # Unix symlinks can occur in ZIPs despite the Windows target.
                    if member.is_dir() or (member.external_attr >> 16) & 0o170000 == 0o120000:
                        raise ValueError("Archive executable is not a regular file: " + path.name)
                    with archive.open(member) as stream:
                        scan(stream)
        else:
            with tarfile.open(path, mode="r|gz") as archive:
                for member in archive:
                    if member_name(member.name) != executable:
                        continue
                    matches += 1
                    if not member.isfile():
                        raise ValueError("Archive executable is not a regular file: " + path.name)
                    with archive.extractfile(member) as stream:
                        scan(stream)
    except (tarfile.TarError, zipfile.BadZipFile, OSError, EOFError) as error:
        raise ValueError("Cannot inspect archive executable: " + path.name) from error
    if matches != 1:
        raise ValueError("Expected exactly one executable in archive: " + path.name)


def verify(directory, require_all=False):
    manifests = sorted(directory.glob("SHA256SUMS-*.txt"))
    if not manifests:
        raise ValueError("No per-platform checksum manifests found")
    entries = {}
    executables = {}
    seen_platforms = set()
    for manifest in manifests:
        platform = manifest.name.removeprefix("SHA256SUMS-").removesuffix(".txt")
        if platform not in PLATFORMS:
            raise ValueError("Unexpected platform: " + platform)
        seen_platforms.add(platform)
        expected = {f"Oberin-{role}-{version()}-{platform}-release." +
                    ("zip" if platform.startswith("windows") else "tar.gz") for role in ("Client", "Server")}
        found = set()
        for line in manifest.read_text().splitlines():
            match = re.fullmatch(r"([0-9a-f]{64})  ([A-Za-z0-9_.-]+)", line)
            if not match:
                raise ValueError("Malformed checksum entry")
            checksum, name = match.groups()
            if name in entries or not name.startswith("Oberin-") or not name.endswith((".zip", ".tar.gz")):
                raise ValueError("Duplicate or unexpected archive: " + name)
            path = directory / name
            if path.is_symlink() or not path.is_file() or digest(path) != checksum:
                raise ValueError("Missing archive or checksum mismatch: " + name)
            entries[name] = checksum
            found.add(name)
        if require_all and found != expected:
            raise ValueError("Incorrect release assets for " + platform)
        debug_expected = {name.replace("-release.", "-debug.") for name in expected}
        if not require_all and found != expected and found != debug_expected:
            raise ValueError("Expected one matching client/server archive pair for " + platform)
        for name in found:
            executables[name] = (name.split("-")[1], platform)
    if require_all and seen_platforms != set(PLATFORMS):
        raise ValueError("All four platform packages are required before publication")
    archives = {p.name for p in directory.iterdir() if p.name.endswith((".zip", ".tar.gz"))}
    if archives != set(entries):
        raise ValueError("Unlisted archives in output directory")
    # Both local verification and the publishing job inspect the downloaded
    # executable bytes. Matching checksums cannot make a test build distributable.
    for name, (role, platform) in executables.items():
        check_shipping_archive(directory / name, role, platform)
    # Verify the shipped bytes in an unsynced directory, not a File Provider tree.
    if sys.platform == "darwin":
        for name in entries:
            if "-macos-" not in name:
                continue
            with tempfile.TemporaryDirectory(prefix="oberin-verify-") as temporary:
                with tarfile.open(directory / name) as archive:
                    archive.extractall(temporary, filter="data")
                apps = list(Path(temporary).rglob("*.app"))
                if len(apps) != 1:
                    raise ValueError("Expected exactly one app per Mac archive")
                command("codesign", "--verify", "--deep", "--strict", apps[0])
                check_macos_dependencies(apps[0])
    return entries


def require_public_actions():
    repo = json.loads(command("gh", "api", "repos/" + REPOSITORY, capture=True))
    settings = json.loads(command("gh", "api", "repos/" + REPOSITORY + "/actions/permissions", capture=True))
    if repo["private"] or not settings["enabled"]:
        raise ValueError("Publication requires a public repository with Actions explicitly enabled")


def check_source(root):
    """A public tag exposes the tracked tree as well as the downloadable assets."""
    game = root / "OberinGame"
    fonts = game / "assets/fonts"
    if (fonts / "Geneva.ttf").exists() or any((root / "legacy/macos9").rglob("*.zip")):
        raise ValueError("Use the reviewed community export for public builds. See Documentation/COMMUNITY_SOURCE.md")
    inventory = {**shipping.FONT_HASHES, **{"licenses/" + name: value
                                           for name, value in shipping.FONT_NOTICE_HASHES.items()}}
    actual = {p.relative_to(fonts).as_posix() for p in fonts.rglob("*")
              if p.suffix.lower() in (".ttf", ".otf", ".ttc")}
    if actual != set(shipping.FONT_HASHES):
        raise ValueError("Missing or unexpected community font files")
    for name, expected in inventory.items():
        path = fonts / name
        if path.is_symlink() or not path.is_file() or digest(path) != expected:
            raise ValueError("Missing or unexpected community font or notice: " + name)


def release_notes(tag, repo, signed=False):
    validate_tag(tag, version())
    if not re.fullmatch(r"[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+", repo):
        raise ValueError("Invalid repository name")
    url = f"https://github.com/{repo}/releases/download/{tag}"

    def download(role, platform):
        ext = "zip" if platform.startswith("windows") else "tar.gz"
        return f"[{role}]({url}/Oberin-{role}-{tag[1:]}-{platform}-release.{ext})"

    systems = (("Apple silicon Mac · macOS 26+", "macos-arm64"),
               ("Intel Mac · macOS 26+", "macos-x86_64"),
               ("Windows 11 · x64", "windows-x86_64"),
               ("Linux · Ubuntu 24.04-compatible x86-64", "linux-x86_64"))
    table = "\n".join(f"| {label} | {download('Client', platform)} | {download('Server', platform)} |"
                      for label, platform in systems)
    mac = ("The Mac apps are Developer ID signed and notarized." if signed else
           "The Mac apps have local signatures only. They are not notarized and Gatekeeper may block them.")
    return f"""## Play Oberin Classic

**Joining a world?** Download the **Client** for your computer. Graphics, audio, fonts and game data are included. No compiler or source checkout is required.

| Your computer | Play | Host a world |
| --- | --- | --- |
{table}

### Start playing

1. Extract the archive and keep the entire folder together. On macOS open `Oberin Client.app`. On Windows open `Oberin Client.exe`. On Linux run `./launch-oberin-client.sh` from the extracted folder.
2. **Local Server** is selected by default on a first run. Start the matching server on this computer before connecting. For a remote world or custom address, choose **Other** and enter the host supplied by its operator. Use a separate password for each test world.
3. Select **Create a Character** if your host allows new accounts, or sign in with an existing character.

### Start a world on your computer

New worlds accept character creation immediately. The server includes the world map, guild halls, saved containers, respawning chest definitions and game settings. Upgrading preserves your existing registration setting and saved data.

Download and extract the matching **Server** too. In the server folder open `Start Local World.command` on Mac, `Start Local World.cmd` on Windows, or run `./start-local-world.sh` on Linux. Leave it running, then select **Local Server** in the client. This launcher accepts connections from this computer only and stores your world outside the application folder.

### Installation and verification

{mac} Windows packages include the Visual C++ runtime and are not Authenticode signed. Linux requires a compatible desktop environment and system libraries.

Each folder includes **README.txt** and **Legal**. [SHA-256 checksums]({url}/SHA256SUMS.txt) cover all eight downloads. See [the Mac launch FAQ](https://github.com/{repo}/blob/{tag}/Documentation/FAQ.md), [the player guide](https://github.com/{repo}/blob/{tag}/Documentation/FIRST_STEPS.md) or [hosting instructions](https://github.com/{repo}/blob/{tag}/HOSTING.md) for more help.
"""


def assemble(directory, *, tag, repo, signed=False):
    """Exercise the same checks for a rehearsal, draft and tagged release."""
    validate_tag(tag, version())
    entries = verify(directory, require_all=True)
    for name in sorted(entries):
        role = name.split("-")[1]
        platform = next(p for p in PLATFORMS if f"-{p}-" in name)
        shipping.check_bundle(directory / name, role, platform)
    sums = directory / "SHA256SUMS.txt"
    sums.write_text("".join(f"{entries[name]}  {name}\n" for name in sorted(entries)), encoding="ascii")
    notes = directory / "RELEASE_NOTES.md"
    notes.write_text(release_notes(tag, repo, signed), encoding="utf-8")
    return notes, [directory / name for name in sorted(entries)] + [sums]


def publish_gate(tag):
    if (os.environ.get("GITHUB_REPOSITORY") != REPOSITORY or
            os.environ.get("GITHUB_EVENT_NAME") != "push" or
            os.environ.get("GITHUB_REF") != "refs/tags/" + tag):
        raise ValueError("Publishing is restricted to trusted repository tag-push jobs")
    trusted_tag(tag)
    verify_remote_tag(tag)
    repo = json.loads(command("gh", "api", "repos/" + REPOSITORY, capture=True))
    if repo["private"]:
        raise ValueError("Refusing to publish while private")
    check_source(ROOT)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("operation", choices=("verify", "check-source", "check-tag", "tag",
                                               "assemble", "draft", "publish"))
    parser.add_argument("--directory", type=Path, default=ROOT / "dist/archives/release")
    parser.add_argument("--tag")
    args = parser.parse_args()
    if args.operation == "verify":
        print("Verified archives:", ", ".join(verify(args.directory)))
        return
    if args.operation == "check-source":
        check_source(ROOT)
        return
    tag = args.tag or (os.environ.get("GITHUB_REF_NAME", "") if args.operation == "publish"
                       else "v" + version())
    validate_tag(tag, version())
    if args.operation == "check-tag":
        trusted_tag(tag)
        check_source(ROOT)
        return
    if args.operation == "tag":
        if not args.tag:
            raise ValueError("An explicit --tag is required")
        require_public_actions()
        check_source(ROOT)
        if command("git", "status", "--porcelain", capture=True):
            raise ValueError("Commit or preserve local changes before tagging")
        if command("git", "branch", "--show-current", capture=True) != "main":
            raise ValueError("Create release tags from main")
        remote = command("git", "ls-remote", "origin", "refs/heads/main", capture=True).split()[0]
        if remote != command("git", "rev-parse", "HEAD", capture=True):
            raise ValueError("Local main must match remote main")
        command("git", "tag", "-a", tag, "-m", "Oberin " + tag)
        command("git", "push", "origin", "refs/tags/" + tag)
        return

    publish = args.operation == "publish"
    repo = REPOSITORY
    if publish:
        publish_gate(tag)
    elif args.operation == "assemble":
        repo = os.environ.get("GITHUB_REPOSITORY", REPOSITORY)
    elif os.environ.get("GITHUB_ACTIONS") == "true":
        raise ValueError("Local draft creation is disabled in Actions")

    notes, assets = assemble(args.directory, tag=tag, repo=repo,
                             signed=publish and os.environ.get("MACOS_NOTARIZED") == "true")
    if args.operation == "assemble":
        print("Verified eight player and host packages. Preview:", notes)
        return

    target = command("git", "rev-parse", "HEAD", capture=True)
    if not publish:
        if command("git", "status", "--porcelain", capture=True):
            raise ValueError("A local draft requires a clean checkout")
        remote = json.loads(command("gh", "api", "repos/" + repo + "/commits/main", capture=True))
        if target != remote["sha"]:
            raise ValueError("A local draft must target the current upstream main commit")
        refs = json.loads(command("gh", "api", "repos/" + repo + "/git/matching-refs/tags/" + tag,
                                  capture=True))
        if any(ref["ref"] == "refs/tags/" + tag for ref in refs):
            verify_remote_tag(tag)
    print(github_release.sync_draft(repo=repo, tag=tag, target=target,
                                    title="Oberin Classic " + tag, notes_path=notes,
                                    assets=assets, publish=publish,
                                    before_publish=(lambda: publish_gate(tag)) if publish else None))


if __name__ == "__main__":
    try:
        main()
    except (ValueError, RuntimeError, subprocess.CalledProcessError) as error:
        raise SystemExit(str(error))
