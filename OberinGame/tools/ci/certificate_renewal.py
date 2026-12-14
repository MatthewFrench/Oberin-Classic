#!/usr/bin/env python3
"""Check public Mac release certificates and maintain one renewal issue."""
import argparse
from datetime import datetime, timedelta, timezone
import hashlib
import json
import math
import os
from pathlib import Path
import re
import subprocess
import sys
import tarfile
import tempfile
from urllib.request import Request, urlopen

UPSTREAM = "MatthewFrench/Oberin-Classic"
MARKER = "<!-- oberin-macos-certificate-renewal:v1 -->"
TITLE = "Renew the Mac signing certificate"
TAG = r"v(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)"
HEX = r"[0-9a-f]{64}"
MAX_ARCHIVE = 256 * 1024 * 1024


def utc_now():
    return datetime.now(timezone.utc)


def timestamp(value):
    if not isinstance(value, str):
        raise ValueError("Missing certificate timestamp")
    result = datetime.fromisoformat(value.replace("Z", "+00:00"))
    if result.tzinfo is None:
        raise ValueError("Certificate timestamps require a timezone")
    return result.astimezone(timezone.utc)


def command(*args):
    result = subprocess.run(list(map(str, args)), capture_output=True, text=True)
    if result.returncode:
        raise RuntimeError("Certificate verification command failed: " + str(args[0]))
    return result.stdout + result.stderr


def public_json(url):
    request = Request(url, headers={"Accept": "application/vnd.github+json",
                                   "User-Agent": "Oberin-certificate-renewal"})
    with urlopen(request, timeout=60) as response:
        return json.load(response)


def expected_names(tag):
    if not isinstance(tag, str) or not re.fullmatch(TAG, tag):
        raise ValueError("Expected a stable Oberin release tag")
    return {f"Oberin-{role}-{tag[1:]}-macos-{arch}-release.tar.gz"
            for role in ("Client", "Server") for arch in ("arm64", "x86_64")}


def release_assets(release):
    names = expected_names(release.get("tag_name"))
    if release.get("draft") is not False or release.get("prerelease") is not False:
        raise ValueError("Certificate monitoring requires a public stable release")
    if type(release.get("id")) is not int or release["id"] <= 0:
        raise ValueError("Missing release identity")
    assets = [item for item in release.get("assets", []) if item.get("name") in names]
    if len(assets) != 4 or {item["name"] for item in assets} != names:
        raise ValueError("Expected four Mac downloads in the latest release")
    for asset in assets:
        if not isinstance(asset.get("digest"), str) or not re.fullmatch("sha256:" + HEX, asset["digest"]):
            raise ValueError("The GitHub asset is missing its SHA-256 digest")
        if type(asset.get("size")) is not int or not 0 < asset["size"] <= MAX_ARCHIVE:
            raise ValueError("Invalid Mac archive size")
        url = f"https://github.com/{UPSTREAM}/releases/download/{release['tag_name']}/{asset['name']}"
        if asset.get("browser_download_url") != url:
            raise ValueError("Mac archive URL does not match the release")
    return sorted(assets, key=lambda item: item["name"])


def download(asset, path):
    digest = hashlib.sha256()
    size = 0
    request = Request(asset["browser_download_url"], headers={"User-Agent": "Oberin-certificate-renewal"})
    with urlopen(request, timeout=60) as response, path.open("wb") as target:
        while chunk := response.read(1024 * 1024):
            size += len(chunk)
            if size > asset["size"]:
                raise ValueError("Mac archive exceeds the declared size")
            digest.update(chunk)
            target.write(chunk)
    if size != asset["size"] or "sha256:" + digest.hexdigest() != asset["digest"]:
        raise ValueError("Mac archive differs from its GitHub digest or size")


