"""Synthetic behavioral tests for the optional stdlib account operator helper.

Run from the repository root:
    python3 -m unittest discover -s OberinGame/tools/tests -v
These tests do not establish native server persistence or game login success.
"""

from contextlib import redirect_stderr, redirect_stdout
import getpass
import importlib.util
import io
import json
from pathlib import Path
import sys
import unittest
from unittest.mock import MagicMock, patch
import warnings


SPEC = importlib.util.spec_from_file_location("create_account", Path(__file__).resolve().parents[1] / "create_account.py")
cli = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = cli
SPEC.loader.exec_module(cli)


class PayloadTests(unittest.TestCase):
    def test_fighter_matches_native_http_smoke_payload(self):
        payload = cli.build_payload("Aldor", "Male", "unit-only-credential", "aldor@example.com", "Fighter")
        self.assertEqual(payload, {
            "characterName": "Aldor", "characterSex": "Male",
            "password": "unit-only-credential", "email": "aldor@example.com",
            "characterClass": "Fighter", "skillSheet": {
                "Anatomy": 2, "Blacksmithing": 1, "Cooking": 1,
                "Detecting Hidden": 1, "Fishing": 1, "Healing": 1,
                "Hiding": 1, "Lockpicking": 1, "Lumberjacking": 1,
                "Melee": 4, "Mining": 1, "Parrying": 4,
                "Resisting Magic": 1, "Special/Fighter": 4,
                "Tailoring": 1, "Tinkering": 1, "Woodworking": 1,
                "Wrestling": 1,
            },
        })

    def test_all_six_presets_have_complete_native_skill_sets_and_budget(self):
        expected = {
            "Fighter": "Anatomy|Blacksmithing|Cooking|Detecting Hidden|Fishing|Healing|Hiding|Lockpicking|Lumberjacking|Melee|Mining|Parrying|Resisting Magic|Special/Fighter|Tailoring|Tinkering|Woodworking|Wrestling",
            "Ranger": "Anatomy|Archery|Blacksmithing|Cooking|Detecting Hidden|Fishing|Healing|Hiding|Lockpicking|Lumberjacking|Melee|Mining|Parrying|Resisting Magic|Special/Ranger|Tailoring|Taming|Tinkering|Tracking|Woodworking|Wrestling",
            "Rogue": "Anatomy|Blacksmithing|Cooking|Detecting Hidden|Fishing|Healing|Hiding|Lockpicking|Lumberjacking|Melee|Mining|Poisoning|Removing Traps|Resisting Magic|Special/Rogue|Stealth|Tailoring|Tinkering|Tracking|Woodworking|Wrestling",
            "Wizard": "Blacksmithing|Cooking|Detecting Hidden|Enchanting|Fishing|Healing|Hiding|Lockpicking|Lumberjacking|Magery/Wizard|Meditation|Mining|Resisting Magic|Tailoring|Taming|Tinkering|Woodworking|Wrestling",
            "Cleric": "Alchemy/Cleric|Blacksmithing|Cooking|Detecting Hidden|Fishing|Healing|Hiding|Lockpicking|Lumberjacking|Margery/Cleric|Meditation|Mining|Resisting Magic|Tailoring|Taming|Tinkering|Woodworking|Wrestling",
            "Druid": "Alchemy/Druid|Blacksmithing|Cooking|Detecting Hidden|Fishing|Healing|Hiding|Lockpicking|Lumberjacking|Magery/Druid|Meditation|Mining|Resisting Magic|Tailoring|Taming|Tinkering|Woodworking|Wrestling",
        }
        for character_class, skill_names in expected.items():
            with self.subTest(character_class=character_class):
                skills = cli.build_payload("Aldor", "Female", "unused", "a@example.com", character_class)["skillSheet"]
                self.assertEqual(set(skills), set(skill_names.split("|")))
                self.assertTrue(all(1 <= level <= 4 for level in skills.values()))
                self.assertEqual(sum(level - 1 for level in skills.values()), 10)
                self.assertEqual(skills["Detecting Hidden"], 1)
                self.assertEqual(skills["Lockpicking"], 1)
                self.assertEqual(skills["Hiding"], 1)
                if character_class != "Cleric":
                    self.assertLessEqual(skills["Healing"], 3)
                if character_class in ("Cleric", "Wizard"):
                    self.assertLessEqual(skills["Taming"], 2)

    def test_payload_is_fresh_for_each_account(self):
        first = cli.build_payload("Aldor", "Male", "unused", "a@example.com", "Fighter")
        first["skillSheet"]["Melee"] = 1
        self.assertEqual(cli.build_payload("Borin", "Female", "unused", "b@example.com", "Fighter")["skillSheet"]["Melee"], 4)


