"""Choose a version and a release policy once for a whole native workflow run."""
from dataclasses import dataclass
import json
import os
from pathlib import Path
import re
import subprocess

import release_notes

UPSTREAM = "MatthewFrench/Oberin-Classic"
ROOT = Path(__file__).resolve().parents[3]
VERSION_FILE = ROOT / "OberinGame/cmake/OberinVersion.cmake"


def version_numbers(value):
    if not re.fullmatch(release_notes.TAG, "v" + value):
        raise ValueError("Expected a stable MAJOR.MINOR.PATCH version")
    return tuple(map(int, value.split(".")))


def source_version():
    return re.search(r'set\(OBERIN_APP_VERSION "([0-9.]+)"\)', VERSION_FILE.read_text())[1]


def effective_version():
    value = os.environ.get("OBERIN_RELEASE_VERSION") or source_version()
    version_numbers(value)
    return value


def run(*args):
    return subprocess.check_output(args, cwd=ROOT, text=True).strip()


def upstream_main():
    return (os.environ.get("GITHUB_REPOSITORY") == UPSTREAM and
            os.environ.get("GITHUB_REF") == "refs/heads/main")


def checked_head():
    head = run("git", "rev-parse", "HEAD")
    if head != os.environ.get("GITHUB_SHA"):
        raise ValueError("Release checkout differs from the workflow commit")
    run("git", "merge-base", "--is-ancestor", head, "origin/main")
    return head


def release_version(head):
    """Use the source version as a floor. Never recycle an existing tag."""
    pages = json.loads(run("gh", "api", "--paginate", "--slurp",
                           f"repos/{UPSTREAM}/releases?per_page=100"))
    releases = [r for page in pages for r in page if re.fullmatch(release_notes.TAG, r["tag_name"])]
    stable = [r["tag_name"] for r in releases if not r["draft"] and not r["prerelease"]]
    latest = max(stable, key=lambda tag: version_numbers(tag[1:]), default="")
    floor = version_numbers(source_version())
    previous = None
    if latest:
        previous = run("git", "rev-parse", "--verify", f"refs/tags/{latest}^{{commit}}")
        if previous != head:
            # Reject a stale retry or a divergence from the published release line.
            run("git", "merge-base", "--is-ancestor", previous, head)
        major, minor, patch = version_numbers(latest[1:])
        floor = max(floor, (major, minor, patch + 1))
    # A failed upload may have reserved this version. Never resume a draft
    # belonging to a different commit, or overwrite an existing prerelease.
    occupied = {version_numbers(r["tag_name"][1:]) for r in releases
                if r["prerelease"] or (r["draft"] and r.get("target_commitish") != head)}
    while floor in occupied:
        major, minor, patch = floor
        floor = (major, minor, patch + 1)
    return ".".join(map(str, floor)), latest, previous == head


@dataclass(frozen=True)
class Plan:
    release_build: bool = False
    sign_macos: bool = False
    publish: bool = False
    release_version: str = ""
    previous_tag: str = ""


def plan():
    event = os.environ.get("GITHUB_EVENT_NAME")
    manual = event == "workflow_dispatch"
    signed_preview = manual and os.environ.get("SIGNED_PREVIEW") == "true"
    if signed_preview and not upstream_main():
        raise ValueError("A signed preview requires the upstream main branch")
    if manual and not signed_preview and os.environ.get("MANUAL_RELEASE_BUILD") != "true":
        return Plan()
    if not upstream_main():
        return Plan(release_build=manual)
    if event not in ("push", "workflow_dispatch"):
        return Plan()
    head = checked_head()
    if not manual and not release_notes.is_merge(UPSTREAM, head):
        print("Direct push to main. Running checks without publishing.")
        return Plan()
    version, previous, published = release_version(head)
    if published and not manual:
        print("This merge is already released. Leaving all downloads intact.")
        return Plan()
    if not manual and run("git", "tag", "--list", "v" + version):
        raise ValueError("The next release tag is already in use")
    return Plan(True, not manual or signed_preview, not manual, version, previous)


if __name__ == "__main__":
    result = plan()
    with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as output:
        for key, value in vars(result).items():
            print(f"{key}={str(value).lower()}", file=output)
    print(result)
