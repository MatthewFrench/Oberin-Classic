import json
import os
from pathlib import Path
import subprocess
import sys
import unittest
from unittest.mock import patch

with patch.object(sys, "path", [str(Path(__file__).parents[1] / "ci"), *sys.path]):
    import release
    import release_plan as policy

HEAD = "a" * 40
PRIOR = "b" * 40
MAIN = dict(GITHUB_EVENT_NAME="push", GITHUB_REF="refs/heads/main",
            GITHUB_REPOSITORY=policy.UPSTREAM, GITHUB_SHA=HEAD)


class ReleasePlanTests(unittest.TestCase):
    def simulate(self, *, merge=True, published=False, tag="", **env):
        with patch.dict(os.environ, {**MAIN, **env}, clear=True), \
                patch.object(policy, "checked_head", return_value=HEAD), \
                patch.object(policy.release_notes, "is_merge", return_value=merge), \
                patch.object(policy, "release_version", return_value=("1.0.3", "v1.0.2", published)), \
                patch.object(policy, "run", return_value=tag):
            return policy.plan()

    def test_only_upstream_main_merges_publish(self):
        self.assertEqual(self.simulate(), policy.Plan(True, True, True, "1.0.3", "v1.0.2"))
        for extra in ({"merge": False}, {"published": True}, {"GITHUB_EVENT_NAME": "pull_request"},
                      {"GITHUB_REPOSITORY": "contributor/fork"}, {"GITHUB_REF": "refs/tags/v1.2.3"},
                      {"GITHUB_REF": "refs/heads/topic"}):
            with self.subTest(extra=extra):
                self.assertEqual(self.simulate(**extra), policy.Plan())
        with self.assertRaisesRegex(ValueError, "already in use"):
            self.simulate(tag="v1.0.3")

    def test_manual_previews_never_publish(self):
        manual = dict(GITHUB_EVENT_NAME="workflow_dispatch")
        self.assertEqual(self.simulate(**manual), policy.Plan())
        self.assertEqual(self.simulate(**manual, MANUAL_RELEASE_BUILD="true"),
                         policy.Plan(True, False, False, "1.0.3", "v1.0.2"))
        self.assertEqual(self.simulate(**manual, SIGNED_PREVIEW="true"),
                         policy.Plan(True, True, False, "1.0.3", "v1.0.2"))
        for extra in ({"GITHUB_REPOSITORY": "example/fork"}, {"GITHUB_REF": "refs/heads/other"}):
            with self.assertRaisesRegex(ValueError, "upstream main"):
                self.simulate(**manual, SIGNED_PREVIEW="true", **extra)

    def test_release_is_one_patch_past_highest_public_version_or_the_source_floor(self):
        def version(tag, draft=False, prerelease=False):
            return dict(tag_name=tag, draft=draft, prerelease=prerelease)
        pages = [[version("v1.0.9"), version("v1.0.14", draft=True)],
                 [version("v1.0.10"), version("v1.1.0", prerelease=True), version("unrelated")]]
        for base, expected in [("0.1.25", "1.0.11"), ("1.2.0", "1.2.0")]:
            with patch.object(policy, "run", side_effect=[json.dumps(pages), PRIOR, ""]), \
                    patch.object(policy, "source_version", return_value=base):
                self.assertEqual(policy.release_version(HEAD), (expected, "v1.0.10", False))
        with patch.object(policy, "run", return_value="[[]]"):
            self.assertEqual(policy.release_version(HEAD), (policy.source_version(), "", False))
        with patch.object(policy, "run", side_effect=[json.dumps(pages), HEAD]):
            self.assertTrue(policy.release_version(HEAD)[2])
        with patch.object(policy, "run", side_effect=[json.dumps(pages), PRIOR,
                                                     subprocess.CalledProcessError(1, "merge-base")]):
            with self.assertRaises(subprocess.CalledProcessError):
                policy.release_version(HEAD)

    def test_drafts_reserve_only_their_version_and_can_be_resumed_by_the_same_merge(self):
        pages = [[dict(tag_name="v1.2.3", draft=False, prerelease=False),
                  dict(tag_name="v1.2.4", draft=True, prerelease=False, target_commitish=HEAD)]]
        for sha, expected in [(HEAD, "1.2.4"), ("f" * 40, "1.2.5")]:
            with patch.object(policy, "run", side_effect=[json.dumps(pages), PRIOR, ""]), \
                    patch.object(policy, "source_version", return_value="1.2.3"):
                self.assertEqual(policy.release_version(sha), (expected, "v1.2.3", False))

    def test_release_version_override_has_no_leading_zero_or_suffix(self):
        with patch.dict(os.environ, {"OBERIN_RELEASE_VERSION": "3.2.42"}):
            self.assertEqual(release.version(), "3.2.42")
        for invalid in ("v1.2.3", "1.2.3-rc1", "0.01.1", "1.2.3\nx=2"):
            with patch.dict(os.environ, {"OBERIN_RELEASE_VERSION": invalid}), self.assertRaises(ValueError):
                release.version()

    def test_moved_checkout_is_rejected(self):
        with patch.dict(os.environ, MAIN, clear=True), patch.object(policy, "run", return_value=PRIOR), \
                self.assertRaisesRegex(ValueError, "checkout differs"):
            policy.checked_head()

    def test_publish_gate_requires_signed_merge_and_no_tag_collision(self):
        for signed, merged, private, collision, error in [
                (False, True, False, False, "notarized"), (True, False, False, False, "merged"),
                (True, True, True, False, "private"), (True, True, False, True, "existing"),
                (True, True, False, False, None)]:
            env = dict(MAIN, MACOS_NOTARIZED=str(signed).lower(), PREVIOUS_TAG="v1.0.2")
            refs = [{"ref": "refs/tags/v1.0.3"}] if collision else []
            with patch.dict(os.environ, env, clear=True), patch.object(policy, "checked_head", return_value=HEAD), \
                    patch.object(policy.release_notes, "is_merge", return_value=merged), \
                    patch.object(policy, "release_version", return_value=("1.0.3", "v1.0.2", False)), \
                    patch.object(release, "check_source") as check, \
                    patch.object(release, "command", side_effect=[json.dumps({"private": private}), json.dumps(refs)]):
                if error:
                    with self.assertRaisesRegex(ValueError, error):
                        release.publish_gate("v1.0.3")
                else:
                    release.publish_gate("v1.0.3")
                    check.assert_called_once()

    def test_plan_recognizes_only_the_exact_merged_commit(self):
        pr = dict(number=19, title="Updated labels", base={"ref": "main", "repo": {"full_name": policy.UPSTREAM}},
                  merged_at="2026-12-01T00:00:00Z", merge_commit_sha=HEAD)
        for change, matches in [({}, True), ({"merged_at": None}, False), ({"merge_commit_sha": PRIOR}, False)]:
            with patch.object(policy.release_notes, "_pull_requests", return_value=[{**pr, **change}]):
                self.assertEqual(policy.release_notes.is_merge(policy.UPSTREAM, HEAD), matches)


if __name__ == "__main__":
    unittest.main()