class EndpointTests(unittest.TestCase):
    def test_loopback_defaults_and_localhost_are_safe(self):
        self.assertEqual(cli.parse_endpoint(cli.DEFAULT_ENDPOINT).origin, cli.DEFAULT_ENDPOINT)
        self.assertEqual(cli.parse_endpoint("http://localhost:44779/").host, "127.0.0.1")
        for url in ("http://127.0.0.2:44779", "http://[::1]:44779"):
            self.assertTrue(cli.parse_endpoint(url).loopback)

    def test_remote_http_requires_flag_including_private_lan_and_aliases(self):
        for host in ("192.168.1.2", "10.0.0.1", "example.com", "127.1", "2130706433", "localhost.example.com", "0.0.0.0"):
            with self.subTest(host=host), self.assertRaises(cli.SetupError):
                cli.parse_endpoint("http://" + host)
        self.assertFalse(cli.parse_endpoint("http://192.168.1.2", True).loopback)
        self.assertEqual(cli.parse_endpoint("https://example.com").scheme, "https")
        self.assertEqual(cli.parse_endpoint("https://localhost").host, "localhost")

    def test_rejects_embedded_credentials_or_ambiguous_destinations(self):
        urls = (
            "ftp://127.0.0.1", "127.0.0.1:44779", "http://user:secret@localhost",
            "http://localhost/create", "http://localhost?", "http://localhost#",
            "http://localhost?token=private", "http://localhost/#fragment",
            "http://localhost:0", "http://localhost:65536", "http://localhost:invalid",
            " http://localhost", "http://localhost\n", "http://local\\host",
            "http://local%68ost", "http://[::1%lo0]:44779",
        )
        for url in urls:
            with self.subTest(url=url), self.assertRaises(cli.SetupError):
                cli.parse_endpoint(url, True)

    def test_remote_opt_in_also_needs_exact_confirmation(self):
        endpoint = cli.parse_endpoint("http://192.168.1.2:44779", True)
        for answer in ("", "yes", "no"):
            with patch("builtins.input", return_value=answer), redirect_stdout(io.StringIO()), redirect_stderr(io.StringIO()), self.assertRaises(cli.SetupError):
                cli.confirm_destination(endpoint)
        stderr = io.StringIO()
        with patch("builtins.input", return_value="send credentials in plaintext"), redirect_stdout(io.StringIO()), redirect_stderr(stderr):
            cli.confirm_destination(endpoint)
        self.assertIn("password and email in plaintext", stderr.getvalue())

    def test_loopback_does_not_need_plaintext_confirmation(self):
        with patch("builtins.input") as prompt, redirect_stdout(io.StringIO()):
            cli.confirm_destination(cli.parse_endpoint(cli.DEFAULT_ENDPOINT))
        prompt.assert_not_called()


