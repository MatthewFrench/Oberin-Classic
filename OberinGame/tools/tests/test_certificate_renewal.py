from copy import deepcopy
from datetime import datetime, timedelta, timezone
import hashlib
import importlib.util
import io
import json
import os
from pathlib import Path
import subprocess
import tarfile
import tempfile
import unittest
from unittest.mock import patch

SPEC = importlib.util.spec_from_file_location("certificate_renewal", Path(__file__).parents[1] / "ci/certificate_renewal.py")
monitor = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(monitor)
NOW = datetime(2026, 12, 13, 12, tzinfo=timezone.utc)


def report(days=80, fingerprint="a" * 64):
    return dict(schema=1, repository=monitor.UPSTREAM, release_id=123, tag="v0.1.26",
                checked_at=NOW.isoformat(), assets=[
                    dict(name=name, sha256="b" * 64, certificate_sha256=fingerprint,
                         expires_at=(NOW + timedelta(days=days)).isoformat())
                    for name in sorted(monitor.expected_names("v0.1.26"))])


def issue(value, phase, state="open"):
    return dict(number=17, state=state, body=monitor.issue_body(value, phase),
                user=dict(login="github-actions[bot]"))


def release():
    return dict(id=123, draft=False, prerelease=False, tag_name="v0.1.26", assets=[
        dict(name=name, digest="sha256:" + "b" * 64, size=100,
             browser_download_url=f"https://github.com/{monitor.UPSTREAM}/releases/download/v0.1.26/{name}")
        for name in sorted(monitor.expected_names("v0.1.26"))])


