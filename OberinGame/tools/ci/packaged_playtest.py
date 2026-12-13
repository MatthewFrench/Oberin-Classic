#!/usr/bin/env python3
"""Run ordinary Mac/Linux player downloads in a disposable, loopback-only world."""

import argparse
import hashlib
import http.client
import json
import os
from pathlib import Path
import platform
import secrets
import shutil
import socket
import subprocess
import sys
import tempfile
import time

from shipping import SERVER_SEED_ENTRIES, expected_resources

GAME = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(GAME / "tools"))
import create_account
from run_native import host_tag

# Names are test fixtures. Passwords are random and live only for this session.
CHARACTERS = {
    "Fern": ("Fighter", 3), "Maple": ("Ranger", 4), "Alder": ("Rogue", 5),
    "Birch": ("Wizard", 6), "Cedar": ("Cleric", 1), "Aspen": ("Druid", 2),
}


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def local_port():
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def stop(process):
    if process.poll() is None:
        process.terminate()
        try:
            process.wait(timeout=25)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()
            raise RuntimeError("Timed out waiting for a clean shutdown")
    require(process.returncode == 0, "Unexpected application exit {}".format(process.returncode))


class Playtest:
    def __init__(self, package, root):
        self.root = root
        self.package = package
        self.world = root / "Test World"
        self.world.mkdir()
        self.port = local_port()
        self.http = local_port()
        while self.port == self.http:
            self.http = local_port()
        self.passwords = {name: secrets.token_hex(8) for name in CHARACTERS}
        self.processes = {}
        self.start = time.monotonic()
        self.events = []

    def record(self, step):
        self.events.append({"seconds": round(time.monotonic() - self.start, 2), "step": step})
        print(step, flush=True)

    def launch(self, name):
        server = name == "server"
        component = "Server" if server else "Client"
        product = "Oberin " + component
        folder = self.package / product
        if sys.platform == "darwin":
            exe = folder / (product + ".app") / "Contents/MacOS" / product
        else:
            exe = folder / ("launch-oberin-" + component.lower() + ".sh")
        state = self.world if server else self.root / name
        state.mkdir(exist_ok=True)
        env = {k: v for k, v in os.environ.items() if not k.startswith("OBERIN_")}
        env.update(OBERIN_SERVER_TCP_PORT=str(self.port), OBERIN_OPENPLAY_LOOPBACK_ONLY="1",
                   OBERIN_CHARACTER_CREATION_PORT=str(self.http), OBERIN_STRICT_RESOURCE_CHECKS="1",
                   SDL_VIDEODRIVER="dummy", SDL_RENDER_DRIVER="software", SDL_AUDIODRIVER="dummy",
                   XDG_CONFIG_HOME=str(state / "config"))
        env["OBERIN_RUNTIME_" + component.upper() + "_ROOT"] = str(state)
        command = [str(exe)]
        if not server:
            command.extend(["--autologin-server", "127.0.0.1:" + str(self.port),
                            "--autologin-name", name, "--autologin-password", self.passwords[name],
                            "--autoconnect"])
        require(name not in self.processes, "Application already running")
        log = self.root / "server-startup.log"
        with open(log if server else os.devnull, "wb") as output:
            self.processes[name] = subprocess.Popen(command, cwd=exe.parent, env=env,
                                                    stdout=output, stderr=subprocess.STDOUT)
        if server:
            # HTTP answers before the world is loaded. Wait for the same
            # gameplay-ready signal as the standalone HTTP integration test.
            deadline = time.monotonic() + 60
            while time.monotonic() < deadline:
                require(self.processes[name].poll() is None, "Server exited before gameplay was ready")
                if b"Network initialization complete after" in log.read_bytes():
                    return
                time.sleep(0.1)
            raise RuntimeError("Server did not finish loading the world and starting gameplay")

    def request(self, path, payload=None):
        conn = http.client.HTTPConnection("127.0.0.1", self.http, timeout=5)
        try:
            if payload is None:
                conn.request("GET", path)
            else:
                conn.request("PUT", path, body=json.dumps(payload),
                             headers={"Content-Type": "application/json"})
            response = conn.getresponse()
            require(response.status == 200, "Unexpected HTTP response from " + path)
            return json.loads(response.read())
        finally:
            conn.close()

    def wait_online(self, count, timeout=60):
        deadline = time.monotonic() + timeout
        observed = None
        while time.monotonic() < deadline:
            for name, process in self.processes.items():
                require(process.poll() is None, name + " stopped unexpectedly")
            try:
                status = self.request("/status")
                observed = status["playersOnline"]
                if observed == count:
                    return status
            except (OSError, http.client.HTTPException):
                pass
            time.sleep(0.2)
        raise RuntimeError("Expected {} players, last observed {}".format(count, observed))

    def shutdown(self):
        errors = []
        for name in reversed(list(self.processes)):
            try:
                stop(self.processes.pop(name))
            except RuntimeError as error:
                errors.append(str(error))
        require(not errors, ", ".join(errors))

    def account(self, name):
        return json.loads((self.world / "Accounts" / name).read_text(encoding="utf-8"))

    def snapshots(self):
        return {name: {key: value for key, value in self.account(name).items()
                       if key in ("inventory", "equipment", "skills", "bank", "identity", "pets")}
                for name in CHARACTERS}

    def connect_all(self):
        audit = self.world / "Oberin Logs" / "Oberin Player Login Audit Log"
        offset = audit.stat().st_size if audit.exists() else 0
        for name in CHARACTERS:
            self.launch(name)
        self.wait_online(len(CHARACTERS))
        entries = audit.read_bytes()[offset:]
        for name in CHARACTERS:
            require(("Player logged in: " + name + " (").encode() in entries, name + " missing from audit")

    def reconnect_one(self):
        self.launch("server")
        self.wait_online(0)
        self.launch("Fern")
        self.wait_online(1)

    def exercise_recovery(self):
        # Called after the restored world is offline. All mutations, including
        # the administrator rehearsal, stay inside the temporary copy.
        account = self.world / "Accounts" / "Fern"
        original = account.read_bytes()
        helper = self.package / "Oberin Server" / "tools" / "bootstrap_admin.py"
        command = [sys.executable, str(helper), "--server-root", str(self.world), "--name", "Fern"]
        subprocess.run(command + ["--dry-run"], check=True, timeout=15, stdout=subprocess.DEVNULL)
        require(account.read_bytes() == original, "Dry run modified the account")
        subprocess.run(command + ["--server-stopped"], input=b"promote Fern\n",
                       check=True, timeout=15, stdout=subprocess.DEVNULL)
        backups = list((self.world / "Admin Backups").iterdir())
        require(len(backups) == 1 and backups[0].read_bytes() == original, "Admin backup mismatch")
        expected = json.loads(original)
        expected["identity"]["category"] = 1
        require(self.account("Fern") == expected, "Unexpected administrator account changes")
        self.reconnect_one()
        self.shutdown()
        require(self.account("Fern")["identity"]["category"] == 1, "Admin status lost after login")
        shutil.copyfile(backups[0], account)
        self.record("Administrator dry run, promotion, login, exact backup and rollback passed")

        self.reconnect_one()
        server = self.processes.pop("server")
        server.kill()
        server.wait(timeout=10)
        self.shutdown()
        require(account.read_bytes() == original, "Interrupted server damaged the last save")
        self.reconnect_one()
        self.shutdown()
        self.record("Interrupted server restarted with the last saved account intact")

        original = account.read_bytes()
        self.reconnect_one()
        obstruction = account.with_suffix(".tmp")
        obstruction.mkdir()
        self.shutdown()
        require(original == account.read_bytes(), "Failed save damaged the previous account")
        errors = self.world / "Oberin Logs" / "Oberin Error Log"
        require(b"PLAYER SAVE FAILED account=Fern" in errors.read_bytes(), "Save failure not reported")
        obstruction.rmdir()
        self.reconnect_one()
        self.shutdown()
        require(self.account("Fern")["identity"] == json.loads(original)["identity"],
                "Restored player identity changed")
        self.record("Failed save was reported and the player returned after storage recovery")

    def verify_new_world(self):
        # Artwork and the server's runtime config stay in the installation.
        # Check the actual writable copies before the first player joins.
        world_inputs = (set(SERVER_SEED_ENTRIES) - {"Oberin Config"}) | {
            "Oberin World", "Healthbar Settings.txt"}
        checked = 0
        for name, digest in expected_resources("Server").items():
            if name.split("/", 1)[0] not in world_inputs:
                continue
            path = self.world / name
            require(path.is_file(), "Missing world file: " + name)
            require(hashlib.sha256(path.read_bytes()).hexdigest() == digest,
                    "First launch changed world file: " + name)
            checked += 1
        self.record(f"Verified {checked} world files before first login")

    def run(self):
        payloads = {}
        for i, (name, (job, _)) in enumerate(CHARACTERS.items()):
            payloads[name] = create_account.build_payload(name, ("Male", "Female")[i % 2],
                                                         self.passwords[name], name + "@example.com", job)
        self.launch("server")
        require(self.wait_online(0)["characterCreatorOnline"], "Fresh world did not enable creation")
        require((self.world / "CC Status").read_text().strip() == "On", "Missing new-world setting")
        self.record("First server launch enables account creation without setup")
        self.verify_new_world()
        for name, payload in payloads.items():
            require(self.request("/create", payload)["status"] == "OK", name + " creation failed")
            data = self.account(name)
            require(data["identity"]["characterClass"] == CHARACTERS[name][1] and
                    data["identity"]["category"] == 3, name + " unexpected class or privilege")
            require(data["inventory"][9] == {"itemId": 256, "count": 20} and 8 in data["equipment"],
                    name + " missing starter food or robe")
        initial = self.snapshots()
        require(self.request("/create", payloads["Fern"]).get("error") == "Character name already exists.",
                "Duplicate character was not rejected")
        require(self.snapshots() == initial, "Duplicate request changed a character")
        self.record("Six distinct classes, starter kits and duplicate-name rejection verified")
        self.connect_all()
        self.record("Six ordinary clients authenticated in the same world")
        # Cut one connection abruptly. Leave the other five players in the world.
        lost = self.processes.pop("Fern")
        lost.kill()
        lost.wait(timeout=10)
        self.wait_online(5)
        self.launch("Fern")
        self.wait_online(6)
        self.record("Disconnected client rejoined without restarting the other five")
        self.shutdown()
        saved = self.snapshots()
        for name in CHARACTERS:
            require(initial[name]["inventory"] == saved[name]["inventory"], name + " starter kit changed")
        # Restore to a different absolute path and disable creation before reopening.
        backup = self.root / "Offline Backup"
        shutil.copytree(self.world, backup)
        self.world = self.root / "Restored World"
        shutil.copytree(backup, self.world)
        (self.world / "CC Status").unlink()
        self.launch("server")
        require(not self.wait_online(0)["characterCreatorOnline"], "Account creation reopened")
        require(self.request("/create", payloads["Fern"]).get("error") == "Character Creator is offline.",
                "Disabled account creation did not reject a request")
        self.record("Restored world respects disabled creation and still permits existing logins")
        self.connect_all()
        self.shutdown()
        require(self.snapshots() == saved, "Character data changed after restore and login")
        index = Path("Oberin Halls") / "Halls Locations"
        require((self.world / index).read_bytes() == (GAME / "serversettings" / index).read_bytes(),
                "Hall index differs from the historical seed")
        self.record("Restored all six logins, inventory, equipment, skills, bank, pets, identity and hall index")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--packages", type=Path, help="folder containing both extracted application folders")
    parser.add_argument("--report", type=Path, help="write a summary without credentials or account contents")
    parser.add_argument("--recovery", action="store_true",
                        help="also test admin rollback, interrupted server and blocked save in the disposable world")
    args = parser.parse_args()
    if sys.platform != "darwin" and not sys.platform.startswith("linux"):
        parser.error("This test uses Unix signals for graceful shutdown. Use a Mac or Linux host.")
    package = args.packages or GAME.parent / "dist/release" / host_tag(platform.system(), platform.machine())
    with tempfile.TemporaryDirectory(prefix="oberin-packaged-") as tmp:
        test = Playtest(package.resolve(), Path(tmp).resolve())
        try:
            test.run()
            if args.recovery:
                test.exercise_recovery()
        finally:
            test.shutdown()
        if args.report:
            args.report.write_text(json.dumps({"passed": True, "events": test.events}, indent=2) + "\n",
                                   encoding="utf-8")


if __name__ == "__main__":
    main()