def certificate_info(archive, destination, role):
    with tarfile.open(archive) as bundle:
        members = bundle.getmembers()
        if len(members) > 15000 or sum(member.size for member in members) > 1024 * 1024 * 1024:
            raise ValueError("Unexpected Mac archive contents")
        bundle.extractall(destination, members=members, filter="data")
    app = destination / ("Oberin " + role) / ("Oberin " + role + ".app")
    if not app.is_dir() or app.is_symlink():
        raise ValueError("Missing signed Mac application")
    command("codesign", "--verify", "--deep", "--strict", app)
    details = command("codesign", "--display", "--verbose=2", app)
    if "Authority=Developer ID Application:" not in details or "Timestamp=" not in details:
        raise ValueError("Expected a timestamped Developer ID Application signature")
    prefix = destination / "public-certificate-"
    command("codesign", "--display", "--extract-certificates=" + str(prefix), app)
    output = command("openssl", "x509", "-inform", "DER", "-in", str(prefix) + "0",
                     "-noout", "-enddate", "-fingerprint", "-sha256")
    expiry = re.search(r"^notAfter=(.+)$", output, re.MULTILINE)
    fingerprint = re.search(r"(?i)^sha256 Fingerprint=([0-9a-f:]+)$", output, re.MULTILINE)
    if not expiry or not fingerprint:
        raise ValueError("Could not read the public signing certificate")
    expires = datetime.strptime(expiry[1], "%b %d %H:%M:%S %Y GMT").replace(tzinfo=timezone.utc)
    value = fingerprint[1].replace(":", "").lower()
    if not re.fullmatch(HEX, value):
        raise ValueError("Invalid certificate fingerprint")
    return {"certificate_sha256": value, "expires_at": expires.isoformat()}


def inspect_release():
    if sys.platform != "darwin":
        raise ValueError("Public certificate inspection requires macOS codesign")
    release = public_json(f"https://api.github.com/repos/{UPSTREAM}/releases/latest")
    assets = release_assets(release)
    records = []
    with tempfile.TemporaryDirectory(prefix="oberin-certificate-check-") as directory:
        root = Path(directory)
        for index, asset in enumerate(assets):
            archive = root / asset["name"]
            download(asset, archive)
            extracted = root / str(index)
            extracted.mkdir()
            record = certificate_info(archive, extracted, asset["name"].split("-")[1])
            records.append(dict(name=asset["name"], sha256=asset["digest"][7:], **record))
    report = dict(schema=1, repository=UPSTREAM, release_id=release["id"], tag=release["tag_name"],
                  checked_at=utc_now().isoformat(), assets=records)
    validate_report(report)
    return report


def validate_report(report, now=None):
    now = now or utc_now()
    if report.get("schema") != 1 or report.get("repository") != UPSTREAM:
        raise ValueError("Unrecognized certificate report")
    if type(report.get("release_id")) is not int or report["release_id"] <= 0:
        raise ValueError("Invalid release identity")
    checked = timestamp(report.get("checked_at"))
    if not now - timedelta(hours=48) <= checked <= now + timedelta(minutes=5):
        raise ValueError("Certificate report is stale or from the future")
    assets = report.get("assets", [])
    if len(assets) != 4 or {item.get("name") for item in assets} != expected_names(report.get("tag")):
        raise ValueError("Incomplete public certificate report")
    for asset in assets:
        if not re.fullmatch(HEX, asset.get("sha256", "")) or not re.fullmatch(HEX, asset.get("certificate_sha256", "")):
            raise ValueError("Invalid digest in certificate report")
        timestamp(asset.get("expires_at"))


def renewal_phase(report, now=None):
    expires = min(timestamp(asset["expires_at"]) for asset in report["assets"])
    days = math.ceil((expires - (now or utc_now())).total_seconds() / 86400)
    return next((str(threshold) for threshold in (0, 7, 30, 90) if days <= threshold), "healthy")


def status_key(report, phase):
    certificates = sorted({(asset["certificate_sha256"], asset["expires_at"]) for asset in report["assets"]})
    return hashlib.sha256(json.dumps([phase, certificates], separators=(",", ":")).encode()).hexdigest()