class CertificateRenewalTests(unittest.TestCase):
    def setUp(self):
        self.now = patch.object(monitor, "utc_now", return_value=NOW)
        self.now.start()
        self.addCleanup(self.now.stop)

    def test_release_requires_all_four_unique_verified_downloads(self):
        self.assertEqual(len(monitor.release_assets(release())), 4)
        cases = []
        for key, value in (("tag_name", "v1.0.0-rc1"), ("draft", True), ("prerelease", True), ("id", None)):
            candidate = release()
            candidate[key] = value
            cases.append(candidate)
        for key, value in (("digest", None), ("digest", "sha256:" + "g" * 64),
                           ("size", monitor.MAX_ARCHIVE + 1), ("browser_download_url", "https://example.com/archive")):
            candidate = release()
            candidate["assets"][0][key] = value
            cases.append(candidate)
        candidate = release()
        candidate["assets"][0] = candidate["assets"][1]
        cases.append(candidate)
        for candidate in cases:
            with self.subTest(candidate=candidate), self.assertRaises(ValueError):
                monitor.release_assets(candidate)

    def test_download_verifies_hash_and_bounds_before_inspection(self):
        data = b"signed archive bytes"
        asset = dict(size=len(data), digest="sha256:" + hashlib.sha256(data).hexdigest(),
                     browser_download_url="https://github.com/test/archive")
        with tempfile.TemporaryDirectory() as directory:
            target = Path(directory) / "archive.tar.gz"
            with patch.object(monitor, "urlopen", return_value=io.BytesIO(data)):
                monitor.download(asset, target)
            self.assertEqual(target.read_bytes(), data)
            for bad in (b"short", b"x" * len(data), data + b"extra"):
                with self.subTest(size=len(bad)), patch.object(monitor, "urlopen", return_value=io.BytesIO(bad)), \
                        self.assertRaises(ValueError):
                    monitor.download(asset, target)

    def test_milestone_boundaries_and_mixed_certificates(self):
        for days, phase in ((91, "healthy"), (90, "90"), (31, "90"), (30, "30"),
                            (8, "30"), (7, "7"), (1, "7"), (0, "0"), (-5, "0")):
            with self.subTest(days=days):
                value = report(days)
                monitor.validate_report(value)
                self.assertEqual(monitor.renewal_phase(value), phase)
        value = report(365)
        value["assets"][1]["expires_at"] = (NOW + timedelta(days=5)).isoformat()
        self.assertEqual(monitor.renewal_phase(value), "7")

    def test_bad_stale_or_incomplete_report_cannot_trigger_an_issue(self):
        candidates = []
        for key, value in (("schema", 2), ("repository", "other/repo"),
                           ("checked_at", (NOW-timedelta(days=3)).isoformat()),
                           ("checked_at", (NOW+timedelta(hours=1)).isoformat()),
                           ("checked_at", "2026-12-13T12:00:00")):
            candidate = report()
            candidate[key] = value
            candidates.append(candidate)
        candidate = report()
        candidate["assets"].pop()
        candidates.append(candidate)
        candidate = report()
        candidate["assets"][0]["certificate_sha256"] = "invalid"
        candidates.append(candidate)
        for candidate in candidates:
            with self.subTest(candidate=candidate), patch.object(monitor, "github") as api, self.assertRaises(ValueError):
                monitor.sync_issue(candidate, apply=True)
            api.assert_not_called()

    def apply(self, value, existing):
        env=dict(GITHUB_REPOSITORY=monitor.UPSTREAM, GITHUB_REF="refs/heads/main", GITHUB_EVENT_NAME="schedule")
        def api_response(endpoint, *args, **kwargs):
            if "creator=" in endpoint:
                return [existing]
            if "/comments?" in endpoint:
                return [[]]
            return {}
        with patch.dict(os.environ, env, clear=True), patch.object(monitor, "github", side_effect=api_response) as api:
            result = monitor.sync_issue(value, apply=True)
        return result, api.call_args_list

    def test_healthy_releases_do_not_create_an_issue(self):
        result, calls = self.apply(report(400), [])
        self.assertEqual(result, "No renewal issue needed")
        self.assertEqual(len(calls), 1)

    def test_first_warning_creates_once_and_same_milestone_deduplicates(self):
        value = report(80)
        result, calls = self.apply(value, [])
        self.assertIn("created", result)
        self.assertIn("POST", calls[-1].args)
        body = calls[-1].kwargs["payload"]["body"]
        self.assertTrue(body.startswith(monitor.MARKER))
        self.assertNotIn("@", body)
        current = issue(value, "90")
        value["checked_at"] = (NOW + timedelta(minutes=1)).isoformat()
        result, calls = self.apply(value, [current])
        self.assertIn("already reflects", result)
        self.assertEqual(len(calls), 1)

    def test_new_release_with_same_certificate_does_not_spam(self):
        value = report(80)
        existing = issue(value, "90")
        value["tag"] = "v0.1.27"
        value["release_id"] += 1
        for asset in value["assets"]:
            asset["name"] = asset["name"].replace("0.1.26", "0.1.27")
        result, calls = self.apply(value, [existing])
        self.assertIn("already reflects", result)
        self.assertEqual(len(calls), 1)

    def test_milestone_uses_same_issue_and_rotation_closes_it(self):
        existing = issue(report(80), "90")
        value = report(25)
        result, calls = self.apply(value, [existing])
        self.assertIn("updated", result)
        self.assertTrue(calls[-1].args[0].endswith("/issues/17"))
        self.assertEqual(calls[-1].kwargs["payload"]["state"], "open")
        self.assertIn("within 30 days", calls[-1].kwargs["payload"]["body"])
        result, calls = self.apply(report(365, "c"*64), [existing])
        self.assertEqual(calls[-1].kwargs["payload"]["state"], "closed")
        self.assertEqual(calls[-1].kwargs["payload"]["state_reason"], "completed")

    def test_later_renewal_reopens_same_tracking_issue(self):
        existing = issue(report(400), "healthy", "closed")
        result, calls = self.apply(report(89), [existing])
        self.assertEqual(calls[-1].kwargs["payload"]["state"], "open")
        self.assertTrue(calls[-1].args[0].endswith("/issues/17"))

    def test_milestone_comment_is_not_duplicated_when_issue_update_retries(self):
        value = report(25)
        event = f"<!-- oberin-macos-certificate-notice:{monitor.status_key(value, '30')} -->"
        existing_comment = dict(user=dict(login="github-actions[bot]"), body=event + "\nPreviously posted notice")
        with patch.object(monitor, "github", return_value=[[existing_comment]]) as api:
            monitor.notify_milestone(17, value, "30")
        self.assertEqual(api.call_count, 1)
        with patch.object(monitor, "github", side_effect=[[[]], {}]) as api:
            monitor.notify_milestone(17, value, "30")
        self.assertEqual(api.call_count, 2)
        self.assertNotIn("@", api.call_args.kwargs["payload"]["body"])

    def test_human_or_pull_request_marker_is_not_overwritten(self):
        human = issue(report(), "90")
        human["user"]["login"] = "someone"
        pr = issue(report(), "90")
        pr["pull_request"] = dict(url="https://example.com")
        result, calls = self.apply(report(), [human, pr])
        self.assertIn("POST", calls[-1].args)

    def test_ambiguous_duplicate_issues_stop_without_writing(self):
        with patch.object(monitor, "github", return_value=[[issue(report(), "90"), issue(report(), "90")]]) as api, \
                self.assertRaisesRegex(ValueError, "More than one"):
            monitor.sync_issue(report(), apply=True)
        self.assertEqual(api.call_count, 1)

    def test_dry_run_and_non_upstream_jobs_cannot_write(self):
        with patch.object(monitor, "github", return_value=[[]]) as api:
            self.assertIn("Would create", monitor.sync_issue(report()))
            self.assertEqual(api.call_count, 1)
        for env in ({}, dict(GITHUB_REPOSITORY=monitor.UPSTREAM, GITHUB_REF="refs/heads/main", GITHUB_EVENT_NAME="pull_request"),
                    dict(GITHUB_REPOSITORY=monitor.UPSTREAM, GITHUB_REF="refs/heads/topic", GITHUB_EVENT_NAME="workflow_dispatch")):
            with patch.dict(os.environ, env, clear=True), patch.object(monitor, "github", return_value=[[]]) as api, \
                    self.assertRaisesRegex(ValueError, "upstream"):
                monitor.sync_issue(report(), apply=True)
            self.assertEqual(api.call_count, 1)

    def test_public_certificate_parsing_has_no_keychain_access(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            archive = root / "bundle.tar.gz"
            with tarfile.open(archive, "w:gz") as bundle:
                entry = tarfile.TarInfo("Oberin Client/Oberin Client.app")
                entry.type = tarfile.DIRTYPE
                bundle.addfile(entry)
            commands=[]
            def run(*args):
                commands.append(tuple(map(str,args)))
                if args[0] == "openssl":
                    return "notAfter=Jan 12 21:01:33 2028 GMT\nsha256 Fingerprint=" + ":".join(["AA"]*32)
                if "--verbose=2" in args:
                    return "Authority=Developer ID Application: Public signer\nTimestamp=Dec 13, 2026\n"
                return ""
            with patch.object(monitor, "command", side_effect=run):
                details = monitor.certificate_info(archive,root/"expanded","Client")
            self.assertEqual(details["expires_at"], "2028-01-12T21:01:33+00:00")
            self.assertEqual(details["certificate_sha256"], "aa"*32)
            self.assertEqual([c[0] for c in commands], ["codesign", "codesign", "codesign", "openssl"])
            self.assertTrue(commands[2][2].startswith("--extract-certificates="))
            self.assertTrue(commands[2][-1].endswith("Oberin Client.app"))
            self.assertFalse(any("security" in c or "--sign" in c for c in commands))


class MembershipReminderTests(unittest.TestCase):
    def configure(self, day, reminder="03-01", **extra):
        today = datetime.fromisoformat(day).replace(tzinfo=timezone.utc)
        env = dict(APPLE_MEMBERSHIP_REMINDER=reminder, GITHUB_EVENT_NAME="schedule",
                   GITHUB_REPOSITORY=monitor.UPSTREAM, GITHUB_REF="refs/heads/main")
        env.update(extra)
        self.enterContext(patch.dict(os.environ, env, clear=True))
        self.enterContext(patch.object(monitor, "utc_now", return_value=today))
        return self.enterContext(patch.object(monitor, "github"))

    def test_no_activity_outside_window(self):
        for day in ("2027-02-28", "2027-03-29"):
            with self.subTest(day=day):
                api = self.configure(day)
                self.assertIn("Outside", monitor.membership_reminder(apply=True))
                api.assert_not_called()

    def test_date_parsing_is_strict_and_supports_annual_schedule(self):
        for reminder in ("02-29", "20-00", "2027-02-10", "03-01\ninvalid", ""):
            with self.subTest(reminder=reminder):
                api = self.configure("2027-03-01", reminder)
                with self.assertRaises(ValueError):
                    monitor.membership_reminder(apply=True)
                api.assert_not_called()

    def test_one_owner_assignment_without_renewal_details(self):
        for day in ("2027-03-01", "2027-03-28"):
            with self.subTest(day=day):
                api = self.configure(day)
                api.side_effect = [[[]], {"assignees": [{"login": "MatthewFrench"}]}]
                self.assertIn("assigned", monitor.membership_reminder(apply=True))
                self.assertEqual(api.call_count, 2)
                payload = api.call_args.kwargs["payload"]
                self.assertEqual(["MatthewFrench"], payload["assignees"])
                self.assertIn("oberin-membership-check:2027", payload["body"])
                self.assertNotIn("03-01", payload["body"])
                self.assertNotIn("@", payload["body"])

    def test_closed_issue_prevents_repeats_across_new_year(self):
        api = self.configure("2028-01-01", "12-15")
        api.return_value = [[], [dict(user={"login": "github-actions[bot]"}, state="closed",
                                      body="<!-- oberin-membership-check:2027 -->")]]
        self.assertIn("already issued", monitor.membership_reminder(apply=True))
        self.assertEqual(api.call_count, 1)

    def test_dry_run_and_fork_never_write(self):
        api = self.configure("2027-03-04", GITHUB_REPOSITORY="example/fork")
        api.return_value = [[]]
        self.assertIn("Would assign", monitor.membership_reminder())
        with self.assertRaisesRegex(ValueError, "upstream"):
            monitor.membership_reminder(apply=True)
        self.assertTrue(all("--method" not in call.args for call in api.call_args_list))

    def test_unconfirmed_assignment_raises_an_error(self):
        api = self.configure("2027-03-02")
        api.side_effect = [[[]], {"assignees": []}]
        with self.assertRaisesRegex(RuntimeError, "assignment"):
            monitor.membership_reminder(apply=True)


if __name__ == "__main__":
    unittest.main()
