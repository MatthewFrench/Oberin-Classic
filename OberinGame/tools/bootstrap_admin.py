#!/usr/bin/env python3
"""Promote an existing ordinary account on a stopped, locally owned server.

Python 3.8+, standard library only. Create the account with create_account.py
first, stop the server, and back up its writable root. This offline helper changes
only the current JSON account's identity.category to 1 (Developer). It never
creates credentials or changes guild ownership. See HOSTING.md before use.
"""

import argparse
from dataclasses import dataclass
import json
import os
from pathlib import Path
import re
import stat
import sys
import tempfile


MAX_ACCOUNT_BYTES = 1024 * 1024


class SetupError(Exception):
    """Safe diagnostic without account contents or credentials."""


@dataclass
class Promotion:
    path: Path
    original: bytes
    document: dict
    file_stat: os.stat_result


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise SetupError("Duplicate JSON fields are not supported; the account was not changed.")
        result[key] = value
    return result


def reject_nonfinite(value):
    raise SetupError("Non-finite JSON numbers are not supported; the account was not changed.")


def read_account(path):
    if path.is_symlink():
        raise SetupError("Account symlinks are not supported.")
    flags = os.O_RDONLY | getattr(os, "O_BINARY", 0) | getattr(os, "O_NOFOLLOW", 0)
    with os.fdopen(os.open(str(path), flags), "rb") as stream:
        file_stat = os.fstat(stream.fileno())
        if not stat.S_ISREG(file_stat.st_mode) or file_stat.st_nlink != 1:
            raise SetupError("The account must be a regular file with no hard links.")
        if hasattr(os, "geteuid") and file_stat.st_uid != os.geteuid():
            raise SetupError("Run this helper as the account file's owner to preserve ownership.")
        original = stream.read(MAX_ACCOUNT_BYTES + 1)
    if len(original) > MAX_ACCOUNT_BYTES:
        raise SetupError("The account is unexpectedly large; it was not changed.")
    return original, file_stat


def prepare_promotion(server_root, name):
    if re.fullmatch(r"[A-Za-z]{3,14}", name) is None:
        raise SetupError("Use the exact existing character name, with 3 to 14 ASCII letters.")
    root = Path(server_root)
    if not root.is_absolute() or not root.is_dir():
        raise SetupError("--server-root must be the absolute path to an existing writable server root.")
    root = root.resolve()
    accounts = root / "Accounts"
    if accounts.is_symlink() or not accounts.is_dir():
        raise SetupError("The server root must contain a real Accounts directory, not a symlink.")
    path = accounts / name
    original, file_stat = read_account(path)
    try:
        document = json.loads(original.decode("utf-8"), object_pairs_hook=unique_object, parse_constant=reject_nonfinite)
    except (ValueError, UnicodeError):
        raise SetupError("Only current JSON accounts are supported. Create a fresh account through the native server; do not edit a legacy save with this helper.") from None
    if (not isinstance(document, dict) or document.get("kind") != "oberin-account"
            or type(document.get("schemaVersion")) is not int or document["schemaVersion"] != 2):
        raise SetupError("Expected an oberin-account JSON document with schemaVersion 2.")
    account = document.get("account")
    identity = document.get("identity")
    auth = document.get("auth")
    password = auth.get("password") if isinstance(auth, dict) else None
    if (not isinstance(account, dict) or account.get("userName") != name
            or not isinstance(identity, dict) or identity.get("playerName") != name):
        raise SetupError("The account's stored names do not match the requested character.")
    if (not isinstance(password, dict) or password.get("scheme") != "argon2id"
            or not isinstance(password.get("phc"), str) or not password["phc"].startswith("$argon2id$")):
        raise SetupError("The account must already have a native Argon2id password hash.")
    if type(identity.get("category")) is not int or identity["category"] not in (0, 3):
        raise SetupError("Only ordinary or newly created player accounts can be bootstrapped; existing staff and quest accounts are left unchanged.")
    if type(identity.get("characterClass")) is not int or not 1 <= identity["characterClass"] <= 6:
        raise SetupError("Expected an ordinary native character class from 1 through 6.")
    return Promotion(path, original, document, file_stat)