def issue_body(report, phase):
    state = status_key(report, phase)
    when = {"0": "has expired", "7": "expires within 7 days", "30": "expires within 30 days",
            "90": "expires within 90 days", "healthy": "has been replaced in the latest release"}[phase]
    lines = [MARKER, f"<!-- oberin-macos-certificate-state:{state} -->", "",
             f"The Mac release signing certificate {when}.", "",
             f"The monitor checked all four Mac downloads in [{report['tag']}](https://github.com/{UPSTREAM}/releases/tag/{report['tag']}) and verified their GitHub SHA-256 digests.", "",
             "| Mac download | Signing certificate expires (UTC) |", "| --- | --- |"]
    for asset in sorted(report["assets"], key=lambda asset: asset["name"]):
        lines.append(f"| {asset['name']} | {timestamp(asset['expires_at']).strftime('%Y-%m-%d %H:%M')} |")
    if phase != "healthy":
        lines += ["", "Renew the Developer ID Application signing identity, update the certificate secrets in the protected release-signing environment, and run a signed release rehearsal. Publish a release with the renewed identity so this monitor can verify the change.", "",
                  "Existing apps with valid secure timestamps can remain valid after certificate expiration. This reminder concerns the ability to sign future releases."]
    else:
        lines += ["", "The published Mac downloads now use certificates valid beyond the 90-day renewal window. This tracking issue can be closed."]
    lines += ["", "This issue is maintained by the Mac signing certificate check. It updates at the 90-, 30- and 7-day milestones and after certificate changes. It contains only information obtained from public release files and does not read signing credentials."]
    return "\n".join(lines) + "\n"


def github(*args, payload=None):
    result = subprocess.run(["gh", "api", *args], input=json.dumps(payload) if payload is not None else None,
                            capture_output=True, text=True)
    if result.returncode:
        raise RuntimeError("GitHub certificate reminder operation failed")
    return json.loads(result.stdout)


def notify_milestone(number, report, phase):
    """One comment per certificate milestone lets subscribers receive an update."""
    event = f"<!-- oberin-macos-certificate-notice:{status_key(report, phase)} -->"
    endpoint = f"repos/{UPSTREAM}/issues/{number}/comments"
    pages = github(endpoint + "?per_page=100", "--paginate", "--slurp")
    if any(event in (comment.get("body") or "") and comment.get("user", {}).get("login") == "github-actions[bot]"
           for page in pages for comment in page):
        return
    expires = min(timestamp(asset["expires_at"]) for asset in report["assets"]).strftime("%Y-%m-%d %H:%M UTC")
    status = "has expired" if phase == "0" else f"expires within {phase} days"
    body = f"{event}\n\nThe public Mac signing certificate {status}. Its earliest expiry is **{expires}**. Please renew the CI signing identity and publish a release using the replacement certificate."
    github(endpoint, "--method", "POST", "--input", "-", payload={"body": body})


def require_upstream_workflow():
    if (os.environ.get("GITHUB_REPOSITORY") != UPSTREAM or os.environ.get("GITHUB_REF") != "refs/heads/main"
            or os.environ.get("GITHUB_EVENT_NAME") not in ("schedule", "workflow_dispatch")):
        raise ValueError("Issue writes require the upstream scheduled or manual main workflow")


def membership_reminder(*, apply=False):
    """Notify once in the annual reminder window, without querying Apple."""
    month_day = os.environ.get("APPLE_MEMBERSHIP_REMINDER", "")
    if not re.fullmatch(r"[0-9]{2}-[0-9]{2}", month_day):
        raise ValueError("Set APPLE_MEMBERSHIP_REMINDER to an annual MM-DD reminder date")
    # A non-leap year ensures the reminder works every year.
    start = datetime.strptime("2001-" + month_day, "%Y-%m-%d").date()
    today = utc_now().date()
    start = start.replace(year=today.year)
    if today < start:
        start = start.replace(year=today.year - 1)
    if today - start >= timedelta(days=28):
        return "Outside the Apple membership reminder window"

    marker = f"<!-- oberin-membership-check:{start.year} -->"
    endpoint = f"repos/{UPSTREAM}/issues"
    pages = github(endpoint + "?state=all&creator=github-actions%5Bbot%5D&per_page=100",
                   "--paginate", "--slurp")
    if any(not issue.get("pull_request") and issue.get("user", {}).get("login") == "github-actions[bot]"
           and (issue.get("body") or "").startswith(marker) for page in pages for issue in page):
        return "Apple membership reminder already issued this year"
    if not apply:
        return "Would assign an Apple membership reminder to the repository owner"
    require_upstream_workflow()
    owner = UPSTREAM.split("/")[0]
    issue = github(endpoint, "--method", "POST", "--input", "-", payload={
        "title": "Check Apple Developer Program renewal for Mac releases",
        "body": marker + "\n\nPlease check [Apple Developer membership](https://developer.apple.com/account/) "
                "and confirm renewal is on track for Mac releases. Close this reminder when checked. "
                "Keep account and billing details private.",
        "assignees": [owner],
    })
    if not any(person.get("login") == owner for person in issue.get("assignees", [])):
        raise RuntimeError("Membership issue created but GitHub did not confirm assignment")
    return "Apple membership reminder assigned to the repository owner"