class ResponseTests(unittest.TestCase):
    def test_native_success_requires_json_ok(self):
        self.assertIsNone(cli.check_response(200, b'{"status":"OK"}'))
        for raw in (b"not json", b"[]", b"null", b"{}", b'{"status":true}', b'{"status":"ok"}', b"\xff"):
            with self.subTest(raw=raw), self.assertRaises(cli.SetupError):
                cli.check_response(200, raw)

    def test_http_200_application_errors_remain_failures(self):
        for error, expected in (("Character name already exists.", "already exists"), ("Character Creator is offline.", "disabled"), ("Invalid password.", "Invalid password")):
            with self.subTest(error=error), self.assertRaisesRegex(cli.SetupError, expected):
                cli.check_response(200, json.dumps({"status": "Error", "error": error}))

    def test_http_errors_and_redirects_never_count_as_success(self):
        for status in (301, 302, 303, 307, 308, 400, 403, 500):
            with self.subTest(status=status), self.assertRaisesRegex(cli.SetupError, "HTTP {}".format(status)):
                cli.check_response(status, b'{"status":"OK"}')

    def test_unknown_response_errors_cannot_echo_passwords(self):
        for error in ("unit-only-secret", {"password": "unit-only-secret"}, None):
            with self.assertRaises(cli.SetupError) as caught:
                cli.check_response(200, json.dumps({"status": "Error", "error": error}))
            self.assertNotIn("unit-only-secret", str(caught.exception))


class TransportTests(unittest.TestCase):
    def connection(self, status=200, raw=b'{"status":"OK"}'):
        connection = MagicMock()
        response = connection.getresponse.return_value
        response.status = status
        response.read.return_value = raw
        return connection

    def test_put_serializes_payload_and_uses_direct_connection(self):
        connection = self.connection()
        payload = cli.build_payload("Aldor", "Male", "unit-only-secret", "a@example.com", "Fighter")
        with patch.object(cli.http.client, "HTTPConnection", return_value=connection) as factory:
            cli.request(cli.parse_endpoint(cli.DEFAULT_ENDPOINT), "PUT", "/create", payload, 7)
        factory.assert_called_once_with("127.0.0.1", 44779, timeout=7)
        args, kwargs = connection.request.call_args
        self.assertEqual(args, ("PUT", "/create"))
        self.assertEqual(json.loads(kwargs["body"]), payload)
        self.assertEqual(kwargs["headers"]["Content-Type"], "application/json; charset=utf-8")
        connection.close.assert_called_once()

    def test_https_uses_default_verifying_tls_connection(self):
        connection = self.connection()
        with patch.object(cli.http.client, "HTTPSConnection", return_value=connection) as factory:
            cli.request(cli.parse_endpoint("https://example.com"), "GET", "/character-creator/status")
        factory.assert_called_once_with("example.com", 443, timeout=10)
        self.assertIsNone(connection.request.call_args.kwargs["body"])

    def test_redirect_is_not_followed(self):
        connection = self.connection(307)
        with patch.object(cli.http.client, "HTTPConnection", return_value=connection), self.assertRaises(cli.SetupError):
            cli.request(cli.parse_endpoint(cli.DEFAULT_ENDPOINT), "PUT", "/create", {"password": "unused"})
        connection.request.assert_called_once()
        connection.close.assert_called_once()

    def test_creation_connection_failure_is_uncertain_and_never_retried(self):
        connection = self.connection()
        connection.getresponse.side_effect = OSError("unit-only-secret")
        with patch.object(cli.http.client, "HTTPConnection", return_value=connection), self.assertRaisesRegex(cli.SetupError, "may already exist") as caught:
            cli.request(cli.parse_endpoint(cli.DEFAULT_ENDPOINT), "PUT", "/create", {"password": "unit-only-secret"})
        self.assertNotIn("unit-only-secret", str(caught.exception))
        connection.request.assert_called_once()
        connection.close.assert_called_once()

    def test_unreachable_server_is_clear_before_password_collection(self):
        connection = self.connection()
        connection.request.side_effect = ConnectionRefusedError()
        with patch.object(cli.http.client, "HTTPConnection", return_value=connection), self.assertRaisesRegex(cli.SetupError, "server is running"):
            cli.request(cli.parse_endpoint(cli.DEFAULT_ENDPOINT), "GET", "/character-creator/status")

    def test_limits_response_size(self):
        connection = self.connection(raw=b"x" * (cli.MAX_RESPONSE_BYTES + 1))
        with patch.object(cli.http.client, "HTTPConnection", return_value=connection), self.assertRaisesRegex(cli.SetupError, "too large"):
            cli.request(cli.parse_endpoint(cli.DEFAULT_ENDPOINT), "GET", "/character-creator/status")