def same_file(first, second):
    return (first.st_dev, first.st_ino, first.st_size, first.st_mtime_ns, first.st_mode) == (
        second.st_dev, second.st_ino, second.st_size, second.st_mtime_ns, second.st_mode)


def promote_account(promotion):
    """Write an exact-original private backup, then atomically replace the account.

    Change detection catches ordinary accidental concurrent edits. It is not a
    lock against a running server; stopping the server is an operator prerequisite.
    """
    path = promotion.path
    current, current_stat = read_account(path)
    if current != promotion.original or not same_file(current_stat, promotion.file_stat):
        raise SetupError("The account changed after inspection. Stop the server and start again; nothing was promoted.")
    document = promotion.document
    document["identity"]["category"] = 1
    serialized = (json.dumps(document, ensure_ascii=False, indent=2, allow_nan=False) + "\n").encode("utf-8")
    backups = path.parent.parent / "Admin Backups"
    if backups.is_symlink():
        raise SetupError("The Admin Backups directory must not be a symlink.")
    backups.mkdir(mode=0o700, exist_ok=True)
    descriptor, backup_name = tempfile.mkstemp(prefix=path.name + "-before-admin-", suffix=".json", dir=str(backups))
    # mkstemp creates private files on POSIX. On Windows use an operator-only
    # server-root ACL, which also protects the running server's account writes.
    with os.fdopen(descriptor, "wb") as stream:
        stream.write(promotion.original)
        stream.flush()
        os.fsync(stream.fileno())
    descriptor, temporary_name = tempfile.mkstemp(prefix=".admin-", dir=str(path.parent))
    try:
        with os.fdopen(descriptor, "wb") as stream:
            stream.write(serialized)
            stream.flush()
            os.fsync(stream.fileno())
        os.chmod(temporary_name, stat.S_IMODE(promotion.file_stat.st_mode))
        current, current_stat = read_account(path)
        if current != promotion.original or not same_file(current_stat, promotion.file_stat):
            raise SetupError("The account changed while preparing its backup. Nothing was promoted; stop the server and inspect its state.")
        os.replace(temporary_name, path)
    finally:
        if os.path.exists(temporary_name):
            os.unlink(temporary_name)
    return Path(backup_name)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--server-root", required=True, help="absolute writable server root, not the packaged seed directory")
    parser.add_argument("--name", required=True, help="exact name of the existing ordinary account")
    parser.add_argument("--server-stopped", action="store_true", help="acknowledge that the server has been fully stopped")
    parser.add_argument("--dry-run", action="store_true", help="validate and describe the change without writing anything")
    args = parser.parse_args(argv)
    try:
        if not args.dry_run and not args.server_stopped:
            raise SetupError("Stop the server completely, back up its writable root, then rerun with --server-stopped. This helper cannot detect every running server.")
        promotion = prepare_promotion(args.server_root, args.name)
        print("Account: {}".format(promotion.path))
        print("This grants full Developer/operator privileges (category 1). The character class, password hash, inventory and guild ownership are preserved.")
        if args.dry_run:
            print("Dry run passed. No files were changed.")
            return 0
        if input("Type 'promote {}' to confirm: ".format(args.name)) != "promote {}".format(args.name):
            raise SetupError("Canceled. No files were changed.")
        backup = promote_account(promotion)
        print("Administrator enabled. Exact-original backup: {}".format(backup))
        print("Protect that backup as account data. Restart the server, log in, and use /help to check staff access. Restore the backup only while the server is stopped.")
        return 0
    except SetupError as error:
        print("Error: {}".format(error), file=sys.stderr)
        return 1
    except OSError:
        print("Error: Could not complete the local account operation. Check the root, exact filename and permissions. Inspect the account and Admin Backups directory before retrying; no credentials were printed.", file=sys.stderr)
        return 1
    except (EOFError, KeyboardInterrupt):
        print("\nCanceled. Inspect the account and backup if writing had already begun.", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
