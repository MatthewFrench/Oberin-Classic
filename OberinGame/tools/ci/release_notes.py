"""Build release changes from main's history and public pull request metadata.

Use a complete checkout of the release history. GitHub Actions needs contents
and pull-requests read permissions, with GH_TOKEN available to the gh CLI.
Only commit subjects, PR titles, labels and numbers enter the changelog.
"""
import html
import json
from pathlib import Path
import re
import subprocess
import unicodedata

ROOT = Path(__file__).resolve().parents[3]
SHA = r"(?:[0-9a-f]{40}|[0-9a-f]{64})"
TAG = r"v(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)"
GROUPS = ("Breaking changes", "Features and improvements", "Fixes", "Documentation",
          "Build and maintenance", "Other changes")
CONVENTIONAL = re.compile(r"^(feat|fix|docs|perf|refactor|build|ci|test|chore|style|revert)"
                          r"(?:\([^\r\n)]+\))?(!)?:\s*(.+)$", re.IGNORECASE)


def _run(*arguments):
    try:
        result = subprocess.run(arguments, cwd=ROOT, text=True, capture_output=True,
                                timeout=90, check=False)
    except (OSError, subprocess.TimeoutExpired):
        raise RuntimeError("Could not read release history or pull requests") from None
    if result.returncode:
        # Avoid publishing raw command output or credential-related diagnostics.
        raise RuntimeError("Could not read release history or pull requests")
    return result.stdout


def _history(previous_tag, head_sha):
    if _run("git", "rev-parse", "--is-shallow-repository").strip() != "false":
        raise ValueError("Release notes require a complete Git checkout")
    if _run("git", "rev-parse", "--verify", head_sha + "^{commit}").strip() != head_sha:
        raise ValueError("Release head is not a commit")
    revision = head_sha
    if previous_tag is not None:
        previous = _run("git", "rev-parse", "--verify",
                        "refs/tags/" + previous_tag + "^{commit}").strip()
        if not re.fullmatch(SHA, previous):
            raise ValueError("Previous release tag does not resolve to a commit")
        _run("git", "merge-base", "--is-ancestor", previous, head_sha)
        revision = previous + ".." + head_sha
    output = _run("git", "log", "--first-parent", "--reverse", "--format=%H%x00%s%x00",
                  revision, "--")
    fields = output.split("\0")
    if fields[-1].strip() or len(fields) % 2 != 1:
        raise ValueError("Invalid Git history format")
    commits = []
    for i in range(0, len(fields) - 1, 2):
        sha, subject = fields[i].strip(), fields[i + 1]
        if not re.fullmatch(SHA, sha):
            raise ValueError("Invalid commit in release history")
        commits.append((sha, subject))
    return commits


def _pull_requests(repo, sha):
    output = _run("gh", "api", "--paginate", "--slurp", "--method", "GET",
                  f"repos/{repo}/commits/{sha}/pulls?per_page=100")
    try:
        pages = json.loads(output)
    except (TypeError, ValueError):
        raise ValueError("Invalid GitHub pull request response") from None
    if not isinstance(pages, list) or not all(isinstance(page, list) for page in pages):
        raise ValueError("Invalid paginated GitHub pull request response")
    return [pr for page in pages for pr in page]


def _merged_here(pr, repo, release_shas):
    if not isinstance(pr, dict):
        return False
    base = pr.get("base")
    return (type(pr.get("number")) is int and pr["number"] > 0
            and isinstance(pr.get("title"), str) and bool(pr["title"].strip())
            and isinstance(pr.get("merged_at"), str) and bool(pr["merged_at"])
            and isinstance(pr.get("merge_commit_sha"), str)
            and pr["merge_commit_sha"] in release_shas
            and isinstance(base, dict) and base.get("ref") == "main"
            and isinstance(base.get("repo"), dict)
            and isinstance(base["repo"].get("full_name"), str)
            and base["repo"]["full_name"].lower() == repo.lower())