def sync_issue(report, *, apply=False):
    validate_report(report)
    phase = renewal_phase(report)
    pages = github(f"repos/{UPSTREAM}/issues?state=all&creator=github-actions%5Bbot%5D&per_page=100",
                   "--paginate", "--slurp")
    matches = [issue for page in pages for issue in page if not issue.get("pull_request")
               and issue.get("user", {}).get("login") == "github-actions[bot]"
               and (issue.get("body") or "").startswith(MARKER)]
    if len(matches) > 1:
        raise ValueError("More than one automated certificate issue exists; resolve duplicates before updating")
    issue = matches[0] if matches else None
    state = "closed" if phase == "healthy" else "open"
    marker = f"<!-- oberin-macos-certificate-state:{status_key(report, phase)} -->"
    if issue is None and state == "closed":
        return "No renewal issue needed"
    if issue and marker in (issue.get("body") or "") and issue.get("state") == state:
        return "Renewal issue already reflects this certificate and milestone"
    payload = dict(title=TITLE, body=issue_body(report, phase))
    endpoint = f"repos/{UPSTREAM}/issues"
    method = "POST"
    if issue:
        if type(issue.get("number")) is not int or issue["number"] <= 0:
            raise ValueError("Invalid renewal issue number")
        endpoint += "/" + str(issue["number"])
        method = "PATCH"
        payload["state"] = state
        payload["state_reason"] = "completed" if state == "closed" else "reopened"
    if not apply:
        return "Would " + ("create" if not issue else "update") + " the renewal issue (" + state + ")"
    require_upstream_workflow()
    if issue and state == "open" and issue.get("state") == "open":
        # Comment first. If the following update fails, the next run can find
        # this notice and retry the update without notifying subscribers twice.
        notify_milestone(issue["number"], report, phase)
    github(endpoint, "--method", method, "--input", "-", payload=payload)
    return "Renewal issue " + ("created" if not issue else "updated") + " (" + state + ")"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    actions = parser.add_subparsers(dest="action", required=True)
    inspect = actions.add_parser("inspect")
    inspect.add_argument("--report", type=Path, required=True)
    sync = actions.add_parser("sync-issue")
    sync.add_argument("--report", type=Path, required=True)
    sync.add_argument("--apply", action="store_true", help="Write the tracking issue from the upstream workflow")
    membership = actions.add_parser("membership")
    membership.add_argument("--apply", action="store_true", help="Assign the annual GitHub reminder when due")
    args = parser.parse_args()
    if args.action == "inspect":
        report = inspect_release()
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + "\n")
        expires = min(timestamp(asset["expires_at"]) for asset in report["assets"])
        print("Verified four public Mac certificates. Earliest expiry " + expires.isoformat())
        print("Renewal phase " + renewal_phase(report))
    elif args.action == "membership":
        print(membership_reminder(apply=args.apply))
    else:
        print(sync_issue(json.loads(args.report.read_text()), apply=args.apply))


if __name__ == "__main__":
    try:
        main()
    except (ValueError, RuntimeError) as error:
        raise SystemExit(str(error))
