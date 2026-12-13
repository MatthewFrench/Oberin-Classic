import base64
from contextlib import ExitStack
import importlib.util
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile
import unittest
from unittest.mock import patch

CI_DIRECTORY = Path(__file__).parents[1] / "ci"
with patch.object(sys, "path", [str(CI_DIRECTORY), *sys.path]):
    SPEC = importlib.util.spec_from_file_location("oberin_sign_macos", CI_DIRECTORY / "sign_macos.py")
    signing = importlib.util.module_from_spec(SPEC)
    SPEC.loader.exec_module(signing)

IDENTITY = "Developer ID Application: Example Developer (EXAMPLE123)"
FINGERPRINT = "A" * 40
SUBMISSION_ID = "01234567-89ab-cdef-0123-456789abcdef"
IDENTITIES = f'  1) {FINGERPRINT} "{IDENTITY}"\n     1 valid identities found\n'
KEYCHAINS = ["/Users/runner/Library/Keychains/login.keychain-db",
             "/Users/runner/Library/Keychains/Additional Keychain.keychain-db"]


class SigningTests(unittest.TestCase):
    def main_context(self, arguments, environment=None):
        stack = ExitStack()
        stack.enter_context(patch.object(signing.sys, "platform", "darwin"))
        stack.enter_context(patch.object(signing.sys, "argv", ["sign_macos.py", *arguments]))
        stack.enter_context(patch.dict(signing.os.environ, environment or {}, clear=True))
        return stack

    def test_local_options_must_be_paired(self):
        for flag in ("--identity", "--keychain-profile"):
            with self.subTest(flag=flag), self.main_context([
                    "--input-dir", "input", "--output-dir", "output", flag, "value"]), \
                    patch.object(signing.subprocess, "run") as run, \
                    patch("sys.stderr", new_callable=io.StringIO), self.assertRaises(SystemExit):
                signing.main()
            run.assert_not_called()

    def test_local_mode_rejects_ci_before_accessing_a_keychain(self):
        for key in ("CI", "GITHUB_ACTIONS"):
            with self.subTest(variable=key), self.main_context([
                    "--input-dir", "input", "--output-dir", "output",
                    "--identity", IDENTITY, "--keychain-profile", "profile"], {key: "true"}), \
                    patch.object(signing.subprocess, "run") as run, \
                    self.assertRaisesRegex(ValueError, "outside CI"):
                signing.main()
            run.assert_not_called()

    def test_local_mode_rejects_an_empty_profile(self):
        with self.main_context(["--input-dir", "input", "--output-dir", "output",
                               "--identity", IDENTITY, "--keychain-profile", " "]), \
                patch.object(signing.subprocess, "run") as run, \
                self.assertRaisesRegex(ValueError, "must not be empty"):
            signing.main()
        run.assert_not_called()

    def test_local_identity_requires_one_valid_developer_id(self):
        with patch.object(signing, "run", return_value=IDENTITIES) as run:
            self.assertEqual(signing.local_signing_identity(IDENTITY), FINGERPRINT)
            self.assertEqual(run.call_args.args, ("security", "find-identity", "-v", "-p", "codesigning"))
        for output in ("0 valid identities found", IDENTITIES.replace(IDENTITY, "Apple Development: Other"),
                       IDENTITIES + f' 2) {"B" * 40} "{IDENTITY}"\n'):
            with self.subTest(output=output), patch.object(signing, "run", return_value=output), \
                    self.assertRaisesRegex(ValueError, "one valid matching"):
                signing.local_signing_identity(IDENTITY)
        with patch.object(signing, "run") as run, self.assertRaisesRegex(ValueError, "exact Developer ID"):
            signing.local_signing_identity("Apple Development: Example Developer")
        run.assert_not_called()

    def test_ci_identity_lookup_is_scoped_to_the_imported_keychain(self):
        with patch.object(signing, "run", return_value=IDENTITIES) as run:
            self.assertEqual(signing.local_signing_identity(IDENTITY, Path("isolated.keychain-db")),
                             FINGERPRINT)
        self.assertEqual(run.call_args.args[-1], Path("isolated.keychain-db"))

    def test_notarization_configuration_requires_one_complete_method(self):
        api = dict(ASC_API_KEY_P8="private key", ASC_KEY_ID="key id")
        apple = dict(APPLE_ID="example@example.com", APPLE_TEAM_ID="team", APPLE_APP_SPECIFIC_PASSWORD="private password")
        for values, expected in ((api, "api"), ({**api, "ASC_ISSUER_ID": "issuer"}, "api"), (apple, "apple")):
            with self.subTest(keys=list(values)), patch.dict(os.environ, values, clear=True):
                self.assertEqual(signing.notarization_credentials_kind(), expected)
        invalid = [{}, {**api, **apple}, {**api, "APPLE_ID": "example@example.com"},
                   {**apple, "ASC_ISSUER_ID": "issuer"}]
        invalid += [{k: v for k, v in values.items() if k != missing}
                    for values in (api, apple) for missing in values]
        invalid += [{"ASC_ISSUER_ID": "issuer"}, {**api, "ASC_API_KEY_P8": "   "},
                    {**apple, "APPLE_APP_SPECIFIC_PASSWORD": "\n"}]
        for values in invalid:
            with self.subTest(keys=list(values)), patch.dict(os.environ, values, clear=True), \
                    self.assertRaises(ValueError) as error:
                signing.notarization_credentials_kind()
            self.assertNotIn("private", str(error.exception))

    def test_missing_ci_secrets_fail_before_external_commands(self):
        with self.main_context(["--input-dir", "input", "--output-dir", "output"]), \
                patch.object(signing.subprocess, "run") as run, \
                self.assertRaisesRegex(ValueError, "required protected environment secrets"):
            signing.main()
        run.assert_not_called()

    def test_input_archives_cannot_be_overwritten(self):
        with self.main_context(["--input-dir", "same", "--output-dir", "same",
                               "--identity", IDENTITY, "--keychain-profile", "profile"]), \
                patch.object(signing, "local_signing_identity", return_value=FINGERPRINT), \
                patch.object(signing, "verify") as verify, \
                self.assertRaisesRegex(ValueError, "different directory"):
            signing.main()
        verify.assert_not_called()

    def test_tool_failure_does_not_disclose_command_or_output(self):
        result = subprocess.CompletedProcess([], 17, "secret stdout", "secret stderr")
        with patch.object(signing.subprocess, "run", return_value=result), \
                self.assertRaisesRegex(RuntimeError, r"Importing certificate failed \(exit 17\)") as error:
            signing.run("security", "import", "private path", "-P", "secret password",
                        operation="Importing certificate")
        for private in ("secret", "private path", "-P"):
            self.assertNotIn(private, str(error.exception))
        with patch.object(signing.subprocess, "run", side_effect=OSError("private path")), \
                self.assertRaisesRegex(RuntimeError, "Signing operation could not start") as error:
            signing.run("security")
        self.assertNotIn("private path", str(error.exception))

    def test_notarization_rejection_reports_only_status_and_submission_id(self):
        response = dict(status="Invalid", id=SUBMISSION_ID, message="private diagnostics")
        for code in (0, 65):
            with self.subTest(exit_code=code), patch.object(signing.subprocess, "run", return_value=
                    subprocess.CompletedProcess([], code, json.dumps(response), "secret stderr")), \
                    self.assertRaisesRegex(RuntimeError, SUBMISSION_ID) as error:
                signing.notarize(Path("private upload.zip"), ("--keychain-profile", "private profile"))
            self.assertIn("status Invalid", str(error.exception))
            self.assertNotIn("private", str(error.exception))
            self.assertNotIn("secret", str(error.exception))

    def test_notarization_does_not_echo_unexpected_response_data(self):
        for value in ("not JSON secret", '[]', '{"status":"private", "id":"private"}'):
            with self.subTest(value=value), patch.object(signing.subprocess, "run", return_value=
                    subprocess.CompletedProcess([], 0, value, "secret stderr")), \
                    self.assertRaisesRegex(RuntimeError, "Apple notarization was not accepted") as error:
                signing.notarize(Path("input.zip"), ())
            self.assertNotIn("private", str(error.exception))
            self.assertNotIn("secret", str(error.exception))

    def make_input(self, directory):
        entries = {}
        for role in ("Client", "Server"):
            name = f"Oberin-{role}-0.1.25-macos-arm64-release.tar.gz"
            app = f"Oberin {role}/Oberin {role}.app"
            content = {
                f"Oberin {role}/README.txt": b"Preserve this README",
                app + f"/Contents/MacOS/Oberin {role}": b"\xcf\xfa\xed\xfemain",
                app + "/Contents/Frameworks/Transport.framework/Versions/A/Transport": b"\xcf\xfa\xed\xfelib",
                app + "/Contents/Frameworks/Transport.framework/Versions/A/Resources/module.bundle/Contents/MacOS/module": b"\xcf\xfa\xed\xfemodule",
                app + "/Contents/Resources/example.txt": b"Preserve game resources",
            }
            with tarfile.open(directory / name, "w:gz") as archive:
                for filename, data in content.items():
                    member = tarfile.TarInfo(filename)
                    member.size = len(data)
                    member.mode = 0o755
                    archive.addfile(member, io.BytesIO(data))
            entries[name] = signing.digest(directory / name)
        (directory / "SHA256SUMS-macos-arm64.txt").write_text("".join(
            f"{checksum}  {name}\n" for name, checksum in entries.items()))
        return entries

    def perform_signing(self, *, local=True, reject=False, fail_cleanup=False,
                        individual_key=False, fail_import=False, fail_restore=False,
                        wrong_identity=False, apple_password=False, fail_apple_validation=False):
        calls = []
        def fake_run(arguments, **kwargs):
            calls.append(arguments)
            output = ""
            if arguments[:2] == ["security", "find-identity"]:
                output = IDENTITIES if not wrong_identity else IDENTITIES.replace(IDENTITY, "Different identity")
            if arguments == ["security", "list-keychains", "-d", "user"]:
                output = "\n".join('    "' + path + '"' for path in KEYCHAINS)
            if arguments == ["security", "list-keychains", "-d", "user", "-s", *KEYCHAINS] and fail_restore:
                return subprocess.CompletedProcess(arguments, 1, "private output", "private output")
            if arguments[:2] == ["security", "import"] and fail_import:
                return subprocess.CompletedProcess(arguments, 1, "private output", "private output")
            if arguments[:2] == ["security", "create-keychain"]:
                Path(arguments[-1]).touch()
            if arguments[:2] == ["security", "delete-keychain"]:
                if fail_cleanup:
                    return subprocess.CompletedProcess(arguments, 1, "", "private cleanup output")
                Path(arguments[-1]).unlink()
            if arguments[0] == "ditto":
                Path(arguments[-1]).write_bytes(b"mock submission")
            if arguments[:3] == ["xcrun", "notarytool", "submit"]:
                output = json.dumps(dict(status="Invalid" if reject else "Accepted", id=SUBMISSION_ID))
            if arguments[:3] == ["xcrun", "notarytool", "store-credentials"] and fail_apple_validation:
                return subprocess.CompletedProcess(arguments, 1, "private password", "private password")
            if arguments[:3] == ["xcrun", "stapler", "staple"]:
                (Path(arguments[-1]) / "Contents/test-ticket").write_text("mock ticket")
            if arguments[:3] == ["xcrun", "stapler", "validate"]:
                self.assertEqual((Path(arguments[-1]) / "Contents/test-ticket").read_text(), "mock ticket")
            return subprocess.CompletedProcess(arguments, 0, output, "")

        with tempfile.TemporaryDirectory() as temporary:
            work = Path(temporary)
            source, destination = work / "input", work / "output"
            source.mkdir()
            entries = self.make_input(source)
            arguments = ["--input-dir", str(source), "--output-dir", str(destination)]
            env = {}
            if local:
                arguments += ["--identity", IDENTITY, "--keychain-profile", "stored-profile"]
            else:
                env = dict(MACOS_CERTIFICATE_P12_BASE64=base64.b64encode(b"test certificate").decode(),
                           MACOS_CERTIFICATE_PASSWORD="test password", MACOS_SIGNING_IDENTITY=IDENTITY,
                           ASC_API_KEY_P8="test key", ASC_KEY_ID="test key id", ASC_ISSUER_ID="test issuer",
                           GITHUB_ACTIONS="true")
                if individual_key:
                    del env["ASC_ISSUER_ID"]
                if apple_password:
                    for key in ("ASC_API_KEY_P8", "ASC_KEY_ID", "ASC_ISSUER_ID"):
                        env.pop(key, None)
                    env.update(APPLE_ID="example@example.com", APPLE_TEAM_ID="team", APPLE_APP_SPECIFIC_PASSWORD="private password")
            with self.main_context(arguments, env), \
                    patch.object(signing.subprocess, "run", side_effect=fake_run), \
                    patch.object(signing, "verify", return_value=entries) as verify:
                if fail_import:
                    with self.assertRaisesRegex(RuntimeError, "Importing the protected signing certificate"):
                        signing.main()
                elif wrong_identity:
                    with self.assertRaisesRegex(ValueError, "one valid matching"):
                        signing.main()
                elif fail_restore:
                    with self.assertRaisesRegex(RuntimeError, "Restoring the keychain search list"):
                        signing.main()
                elif fail_apple_validation:
                    with self.assertRaisesRegex(RuntimeError, "Validating the Apple notarization credentials") as error:
                        signing.main()
                    self.assertNotIn("private password", str(error.exception))
                elif reject:
                    with patch("sys.stderr", new_callable=io.StringIO) as errors, \
                            self.assertRaisesRegex(RuntimeError, SUBMISSION_ID):
                        signing.main()
                    self.assertNotIn("private cleanup output", errors.getvalue())
                    self.assertFalse((destination / "SHA256SUMS-macos-arm64.txt").exists())
                else:
                    signing.main()
                    self.assertEqual(verify.call_args_list[-1].args, (destination,))
                    for line in (destination / "SHA256SUMS-macos-arm64.txt").read_text().splitlines():
                        checksum, filename = line.split("  ")
                        self.assertEqual(checksum, signing.digest(destination / filename))
                        with tarfile.open(destination / filename) as archive:
                            names = archive.getnames()
                            self.assertTrue(any(n.endswith("/Contents/test-ticket") for n in names))
                            self.assertTrue(any(n.endswith("/README.txt") for n in names))
                    for filename, checksum in entries.items():
                        self.assertEqual(signing.digest(source / filename), checksum)
            self.assertTrue(all(not Path(args[-1]).exists() for args in calls
                                if args[:2] == ["security", "create-keychain"]))
        return calls

    def test_local_mode_uses_existing_identity_and_profile_without_key_export(self):
        calls = self.perform_signing()
        self.assertEqual([args[1] for args in calls if args[0] == "security"], ["find-identity"])
        for args in calls:
            if args[:2] == ["codesign", "--force"]:
                self.assertIn(FINGERPRINT, args)
                self.assertNotIn("--keychain", args)
            if args[:3] == ["xcrun", "notarytool", "submit"]:
                self.assertIn("--keychain-profile", args)
                self.assertIn("stored-profile", args)
                self.assertNotIn("--key", args)
        self.assertEqual(sum(args[:3] == ["xcrun", "stapler", "validate"] for args in calls), 4)
        self.assertEqual(sum(args[0] == "spctl" for args in calls), 4)
        shipped = [args[-1] for args in calls if args[0] == "spctl"]
        self.assertEqual(sum("oberin-signed-verify-" in path for path in shipped), 2)
        signed = [args[-1] for args in calls if args[:2] == ["codesign", "--force"]]
        for name in ("Client", "Server"):
            subset = [path for path in signed if f"Oberin {name}.app" in path]
            self.assertTrue(subset[-1].endswith(f"Oberin {name}.app"))
            module = next(i for i, path in enumerate(subset) if path.endswith("module.bundle"))
            framework = next(i for i, path in enumerate(subset) if path.endswith("Transport.framework"))
            self.assertLess(module, framework)
            self.assertTrue(all(not path.endswith(("module.bundle", "Transport.framework", ".app"))
                                for path in subset[:module]))

    def test_ci_mode_still_imports_and_cleans_up_temporary_credentials(self):
        calls = self.perform_signing(local=False)
        self.assertEqual([args[1] for args in calls if args[0] == "security"], [
            "list-keychains", "create-keychain", "set-keychain-settings", "unlock-keychain", "import",
            "set-key-partition-list", "list-keychains", "find-identity", "delete-keychain", "list-keychains"])
        modifications = [args for args in calls if args[:5] == ["security", "list-keychains", "-d", "user", "-s"]]
        self.assertEqual(modifications[0][6:], KEYCHAINS)
        self.assertEqual(modifications[-1][5:], KEYCHAINS)
        for args in calls:
            if args[:2] == ["codesign", "--force"]:
                self.assertIn(FINGERPRINT, args)
                self.assertNotIn(IDENTITY, args)
                self.assertIn("--keychain", args)
            if args[:3] == ["xcrun", "notarytool", "submit"]:
                self.assertIn("--key", args)
                self.assertIn("--issuer", args)
                self.assertNotIn("--keychain-profile", args)

    def test_ci_individual_api_key_omits_issuer(self):
        calls = self.perform_signing(local=False, individual_key=True)
        submits = [args for args in calls if args[:3] == ["xcrun", "notarytool", "submit"]]
        self.assertEqual(len(submits), 2)
        for args in submits:
            self.assertIn("--key-id", args)
            self.assertNotIn("--issuer", args)

    def test_ci_apple_password_is_stored_once_in_the_temporary_keychain(self):
        calls = self.perform_signing(local=False, apple_password=True)
        stores = [args for args in calls if args[:3] == ["xcrun", "notarytool", "store-credentials"]]
        self.assertEqual(len(stores), 1)
        self.assertIn("--validate", stores[0])
        self.assertEqual(stores[0][stores[0].index("--password") + 1], "private password")
        keychain = stores[0][stores[0].index("--keychain") + 1]
        self.assertTrue(keychain.endswith("signing.keychain-db"))
        submits = [args for args in calls if args[:3] == ["xcrun", "notarytool", "submit"]]
        self.assertEqual(len(submits), 2)
        for args in submits:
            self.assertIn("--keychain-profile", args)
            self.assertIn("oberin-release", args)
            self.assertIn(keychain, args)
            for hidden in ("--password", "--apple-id", "--team-id", "--key", "--issuer", "private password"):
                self.assertNotIn(hidden, args)

    def test_ci_bad_apple_password_cleans_up_before_signing(self):
        calls = self.perform_signing(local=False, apple_password=True, fail_apple_validation=True)
        self.assertFalse(any(args[0] == "codesign" for args in calls))
        self.assertEqual(calls[-1], ["security", "list-keychains", "-d", "user", "-s", *KEYCHAINS])
        self.assertTrue(any(args[:2] == ["security", "delete-keychain"] for args in calls))

    def test_ci_import_failure_restores_keychain_preferences(self):
        calls = self.perform_signing(local=False, fail_import=True)
        self.assertEqual(calls[-1], ["security", "list-keychains", "-d", "user", "-s", *KEYCHAINS])
        self.assertTrue(any(args[:2] == ["security", "delete-keychain"] for args in calls))
        self.assertFalse(any(args[0] == "codesign" for args in calls))

    def test_ci_rejects_a_different_imported_identity(self):
        calls = self.perform_signing(local=False, wrong_identity=True)
        self.assertEqual(calls[-1], ["security", "list-keychains", "-d", "user", "-s", *KEYCHAINS])
        self.assertFalse(any(args[0] == "codesign" for args in calls))

    def test_ci_fails_if_restoring_keychain_preferences_fails(self):
        calls = self.perform_signing(local=False, fail_restore=True)
        self.assertEqual(calls[-1], ["security", "list-keychains", "-d", "user", "-s", *KEYCHAINS])

    def test_ci_cleans_up_after_rejection_and_retains_the_submission_id(self):
        calls = self.perform_signing(local=False, reject=True, fail_cleanup=True)
        self.assertEqual(calls[-1], ["security", "list-keychains", "-d", "user", "-s", *KEYCHAINS])
        self.assertIn("delete-keychain", [args[1] for args in calls if args[0] == "security"])
        self.assertFalse(any(args[:3] == ["xcrun", "stapler", "staple"] for args in calls))

    def test_final_archive_ticket_failure_is_fatal(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            entries = self.make_input(directory)
            with patch.object(signing, "run", side_effect=["", RuntimeError("Missing ticket")]) as run, \
                    self.assertRaisesRegex(RuntimeError, "Missing ticket"):
                signing.verify_final_archive(directory / next(iter(entries)))
            self.assertEqual(run.call_args.args[:3], ("xcrun", "stapler", "validate"))


if __name__ == "__main__":
    unittest.main()
