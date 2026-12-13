"""Synthetic launcher tests, not game/runtime coverage.

Run: python3 -m unittest discover -s OberinGame/tools/tests -p 'test_linux_desktop_launcher.py' -v
PyGObject/GIO and desktop-file-utils enable real desktop-parser integration checks.
"""

import configparser
import importlib.util
import json
import os
from pathlib import Path
import shlex
import shutil
import signal
import subprocess
import sys
import tempfile
import time
import unittest

SPEC = importlib.util.spec_from_file_location(
    "linux_desktop_launcher", Path(__file__).resolve().parents[1] / "linux_desktop_launcher.py"
)
launcher = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(launcher)


def gio_python():
    for executable in dict.fromkeys((sys.executable, "/usr/bin/python3")):
        if Path(executable).exists():
            result = subprocess.run([executable, "-c", "from gi.repository import Gio"],
                                    capture_output=True)
            if result.returncode == 0:
                return executable
    return None


GIO_PYTHON = gio_python()


@unittest.skipUnless(os.name == "posix", "Linux desktop launchers require POSIX exec and signals")
class DesktopLauncherTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name).resolve()
        self.package = self.root / "original package"
        self.package.mkdir()
        self.output = self.root / "probe.json"
        self.env = {**os.environ, "OBERIN_LAUNCHER_PROBE": str(self.output)}
        # Executable synthetic probe verifies exec/arguments without starting a game.
        self.probe = (
            f"#!{sys.executable}\n"
            "import json,os,pathlib,sys,time\n"
            "pathlib.Path(os.environ['OBERIN_LAUNCHER_PROBE']).write_text(json.dumps({"
            "'pid':os.getpid(),'args':sys.argv[1:],'script':str(pathlib.Path(__file__).resolve()),"
            "'cwd':os.getcwd(),'library':os.environ.get('LD_LIBRARY_PATH')}))\n"
            "time.sleep(60) if os.environ.get('OBERIN_PROBE_WAIT') else None\n"
            "sys.exit(37)\n"
        )

    def stage(self, role):
        script = f"launch-oberin-{role}.sh"
        target = self.package / script
        target.write_text(self.probe)
        target.chmod(0o755)
        return launcher.write_entry(self.package, script)

    def command(self, entry, location=None, arguments=()):
        config = configparser.ConfigParser(interpolation=None)
        config.read(entry)
        command = shlex.split(config["Desktop Entry"]["Exec"])
        command[command.index("%k")] = str(location or entry)
        return [*command, *arguments]

    def run_probe(self, entry, location=None, arguments=()):
        result = subprocess.run(self.command(entry, location, arguments), cwd=self.root,
                                env=self.env, capture_output=True, text=True)
        self.assertEqual(result.returncode, 37, result.stderr)
        return json.loads(self.output.read_text())

    def test_both_roles_relocate_and_preserve_arguments_and_environment(self):
        entries = [self.stage(role) for role in ("client", "server")]
        moved = self.root / 'moved space \' " ü %f $HOME `echo` # directory'
        self.package.rename(moved)
        self.env["LD_LIBRARY_PATH"] = "/synthetic/inherited/library"
        for entry in entries:
            with self.subTest(role=entry.name):
                entry = moved / entry.name
                args = ["space argument", "'quoted'", "%k", "ü", "$HOME", ""]
                data = self.run_probe(entry, arguments=args)
                self.assertEqual(data["args"], args)
                self.assertEqual(Path(data["script"]).parent, moved)
                self.assertEqual(data["library"], self.env["LD_LIBRARY_PATH"])

    def test_packaging_command_generates_working_entry(self):
        script = self.package / "launch-oberin-client.sh"
        script.write_text(self.probe)
        script.chmod(0o755)
        result = subprocess.run([sys.executable, str(Path(launcher.__file__)), "--write",
                                 str(self.package), script.name], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        entry = self.package / "Launch Oberin Client.desktop"
        self.assertTrue(os.access(entry, os.X_OK))
        self.assertEqual(Path(self.run_probe(entry)["script"]), script)

    def test_file_uri_and_localhost_uri_decode_exactly_once(self):
        entry = self.stage("client")
        moved = self.root / "space ü %20 # quote'"
        self.package.rename(moved)
        entry = moved / entry.name
        for location in (entry.as_uri(), entry.as_uri().replace("file:///", "file://localhost/")):
            with self.subTest(location=location):
                self.assertEqual(Path(self.run_probe(entry, location)["script"]).parent, moved)

    def test_rejects_nonlocal_and_other_uri_schemes_before_loading_helper(self):
        entry = self.stage("client")
        for location in (entry.as_uri().replace("file:///", "file://example.com/"),
                         "https://example.com/launch.desktop", entry.as_uri() + "?query=1",
                         entry.as_uri() + "#fragment"):
            with self.subTest(location=location):
                result = subprocess.run(self.command(entry, location), cwd=self.root,
                                        env=self.env, capture_output=True, text=True)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("Only local desktop files", result.stderr)
                self.assertFalse(self.output.exists())

    def test_missing_desktop_or_sibling_fails(self):
        entry = self.stage("server")
        for location in (self.root / "missing.desktop", entry):
            if location == entry:
                (self.package / "launch-oberin-server.sh").unlink()
            result = subprocess.run(self.command(entry, location), env=self.env,
                                    capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertFalse(self.output.exists())

    def test_exec_preserves_process_identity_and_sigterm(self):
        entry = self.stage("server")
        process = subprocess.Popen(self.command(entry), cwd=self.root,
                                   env={**self.env, "OBERIN_PROBE_WAIT": "1"})
        try:
            deadline = time.monotonic() + 5
            while not self.output.exists() and time.monotonic() < deadline:
                time.sleep(0.02)
            self.assertTrue(self.output.exists(), "Probe did not start")
            self.assertEqual(json.loads(self.output.read_text())["pid"], process.pid)
            process.terminate()
            self.assertEqual(process.wait(timeout=5), -signal.SIGTERM)
        finally:
            if process.poll() is None:
                process.kill()
                process.wait()

    @unittest.skipUnless(sys.platform.startswith("linux") and shutil.which("sleep"),
                         "Linux /proc and native sleep required")
    def test_exec_restores_native_sigpipe_behavior(self):
        entry = self.stage("server")
        script = self.package / "launch-oberin-server.sh"
        script.unlink()
        native = Path(shutil.which("sleep")).resolve()
        script.symlink_to(native)
        process = subprocess.Popen(self.command(entry, arguments=["60"]), cwd=self.root,
                                   env=self.env)
        try:
            deadline = time.monotonic() + 5
            # Under binary translation /proc/PID/exe can remain the translator
            # across exec. Wait for the exact argv passed to the sleep symlink
            # so we never signal the Python bootstrap while it ignores SIGPIPE.
            cmdline = Path(f"/proc/{process.pid}/cmdline")
            expected = b"\0".join((os.fsencode(script), b"60", b""))
            while cmdline.read_bytes() != expected:
                self.assertIsNone(process.poll(), "Native probe exited before exec check")
                self.assertLess(time.monotonic(), deadline, "Native probe did not exec")
                time.sleep(0.02)
            process.send_signal(signal.SIGPIPE)
            self.assertEqual(process.wait(timeout=5), -signal.SIGPIPE)
        finally:
            if process.poll() is None:
                process.kill()
                process.wait()

    @unittest.skipUnless(shutil.which("desktop-file-validate"), "desktop-file-utils required")
    def test_entries_pass_freedesktop_validator(self):
        for role in ("client", "server"):
            result = subprocess.run(["desktop-file-validate", str(self.stage(role))],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    @unittest.skipUnless(GIO_PYTHON, "PyGObject/GIO required for desktop-parser integration")
    def test_gio_launches_relocated_entries_from_unrelated_working_directory(self):
        entries = [self.stage(role) for role in ("client", "server")]
        moved = self.root / 'GIO moved \' " ü %f $HOME `echo`'
        self.package.rename(moved)
        for entry in entries:
            with self.subTest(role=entry.name):
                if self.output.exists():
                    self.output.unlink()
                # Unlike the gio launch CLI, this API retains the filename for %k.
                result = subprocess.run([GIO_PYTHON, "-c",
                                        "from gi.repository import Gio; import sys,time; "
                                        "Gio.DesktopAppInfo.new_from_filename(sys.argv[1]).launch([],None); "
                                        "time.sleep(0.2)", str(moved / entry.name)],
                                        cwd=self.root, env=self.env, capture_output=True, text=True)
                self.assertEqual(result.returncode, 0, result.stderr)
                deadline = time.monotonic() + 5
                while not self.output.exists() and time.monotonic() < deadline:
                    time.sleep(0.02)
                self.assertTrue(self.output.exists(), "GIO did not launch the probe: " + result.stderr)
                self.assertEqual(Path(json.loads(self.output.read_text())["script"]).parent, moved)


if __name__ == "__main__":
    unittest.main()