def _summary(title, labels=()):
    title = " ".join("".join(c for c in title if unicodedata.category(c) not in
                            ("Cc", "Cf", "Cs") or c.isspace()).split())
    conventional = CONVENTIONAL.match(title)
    kind = conventional[1].lower() if conventional else ""
    breaking = bool(conventional and conventional[2])
    if conventional:
        title = conventional[3]
    labels = {label.lower() for label in labels if isinstance(label, str)}
    if breaking or labels.intersection({"breaking", "breaking change", "breaking-change"}):
        group = "Breaking changes"
    elif kind == "fix" or labels.intersection({"bug", "fix", "bugfix"}) or re.match(
            r"^(fix|fixes|fixed|repair|correct)\b", title, re.IGNORECASE):
        group = "Fixes"
    elif kind == "docs" or "documentation" in labels:
        group = "Documentation"
    elif kind in ("feat", "perf") or labels.intersection({"feature", "enhancement"}):
        group = "Features and improvements"
    elif kind in ("build", "ci", "test", "chore", "refactor", "style") or labels.intersection(
            {"build", "ci", "dependencies", "maintenance", "tests"}):
        group = "Build and maintenance"
    elif not kind and re.search(r"\b(readme|documentation|faq|contributing guide)\b", title, re.IGNORECASE):
        group = "Documentation"
    elif not kind and re.search(r"\b(ci|workflow|notarization|codesign|signing)\b", title, re.IGNORECASE):
        group = "Build and maintenance"
    elif not kind and re.match(r"^(add|enable|introduce|improve|support)\b", title, re.IGNORECASE):
        group = "Features and improvements"
    else:
        group = "Other changes"
    title = title or "Untitled change"
    if len(title) > 240:
        title = title[:237].rstrip() + "…"
    # Metadata is text, never rendered as contributor-supplied Markdown or HTML.
    title = re.sub(r"([\\`*_{}\[\]()#+.!|~])", r"\\\1", title)
    title = html.escape(title, quote=False).replace("@", "&#64;")
    return group, title


def build_changelog(repo, previous_tag, head_sha):
    """Return grouped Markdown for merges and direct commits through head_sha.

    Each PR is listed once, including squash and rebase merges. First-parent
    history omits internal commits from merge commits. An API failure stops the
    release notes rather than silently substituting incomplete information.
    """
    if not isinstance(repo, str) or not re.fullmatch(r"[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+", repo):
        raise ValueError("Expected owner/repository")
    if previous_tag is not None and (not isinstance(previous_tag, str)
                                    or not re.fullmatch(TAG, previous_tag)):
        raise ValueError("Expected a stable previous release tag")
    if not isinstance(head_sha, str) or not re.fullmatch(SHA, head_sha):
        raise ValueError("Expected the full release commit SHA")
    commits = _history(previous_tag, head_sha)
    release_shas = {sha for sha, _ in commits}
    groups = {group: [] for group in GROUPS}
    seen_prs = set()
    root = "https://github.com/" + repo
    for sha, subject in commits:
        candidates = [pr for pr in _pull_requests(repo, sha)
                      if _merged_here(pr, repo, release_shas)]
        candidates.sort(key=lambda pr: (pr["merge_commit_sha"] != sha, pr["number"]))
        if candidates:
            pr = candidates[0]
            number = pr["number"]
            if number in seen_prs:
                continue
            seen_prs.add(number)
            labels = pr.get("labels")
            labels = [label.get("name") for label in labels if isinstance(label, dict)] \
                if isinstance(labels, list) else []
            group, title = _summary(pr["title"], labels)
            reference = f"[#{number}]({root}/pull/{number})"
        else:
            group, title = _summary(subject)
            reference = f"[{sha[:7]}]({root}/commit/{sha})"
        groups[group].append(f"- {title} ({reference})")
    sections = ["## What changed"]
    for group, entries in groups.items():
        if entries:
            sections.append("### " + group + "\n\n" + "\n".join(entries))
    if not commits:
        sections.append("No commits changed since the previous release.")
    if previous_tag is not None:
        sections.append(f"[Full comparison with {previous_tag}]({root}/compare/{previous_tag}...{head_sha})")
    else:
        sections.append(f"[Release source history]({root}/commits/{head_sha})")
    return "\n\n".join(sections) + "\n"


def is_merge(repo, sha):
    """Recognize the exact main commit of a merged PR, including squash/rebase."""
    if not re.fullmatch(SHA, sha):
        raise ValueError("Invalid merge commit")
    return any(_merged_here(pr, repo, {sha}) for pr in _pull_requests(repo, sha))
