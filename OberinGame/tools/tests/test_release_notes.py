import importlib.util
import json
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

SPEC = importlib.util.spec_from_file_location(
    "oberin_release_notes", Path(__file__).parents[1] / "ci/release_notes.py")
notes = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(notes)
REPO = "example/Oberin-Classic"


class ChangelogTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.directory = Path(self.temporary.name)
        self.root = patch.object(notes, "ROOT", self.directory)
        self.root.start()
        self.addCleanup(self.root.stop)
        self.git("init", "--quiet", "--initial-branch=main")
        self.git("config", "user.name", "Example Developer")
        self.git("config", "user.email", "example@example.com")
        self.git("config", "commit.gpgsign", "false")
        self.initial = self.commit("Initial community import")
        self.git("tag", "v0.1.25")

    def git(self, *arguments):
        return subprocess.check_output(["git", *arguments], cwd=self.directory,
                                       text=True, stderr=subprocess.PIPE).strip()

    def commit(self, subject):
        self.git("commit", "--allow-empty", "--quiet", "-m", subject)
        return self.git("rev-parse", "HEAD")

    def pr(self, number, sha, title, labels=()):
        return dict(number=number, title=title, merged_at="2026-12-13T12:00:00Z",
                    merge_commit_sha=sha, labels=[dict(name=name) for name in labels],
                    base=dict(ref="main", repo=dict(full_name=REPO)),
                    html_url="https://malicious.invalid/ignored",
                    body="Private body must not enter the notes")

    def build(self, head, mapping=None, previous="v0.1.25"):
        with patch.object(notes, "_pull_requests", side_effect=
                          lambda repo, sha: (mapping or {}).get(sha, [])) as lookup:
            result = notes.build_changelog(REPO, previous, head)
        self.assertTrue(result.startswith("## What changed\n"))
        self.assertNotIn("Private body", result)
        self.assertNotIn("malicious.invalid", result)
        return result, lookup

    def test_direct_commits_group_and_compare_to_previous_release(self):
        feature = self.commit("feat: Add local character creation")
        fix = self.commit("fix(fonts): Load the bundled font")
        docs = self.commit("docs: Explain server startup")
        head = self.commit("ci: Notarize Mac applications")
        result, lookup = self.build(head)
        self.assertNotIn("Initial community import", result)
        for heading in ("Features and improvements", "Fixes", "Documentation", "Build and maintenance"):
            self.assertIn("### " + heading, result)
        self.assertIn("- Add local character creation", result)
        self.assertIn(f"[{fix[:7]}](https://github.com/{REPO}/commit/{fix})", result)
        self.assertIn(f"/compare/v0.1.25...{head}", result)
        self.assertEqual([call.args[1] for call in lookup.call_args_list], [feature, fix, docs, head])

    def test_merge_commit_shows_pr_once_without_internal_commits(self):
        self.git("checkout", "--quiet", "-b", "feature")
        self.commit("WIP investigate fonts")
        self.commit("Adjust font test fixture")
        self.git("checkout", "--quiet", "main")
        direct = self.commit("docs: Include world backup instructions")
        self.git("merge", "--quiet", "--no-ff", "feature", "-m", "Merge pull request #12 from feature")
        head = self.git("rev-parse", "HEAD")
        pr = self.pr(12, head, "Correct in-game fonts", ["bug"])
        result, lookup = self.build(head, {head: [pr]})
        self.assertIn(f"Correct in-game fonts ([#12](https://github.com/{REPO}/pull/12))", result)
        self.assertNotIn("WIP", result)
        self.assertNotIn("Adjust font", result)
        self.assertNotIn("Merge pull request", result)
        self.assertEqual([call.args[1] for call in lookup.call_args_list], [direct, head])

    def test_squash_merge_uses_pr_title_and_labels(self):
        head = self.commit("Original squash commit subject (#7)")
        result, _ = self.build(head, {head: [self.pr(7, head, "Build signed Mac packages", ["enhancement"])]})
        self.assertIn("### Features and improvements", result)
        self.assertIn("Build signed Mac packages", result)
        self.assertNotIn("Original squash", result)

    def test_rebase_merge_deduplicates_individual_commits(self):
        one = self.commit("Refactor package validation")
        two = self.commit("Fix failure recovery")
        three = self.commit("Cover validation with tests")
        pr = self.pr(16, three, "fix: Reject incomplete release bundles")
        result, _ = self.build(three, dict.fromkeys([one, two, three], [pr]))
        self.assertEqual(result.count("/pull/16"), 1)
        self.assertIn("Reject incomplete release bundles", result)
        self.assertNotIn("Refactor package", result)
        self.assertNotIn("failure recovery", result)
        self.assertNotIn("Cover validation", result)

    def test_unmerged_or_later_pr_does_not_hide_a_direct_commit(self):
        head = self.commit("Fix a released rendering bug")
        pending = self.pr(2, head, "Unmerged change")
        pending["merged_at"] = None
        future = self.pr(3, "a" * 40, "Future change")
        wrong_branch = self.pr(4, head, "Feature branch change")
        wrong_branch["base"]["ref"] = "experimental"
        wrong_repo = self.pr(5, head, "Another project")
        wrong_repo["base"]["repo"]["full_name"] = "elsewhere/project"
        result, _ = self.build(head, {head: [pending, future, wrong_branch, wrong_repo]})
        self.assertIn("Fix a released rendering bug", result)
        self.assertNotIn("/pull/", result)

    def test_exact_merge_commit_wins_over_indirect_associations(self):
        earlier = self.commit("Already merged")
        head = self.commit("Newest merge")
        prior_pr = self.pr(1, earlier, "Earlier change")
        actual_pr = self.pr(2, head, "Latest change")
        result, _ = self.build(head, {earlier: [prior_pr], head: [prior_pr, actual_pr]})
        self.assertEqual(result.count("/pull/1"), 1)
        self.assertEqual(result.count("/pull/2"), 1)

    def test_untrusted_pr_titles_cannot_inject_markdown_or_mentions(self):
        head = self.commit("Update")
        pr = self.pr(9, head, "fix: Escape [link](https://evil.invalid) <img> @all\n### fake\u202e")
        result, _ = self.build(head, {head: [pr]})
        self.assertNotIn("<img>", result)
        self.assertNotIn("@all", result)
        self.assertNotIn("\n### fake", result)
        self.assertNotIn("\u202e", result)
        self.assertIn(r"\[link\]\(https://evil", result)
        self.assertIn("&lt;img&gt;", result)
        self.assertIn("&#64;all", result)

    def test_malformed_pr_entries_fall_back_to_commit_summary(self):
        head = self.commit("Fix a rendering regression")
        bad_number = self.pr(True, head, "Bad number")
        bad_base = self.pr(3, head, "Bad base")
        bad_base["base"] = []
        bad_sha = self.pr(4, head, "Bad SHA")
        bad_sha["merge_commit_sha"] = []
        blank_title = self.pr(5, head, " ")
        result, _ = self.build(head, {head: [None, [], "bad", {}, bad_number, bad_base, bad_sha, blank_title]})
        self.assertIn("Fix a rendering regression", result)
        self.assertNotIn("/pull/", result)

    def test_breaking_change_and_malformed_labels(self):
        head = self.commit("Update world files")
        pr = self.pr(17, head, "feat(world)!: Change world format")
        pr["labels"] = [None, {"name": []}, {"name": "enhancement"}]
        result, _ = self.build(head, {head: [pr]})
        self.assertIn("### Breaking changes", result)
        self.assertIn("- Change world format", result)

    def test_plain_titles_group_without_rewriting_their_meaning(self):
        expected = {"Link the Oberin websites in the README": "Documentation",
                    "Support Developer ID signing and notarization": "Build and maintenance",
                    "Improve character creation": "Features and improvements",
                    "Correct missing fonts": "Fixes",
                    "Keep guild chests": "Other changes"}
        for title, category in expected.items():
            with self.subTest(title=title):
                self.assertEqual(notes._summary(title), (category, title))
        self.assertEqual(notes._summary("feat: Add an in-game FAQ reader")[0], "Features and improvements")

    def test_initial_release_and_empty_range(self):
        result, lookup = self.build(self.initial, previous=None)
        self.assertIn("Initial community import", result)
        self.assertIn(f"/commits/{self.initial}", result)
        self.assertEqual(lookup.call_count, 1)
        result, lookup = self.build(self.initial)
        self.assertIn("No commits changed since the previous release", result)
        lookup.assert_not_called()

    def test_divergent_previous_release_is_rejected_before_api_access(self):
        self.git("checkout", "--quiet", "--orphan", "other-history")
        foreign = self.commit("Unrelated root")
        with patch.object(notes, "_pull_requests") as lookup, self.assertRaises(RuntimeError):
            notes.build_changelog(REPO, "v0.1.25", foreign)
        lookup.assert_not_called()

    def test_shallow_history_is_rejected(self):
        with patch.object(notes, "_run", return_value="true\n"), self.assertRaisesRegex(ValueError, "complete"):
            notes.build_changelog(REPO, "v0.1.25", self.initial)

    def test_bad_inputs_are_rejected_before_commands(self):
        cases = [("owner/repo;touch /tmp/bad", None, self.initial),
                 (REPO, "--all", self.initial), (REPO, "v1.2.3-beta", self.initial),
                 (REPO, None, "main"), (REPO, None, "a" * 39)]
        with patch.object(notes, "_run") as run:
            for repo, tag, sha in cases:
                with self.subTest(repo=repo, tag=tag, sha=sha), self.assertRaises(ValueError):
                    notes.build_changelog(repo, tag, sha)
        run.assert_not_called()

    def test_pagination_and_api_failures(self):
        with patch.object(notes, "_run", return_value=json.dumps([[{"number": 1}], [], [{"number": 2}]])) as run:
            self.assertEqual(notes._pull_requests(REPO, self.initial), [{"number": 1}, {"number": 2}])
            self.assertEqual(run.call_args.args[:6], ("gh", "api", "--paginate", "--slurp", "--method", "GET"))
        for output in ('{"message":"error"}', "[]junk", '[{}]'):
            with patch.object(notes, "_run", return_value=output), self.assertRaises(ValueError):
                notes._pull_requests(REPO, self.initial)
        head = self.commit("New change")
        with patch.object(notes, "_pull_requests", side_effect=RuntimeError("API unavailable")), \
                self.assertRaisesRegex(RuntimeError, "API unavailable"):
            notes.build_changelog(REPO, "v0.1.25", head)


if __name__ == "__main__":
    unittest.main()
