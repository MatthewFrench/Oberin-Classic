#!/usr/bin/env python3
"""Create an ordinary native account through the running server's HTTP API.

Python 3.8+, standard library only. The server owns validation, hashing and
persistence. No account files or passwords are saved by this helper.
"""

import argparse
from dataclasses import dataclass
import getpass
import http.client
import ipaddress
import json
import math
import sys
from urllib.parse import urlsplit
import warnings


DEFAULT_ENDPOINT = "http://127.0.0.1:44779"
MAX_RESPONSE_BYTES = 64 * 1024

# Names and starter allocations mirror CharacterCreationCore.cpp. All skills
# start at 1; the three class-level skills receive 3 points each and one other
# skill receives 1, spending the native ten-point budget. Preserve the core's
# historical spelling of "Margery/Cleric" in the wire payload.
COMMON_SKILLS = (
    "Blacksmithing", "Cooking", "Detecting Hidden", "Fishing", "Healing",
    "Hiding", "Lockpicking", "Lumberjacking", "Mining", "Resisting Magic",
    "Tailoring", "Tinkering", "Woodworking", "Wrestling",
)
CLASS_SKILLS = {
    "Fighter": ("Anatomy", "Melee", "Parrying", "Special/Fighter"),
    "Ranger": ("Anatomy", "Archery", "Melee", "Parrying", "Special/Ranger", "Taming", "Tracking"),
    "Rogue": ("Anatomy", "Melee", "Poisoning", "Removing Traps", "Special/Rogue", "Stealth", "Tracking"),
    "Wizard": ("Enchanting", "Magery/Wizard", "Meditation", "Taming"),
    "Cleric": ("Alchemy/Cleric", "Margery/Cleric", "Meditation", "Taming"),
    "Druid": ("Alchemy/Druid", "Magery/Druid", "Meditation", "Taming"),
}
PRESETS = {
    "Fighter": {"Melee": 4, "Parrying": 4, "Special/Fighter": 4, "Anatomy": 2},
    "Ranger": {"Archery": 4, "Special/Ranger": 4, "Tracking": 4, "Anatomy": 2},
    "Rogue": {"Anatomy": 4, "Special/Rogue": 4, "Stealth": 4, "Cooking": 2},
    "Wizard": {"Enchanting": 4, "Magery/Wizard": 4, "Meditation": 4, "Cooking": 2},
    "Cleric": {"Alchemy/Cleric": 4, "Healing": 4, "Margery/Cleric": 4, "Cooking": 2},
    "Druid": {"Alchemy/Druid": 4, "Magery/Druid": 4, "Taming": 4, "Cooking": 2},
}

# Never print arbitrary response bodies: a misconfigured endpoint might echo
# the request, including its password. Only known native error messages are used.
SERVER_ERRORS = {
    "Character Creator is offline.": (
        "Character creation is disabled. For a first local account, stop the "
        "server, put a file named 'CC Status' containing 'On' in its writable server root, "
        "then restart it. See HOSTING.md."
    ),
    "Character name already exists.": "Character name already exists; choose another name.",
    "Invalid character name.": "Invalid character name; use 3 to 14 ASCII letters.",
    "Invalid password.": "Invalid password; the native policy requires 5 to 20 bytes with no control characters.",
    "Invalid email.": "Invalid email; supply an address without whitespace.",
    "Invalid character sex.": "Invalid character sex; expected Male or Female.",
    "Invalid character class.": "Invalid character class; check client/server versions.",
    "Invalid level values for class.": "The server rejected the starter skill preset; check client/server versions.",
    "Invalid number of points used.": "The server rejected the starter point allocation; check client/server versions.",
    "Unable to create account directory.": "The server could not create its account directory; check server filesystem permissions.",
    "Unable to hash account password.": "The server could not hash the password; check server logs locally.",
}


class SetupError(Exception):
    """A safe, user-facing error, with no request body or password."""


@dataclass(frozen=True)
class Endpoint:
    scheme: str
    host: str
    port: int
    loopback: bool

    @property
    def origin(self):
        host = "[{}]".format(self.host) if ":" in self.host else self.host
        return "{}://{}:{}".format(self.scheme, host, self.port)


def parse_endpoint(value, allow_remote_http=False):
    """Accept an origin only; canonicalize localhost without a DNS lookup."""
    if any(ord(char) <= 32 or ord(char) == 127 for char in value):
        raise SetupError("Endpoint must not contain whitespace or control characters.")
    try:
        url = urlsplit(value)
        if (url.scheme not in ("http", "https") or not url.hostname
                or url.username is not None or url.password is not None
                or url.path not in ("", "/") or url.query or url.fragment
                or "?" in value or "#" in value):
            raise ValueError()
        port = url.port
        if port is None:
            port = 443 if url.scheme == "https" else 80
        if not 1 <= port <= 65535:
            raise ValueError()
        host = url.hostname
        # IP literals alone qualify as loopback. The special localhost spelling
        # is pinned to 127.0.0.1, avoiding DNS/proxy-dependent credential routing.
        if host.lower() == "localhost" and url.scheme == "http":
            host = "127.0.0.1"
        try:
            loopback = ipaddress.ip_address(host).is_loopback
        except ValueError:
            loopback = False
        # Zone identifiers, percent encodings and backslashes have no place in
        # an operator endpoint; reject ambiguous URL/host interpretations.
        if any(char in host for char in ("%", "\\")):
            raise ValueError()
    except ValueError:
        raise SetupError("Use an http:// or https:// origin with an optional port, without credentials, path, query or fragment.") from None
    if url.scheme == "http" and not loopback and not allow_remote_http:
        raise SetupError("Non-loopback HTTP is refused because it exposes credentials. Use HTTPS or an SSH tunnel; --allow-remote-http requires an additional explicit confirmation.")
    return Endpoint(url.scheme, host, port, loopback)