class PromptAndMainTests(unittest.TestCase):
    def test_hidden_password_requires_matching_confirmation(self):
        with patch.object(cli.getpass, "getpass", side_effect=["first", "other"]), self.assertRaisesRegex(cli.SetupError, "did not match"):
            cli.read_password()
        with patch.object(cli.getpass, "getpass", side_effect=["unit-only-secret"] * 2):
            self.assertEqual(cli.read_password(), "unit-only-secret")

    def test_refuses_getpass_echo_fallback(self):
        def insecure_prompt(*args):
            warnings.warn("Cannot control echo", getpass.GetPassWarning)
        with patch.object(cli.getpass, "getpass", side_effect=insecure_prompt), self.assertRaisesRegex(cli.SetupError, "secure terminal"):
            cli.read_password()

    def test_success_checks_gate_then_submits_once_without_printing_secret(self):
        stdout, stderr = io.StringIO(), io.StringIO()
        with patch.object(cli, "request") as request, patch.object(cli, "read_password", return_value="unit-only-secret"), redirect_stdout(stdout), redirect_stderr(stderr):
            result = cli.main(["--name", "Aldor", "--email", "a@example.com", "--class", "Cleric"])
        self.assertEqual(result, 0)
        self.assertEqual(request.call_count, 2)
        self.assertEqual(request.call_args_list[0].args[1:3], ("GET", "/character-creator/status"))
        self.assertEqual(request.call_args_list[1].args[1:3], ("PUT", "/create"))
        self.assertEqual(request.call_args_list[1].args[3]["characterClass"], "Cleric")
        self.assertIn("Account created", stdout.getvalue())
        self.assertNotIn("unit-only-secret", stdout.getvalue() + stderr.getvalue())

    def test_offline_gate_does_not_prompt_or_submit(self):
        with patch.object(cli, "request", side_effect=cli.SetupError("Character creation is disabled")) as request, patch.object(cli, "read_password") as password, redirect_stdout(io.StringIO()), redirect_stderr(io.StringIO()):
            self.assertEqual(cli.main(["--name", "Aldor", "--email", "a@example.com"]), 1)
        password.assert_not_called()
        request.assert_called_once()

    def test_refused_remote_http_does_not_connect_or_collect_password(self):
        with patch.object(cli, "request") as request, patch.object(cli, "read_password") as password, redirect_stdout(io.StringIO()), redirect_stderr(io.StringIO()):
            self.assertEqual(cli.main(["--endpoint", "http://192.168.1.2"]), 1)
        password.assert_not_called()
        request.assert_not_called()

    def test_declined_remote_confirmation_does_not_connect_or_collect_password(self):
        with patch("builtins.input", return_value="no"), patch.object(cli, "request") as request, patch.object(cli, "read_password") as password, redirect_stdout(io.StringIO()), redirect_stderr(io.StringIO()):
            self.assertEqual(cli.main(["--endpoint", "http://192.168.1.2", "--allow-remote-http"]), 1)
        password.assert_not_called()
        request.assert_not_called()

    def test_no_password_commandline_option_or_echoed_value(self):
        for option in (("--password", "unit-only-secret"), ("--password=unit-only-secret",)):
            stderr = io.StringIO()
            with self.subTest(option=option), redirect_stderr(stderr), self.assertRaises(SystemExit) as caught:
                cli.main(list(option))
            self.assertEqual(caught.exception.code, 2)
            self.assertNotIn("unit-only-secret", stderr.getvalue())
            self.assertIn("hidden prompt", stderr.getvalue())

    def test_invalid_timeouts_are_rejected(self):
        for value in ("0", "-1", "nan", "inf", "text"):
            with self.subTest(value=value), redirect_stderr(io.StringIO()), self.assertRaises(SystemExit) as caught:
                cli.main(["--timeout", value])
            self.assertEqual(caught.exception.code, 2)


if __name__ == "__main__":
    unittest.main()
