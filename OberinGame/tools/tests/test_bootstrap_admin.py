"""Offline helper behavior with disposable JSON fixtures, not in-game coverage."""

from contextlib import redirect_stderr, redirect_stdout
import copy
import importlib.util
import io
import json
import os
from pathlib import Path
import stat
import sys
import tempfile
import unittest
from unittest.mock import patch


SPEC = importlib.util.spec_from_file_location("bootstrap_admin", Path(__file__).resolve().parents[1] / "bootstrap_admin.py")
cli = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = cli
SPEC.loader.exec_module(cli)


class BootstrapAdminTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name).resolve()
        self.path = self.root / "Accounts" / "Aldor"
        self.path.parent.mkdir()
        # Synthetic PHC text: the helper preserves it; native bridge tests cover
        # real Argon2 verification and category loading independently.
        self.document = {
            "kind": "oberin-account", "schemaVersion": 2,
            "account": {"userName": "Aldor", "email": "a@example.com"},
            "auth": {"password": {"scheme": "argon2id", "phc": "$argon2id$synthetic-test-only"}},
            "identity": {"playerName": "Aldor", "guildName": "Existing Guild", "category": 3, "characterClass": 3},
            "inventory": [{"itemId": 1, "itemCount": 2}],
            "bank": [{"itemId": 2, "itemCount": 3}],
            "metadata": {"unknown": [True, "preserve", 123]},
        }
        self.write()

    def tearDown(self):
        self.temporary.cleanup()

    def write(self):
        self.path.write_text(json.dumps(self.document), encoding="utf-8")

    def prepare(self):
        return cli.prepare_promotion(str(self.root), "Aldor")

    def run_main(self, *args, answer="promote Aldor"):
        stdout, stderr = io.StringIO(), io.StringIO()
        with patch("builtins.input", return_value=answer), redirect_stdout(stdout), redirect_stderr(stderr):
            result = cli.main(["--server-root", str(self.root), "--name", "Aldor", *args])
        self.assertNotIn("$argon2id$", stdout.getvalue() + stderr.getvalue())
        return result, stdout.getvalue(), stderr.getvalue()

    def test_only_category_changes_and_backup_preserves_exact_original_bytes(self):
        original = self.path.read_bytes()
        backup = cli.promote_account(self.prepare())
        expected = copy.deepcopy(self.document)
        expected["identity"]["category"] = 1
        self.assertEqual(json.loads(self.path.read_bytes()), expected)
        self.assertEqual(backup.read_bytes(), original)
        self.assertEqual(backup.parent, self.root / "Admin Backups")
        if os.name != "nt":
            self.assertEqual(stat.S_IMODE(backup.stat().st_mode), 0o600)

    def test_existing_ordinary_player_category_is_supported(self):
        self.document["identity"]["category"] = 0
        self.write()
        cli.promote_account(self.prepare())
        self.assertEqual(json.loads(self.path.read_bytes())["identity"]["category"], 1)

    def test_missing_stop_acknowledgement_does_not_inspect_or_write(self):
        with patch.object(cli, "prepare_promotion") as prepare:
            result, _, error = self.run_main()
        self.assertEqual(result, 1)
        self.assertIn("Stop the server", error)
        prepare.assert_not_called()
        self.assertFalse((self.root / "Admin Backups").exists())

    def test_dry_run_does_not_prompt_or_write(self):
        original = self.path.read_bytes()
        with patch("builtins.input") as prompt, redirect_stdout(io.StringIO()):
            result = cli.main(["--server-root", str(self.root), "--name", "Aldor", "--dry-run"])
        self.assertEqual(result, 0)
        prompt.assert_not_called()
        self.assertEqual(self.path.read_bytes(), original)
        self.assertFalse((self.root / "Admin Backups").exists())

    def test_confirmation_must_name_exact_account(self):
        for answer in ("yes", "promote Borin", "promote aldor", ""):
            with self.subTest(answer=answer):
                result, _, error = self.run_main("--server-stopped", answer=answer)
                self.assertEqual(result, 1)
                self.assertIn("Canceled", error)
        self.assertEqual(json.loads(self.path.read_bytes()), self.document)
        self.assertFalse((self.root / "Admin Backups").exists())

    def test_confirmed_main_succeeds_once_and_repeat_refuses_staff_account(self):
        result, output, _ = self.run_main("--server-stopped")
        self.assertEqual(result, 0)
        self.assertIn("Administrator enabled", output)
        result, _, error = self.run_main("--server-stopped")
        self.assertEqual(result, 1)
        self.assertIn("existing staff", error)
        self.assertEqual(len(list((self.root / "Admin Backups").iterdir())), 1)

    def test_refuses_legacy_invalid_or_ambiguous_json_without_mutation(self):
        for raw in (b"1\nlegacy-password\nAldor\n", b"[]", b"{", b"\xff", b'{"kind":"a","kind":"b"}', b'{"x":NaN}'):
            with self.subTest(raw=raw):
                self.path.write_bytes(raw)
                with self.assertRaises(cli.SetupError):
                    self.prepare()
                self.assertEqual(self.path.read_bytes(), raw)

    def test_rejects_unsupported_account_schema_names_auth_class_or_category(self):
        mutations = (
            ("schemaVersion", None, 1), ("schemaVersion", None, True), ("kind", None, "other"),
            ("account", "userName", "Borin"), ("identity", "playerName", "Borin"),
            ("identity", "category", 1), ("identity", "category", 2),
            ("identity", "category", 7), ("identity", "category", True),
            ("identity", "category", "3"), ("identity", "characterClass", 10),
            ("auth", "password", {"scheme": "plain", "phc": "sensitive"}),
        )
        original = copy.deepcopy(self.document)
        for section, field, value in mutations:
            with self.subTest(section=section, field=field, value=value):
                self.document = copy.deepcopy(original)
                if field is None:
                    self.document[section] = value
                else:
                    self.document[section][field] = value
                self.write()
                with self.assertRaises(cli.SetupError):
                    self.prepare()

    def test_refuses_nonabsolute_root_and_path_traversal(self):
        with self.assertRaises(cli.SetupError):
            cli.prepare_promotion("relative/path", "Aldor")
        for name in ("../Aldor", "A/B", "Al", "Aldor.json", "Aldor\n", "Åldor"):
            with self.subTest(name=name), self.assertRaises(cli.SetupError):
                cli.prepare_promotion(str(self.root), name)

    @unittest.skipIf(os.name == "nt", "Symlink creation needs Windows privileges; POSIX-specific negative fixture")
    def test_refuses_account_or_accounts_directory_symlinks(self):
        target = self.root / "outside"
        self.path.rename(target)
        self.path.symlink_to(target)
        with self.assertRaises(cli.SetupError):
            self.prepare()
        self.path.unlink()
        self.path.parent.rmdir()
        self.path.parent.symlink_to(self.root, target_is_directory=True)
        with self.assertRaises(cli.SetupError):
            self.prepare()

    def test_refuses_hardlinked_account(self):
        os.link(self.path, self.root / "second-name")
        with self.assertRaises(cli.SetupError):
            self.prepare()

    def test_change_after_inspection_is_not_overwritten(self):
        prepared = self.prepare()
        self.document["bank"][0]["itemCount"] = 99
        self.write()
        with self.assertRaisesRegex(cli.SetupError, "changed after inspection"):
            cli.promote_account(prepared)
        self.assertEqual(json.loads(self.path.read_bytes()), self.document)
        self.assertFalse((self.root / "Admin Backups").exists())

    def test_replacement_failure_keeps_original_and_complete_backup(self):
        original = self.path.read_bytes()
        with patch.object(cli.os, "replace", side_effect=OSError("synthetic failure")), self.assertRaises(OSError):
            cli.promote_account(self.prepare())
        self.assertEqual(self.path.read_bytes(), original)
        self.assertEqual(list(self.path.parent.iterdir()), [self.path])
        backups = list((self.root / "Admin Backups").iterdir())
        self.assertEqual(len(backups), 1)
        self.assertEqual(backups[0].read_bytes(), original)

    def test_existing_file_permissions_are_preserved(self):
        if os.name == "nt":
            self.skipTest("POSIX mode check; Windows operators must restrict root ACLs")
        self.path.chmod(0o600)
        cli.promote_account(self.prepare())
        self.assertEqual(stat.S_IMODE(self.path.stat().st_mode), 0o600)


if __name__ == "__main__":
    unittest.main()