def confirm_destination(endpoint):
    print("Server: {}".format(endpoint.origin))
    if endpoint.scheme == "http" and not endpoint.loopback:
        print("WARNING: This connection sends the password and email in plaintext across the network.", file=sys.stderr)
        if input("Type 'send credentials in plaintext' to continue: ") != "send credentials in plaintext":
            raise SetupError("Canceled before collecting or sending credentials.")


def build_payload(name, sex, password, email, character_class):
    skills = dict.fromkeys(COMMON_SKILLS + CLASS_SKILLS[character_class], 1)
    skills.update(PRESETS[character_class])
    return {
        "characterName": name,
        "characterSex": sex,
        "password": password,
        "email": email,
        "characterClass": character_class,
        "skillSheet": skills,
    }


def check_response(status_code, raw):
    if not 200 <= status_code < 300:
        raise SetupError("Server returned HTTP {}. Redirects are not followed; verify the endpoint and proxy configuration.".format(status_code))
    try:
        result = json.loads(raw)
    except (ValueError, UnicodeError):
        raise SetupError("Server returned invalid JSON; verify that this is the native account endpoint.") from None
    if not isinstance(result, dict) or result.get("status") not in ("OK", "Error"):
        raise SetupError("Server returned an unexpected response; account creation is unconfirmed.")
    if result["status"] == "Error":
        error = result.get("error")
        message = SERVER_ERRORS.get(error) if isinstance(error, str) else None
        raise SetupError(message or "Server rejected the request. Check its logs locally; unrecognized response details are withheld to protect credentials.")


def request(endpoint, method, path, payload=None, timeout=10):
    """One direct attempt: no proxy environment, redirects or automatic retry."""
    connection_class = http.client.HTTPSConnection if endpoint.scheme == "https" else http.client.HTTPConnection
    connection = connection_class(endpoint.host, endpoint.port, timeout=timeout)
    body = None if payload is None else json.dumps(payload, ensure_ascii=False).encode("utf-8")
    headers = {"Accept": "application/json"}
    if body is not None:
        headers["Content-Type"] = "application/json; charset=utf-8"
    try:
        connection.request(method, path, body=body, headers=headers)
        response = connection.getresponse()
        raw = response.read(MAX_RESPONSE_BYTES + 1)
        if len(raw) > MAX_RESPONSE_BYTES:
            raise SetupError("Server response was too large; account creation is unconfirmed.")
        check_response(response.status, raw)
    except (OSError, http.client.HTTPException):
        if payload is None:
            raise SetupError("Could not reach the account service securely. Check that the server is running, the endpoint/port is correct, and any HTTPS certificate is valid.") from None
        raise SetupError("The connection failed during creation. The account may already exist; check the server before trying again. No automatic retry was sent.") from None
    finally:
        connection.close()


def read_password():
    # getpass normally falls back to echoing stdin when no secure terminal is
    # available. Refuse that fallback rather than expose a password in logs.
    with warnings.catch_warnings():
        warnings.simplefilter("error", getpass.GetPassWarning)
        try:
            password = getpass.getpass("Password (5-20 bytes, no control characters): ")
            confirmed = getpass.getpass("Confirm password: ")
        except getpass.GetPassWarning:
            raise SetupError("A secure terminal is required for the hidden password prompt; run this helper interactively.") from None
    if password != confirmed:
        raise SetupError("Passwords did not match. No account was submitted.")
    return password


def positive_timeout(value):
    try:
        timeout = float(value)
        if not math.isfinite(timeout) or timeout <= 0:
            raise ValueError()
        return timeout
    except ValueError:
        raise argparse.ArgumentTypeError("timeout must be a positive finite number") from None


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--endpoint", default=DEFAULT_ENDPOINT, help="server origin (default: %(default)s)")
    parser.add_argument("--name", help="character name; prompted if omitted")
    parser.add_argument("--email", help="account email; prompted if omitted")
    parser.add_argument("--class", dest="character_class", choices=tuple(CLASS_SKILLS), default="Fighter", help="starter class (default: %(default)s)")
    parser.add_argument("--sex", choices=("Male", "Female"), default="Male", help="native character sex (default: %(default)s)")
    parser.add_argument("--timeout", type=positive_timeout, default=10, help="seconds per HTTP operation (default: %(default)s)")
    parser.add_argument("--allow-remote-http", action="store_true", help="allow non-loopback plaintext HTTP only after a warning and typed confirmation")
    args, unknown = parser.parse_known_args(argv)
    if unknown:
        # In particular, never echo an accidentally supplied --password value.
        parser.error("unsupported option; use --help. Passwords are accepted only at the hidden prompt")
    try:
        endpoint = parse_endpoint(args.endpoint, args.allow_remote_http)
        confirm_destination(endpoint)
        request(endpoint, "GET", "/character-creator/status", timeout=args.timeout)
        name = args.name if args.name is not None else input("Character name (3-14 letters): ").strip()
        email = args.email if args.email is not None else input("Account email: ").strip()
        preset = ", ".join("{}={}".format(skill, level) for skill, level in PRESETS[args.character_class].items())
        print("{} starter skills: {}; all other class skills=1.".format(args.character_class, preset))
        password = read_password()
        payload = build_payload(name, args.sex, password, email, args.character_class)
        request(endpoint, "PUT", "/create", payload, args.timeout)
        print("Account created. Log in with the chosen character name and password. This is an ordinary player account, without staff privileges.")
        return 0
    except SetupError as error:
        print("Error: {}".format(error), file=sys.stderr)
        return 1
    except (EOFError, KeyboardInterrupt):
        print("\nCanceled. If creation was already in progress, check the server before trying again.", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
