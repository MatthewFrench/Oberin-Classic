from contextlib import ExitStack
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import MagicMock, Mock, patch

SPEC = importlib.util.spec_from_file_location("windows_package_smoke", Path(__file__).parents[1] / "ci/windows_package_smoke.py")
smoke = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(smoke)


class WindowsPackageSmokeTests(unittest.TestCase):
    def test_five_starts_require_all_results_and_keep_the_final_hold(self):
        with patch.object(smoke, "smoke", return_value={"passed": True}) as run:
            result = smoke.smoke_series(Path("package"), starts=5)
        self.assertTrue(result["passed"])
        self.assertEqual(result["starts"], 5)
        self.assertEqual(len(result["results"]), 5)
        self.assertEqual([call.args[2] for call in run.call_args_list], [2, 2, 2, 2, 15])
        self.assertTrue(all(call.args[1] == 90 for call in run.call_args_list))

    def test_series_stops_at_the_first_failed_start_without_retry(self):
        for failure in range(5):
            with self.subTest(failure=failure + 1), patch.object(smoke, "smoke", side_effect=
                    [{"passed": True}] * failure + [RuntimeError("exit 0xC0000409")]) as run, \
                    self.assertRaisesRegex(RuntimeError, f"startup {failure + 1}/5 failed: exit 0xC0000409"):
                smoke.smoke_series(Path("package"), starts=5)
            self.assertEqual(run.call_count, failure + 1)

    def test_series_preserves_single_start_interface_and_bounds_run_count(self):
        original = {"passed": True, "steady_seconds": 15}
        with patch.object(smoke, "smoke", return_value=original) as run:
            self.assertEqual(smoke.smoke_series(Path("package")), original)
            run.assert_called_once_with(Path("package"), 90, 15)
        for count in (0, -1, 21, 1.5, True):
            with self.subTest(count=count), patch.object(smoke, "smoke") as run, self.assertRaises(ValueError):
                smoke.smoke_series(Path("package"), starts=count)
            run.assert_not_called()
        for timeout, steady in ((1, 2), (301, 2), (90, 0), (90, float("nan"))):
            with self.subTest(timeout=timeout, steady=steady), patch.object(smoke, "smoke") as run, self.assertRaises(ValueError):
                smoke.smoke_series(Path("package"), timeout=timeout, settle_seconds=steady, starts=5)
            run.assert_not_called()

    def test_account_port_selection_is_bounded_before_launch(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            executable = root / "Oberin Server/Oberin Server.exe"
            executable.parent.mkdir()
            executable.write_bytes(b"fixture")
            with patch.object(smoke.sys, "platform", "win32"), \
                    patch.object(smoke, "free_port", return_value=50000) as ports, \
                    patch.object(smoke.subprocess, "Popen") as launch, \
                    self.assertRaisesRegex(RuntimeError, "distinct account-service port"):
                smoke.smoke(root)
            self.assertEqual(ports.call_count, 33)
            launch.assert_not_called()

    def test_series_uses_distinct_worlds_and_stops_each_process(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            executable = root / "Oberin Server/Oberin Server.exe"
            executable.parent.mkdir()
            executable.write_bytes(b"fixture")
            worlds, processes = [], []
            def launch(*args, **kwargs):
                world = Path(kwargs["env"]["OBERIN_RUNTIME_SERVER_ROOT"])
                self.assertTrue(world.is_dir())
                self.assertEqual(list(world.iterdir()), [])
                worlds.append(world)
                (world / "CC Status").write_text("On\n")
                process = Mock()
                process.poll.return_value = None
                processes.append(process)
                return process
            with patch.object(smoke.sys, "platform", "win32"), \
                    patch.object(smoke, "free_port", side_effect=range(50000, 50010)), \
                    patch.object(smoke.subprocess, "Popen", side_effect=launch), \
                    patch.object(smoke, "wait_until_ready", return_value={"passed": True}):
                smoke.smoke_series(root, starts=5)
            self.assertEqual(len(set(worlds)), 5)
            self.assertTrue(all(not world.exists() for world in worlds))
            for process in processes:
                process.terminate.assert_called_once()
                process.wait.assert_called_once_with(timeout=10)

    def test_gameplay_fixture_checks_both_transports_before_launch(self):
        tcp, reserved, other, available = [MagicMock() for _ in range(4)]
        tcp.__enter__.return_value.getsockname.return_value = ("127.0.0.1", 50100)
        other.__enter__.return_value.getsockname.return_value = ("127.0.0.1", 50300)
        reserved.__enter__.return_value.bind.side_effect = PermissionError(smoke.errno.EACCES, "reserved")
        with patch.object(smoke.socket, "socket", side_effect=[tcp, reserved, other, available]):
            self.assertEqual(smoke.free_port(gameplay=True), 50300)
        available.__enter__.return_value.bind.assert_called_once_with(("127.0.0.1", 50300))

    def clock(self):
        now = [0.0]
        stack = ExitStack()
        stack.enter_context(patch.object(smoke.time, "monotonic", side_effect=lambda: now[0]))
        stack.enter_context(patch.object(smoke.time, "sleep", side_effect=lambda duration: now.__setitem__(0, now[0]+duration)))
        return stack, now

    def test_environment_isolates_world_and_uses_native_windows_video(self):
        with patch.dict(os.environ, dict(PATH="runtime path", OBERIN_RUNTIME_SERVER_ROOT="private world",
                                        OBERIN_SERVER_DIRECTORY_URL="https://remote.example", OPENPLAY_LIB="external modules",
                                        SDL_VIDEODRIVER="dummy", SDL_RENDER_DRIVER="software", SDL_VIDEO_DRIVER="dummy"), clear=True):
            env = smoke.server_environment(Path("test world"), 12345, 12346)
        self.assertEqual(env["OBERIN_RUNTIME_SERVER_ROOT"], "test world")
        self.assertEqual(env["OBERIN_OPENPLAY_LOOPBACK_ONLY"], "1")
        self.assertEqual(env["OBERIN_CHARACTER_CREATION_BIND_ADDRESS"], "127.0.0.1")
        self.assertEqual(env["SDL_VIDEODRIVER"], "windows")
        self.assertEqual(env["PATH"], "runtime path")
        for old in ("OPENPLAY_LIB", "SDL_RENDER_DRIVER", "SDL_VIDEO_DRIVER", "OBERIN_SERVER_DIRECTORY_URL"):
            self.assertNotIn(old, env)

    def test_immediate_crash_reports_exit_and_safe_milestones(self):
        with tempfile.TemporaryDirectory() as directory:
            log = Path(directory) / "startup.log"
            log.write_bytes(b"private machine path\nWorker thread created: handle=123\n")
            process = Mock()
            process.poll.return_value = -1073740791
            with self.assertRaisesRegex(RuntimeError, "0xC0000409") as error:
                smoke.wait_until_ready(process, log, 1, 2, 5, 1)
            self.assertIn('"worker_thread_created": true', str(error.exception))
            self.assertNotIn("private machine path", str(error.exception))
            self.assertNotIn("handle=123", str(error.exception))

    def test_early_clean_exit_is_a_failure(self):
        process = Mock()
        process.poll.return_value = 0
        with tempfile.TemporaryDirectory() as directory, self.assertRaisesRegex(RuntimeError, "exited during startup"):
            smoke.wait_until_ready(process, Path(directory)/"log", 1, 2, 5, 1)

    def test_readiness_needs_gameplay_marker_http_and_socket(self):
        for marker, http, socket in ((False, True, True), (True, False, True), (True, True, False)):
            with self.subTest(marker=marker,http=http,socket=socket), tempfile.TemporaryDirectory() as directory:
                log = Path(directory)/"log"
                log.write_bytes(smoke.READY_MARKER if marker else b"not ready")
                process = Mock()
                process.poll.return_value = None
                clock, _ = self.clock()
                with clock, patch.object(smoke, "request_status", return_value=http), \
                        patch.object(smoke, "gameplay_listening", return_value=socket), \
                        self.assertRaisesRegex(RuntimeError,"timed out"):
                    smoke.wait_until_ready(process, log, 1, 2, 3, 1)

    def test_ready_server_stays_alive_for_the_settle_period(self):
        with tempfile.TemporaryDirectory() as directory:
            log = Path(directory)/"log"
            log.write_bytes(smoke.READY_MARKER)
            process = Mock()
            process.poll.return_value = None
            clock, now = self.clock()
            with clock, patch.object(smoke,"request_status",return_value=True) as http, \
                    patch.object(smoke,"gameplay_listening",return_value=True) as gameplay:
                result = smoke.wait_until_ready(process,log,12345,12346,5,1)
            self.assertTrue(result["passed"])
            self.assertGreaterEqual(now[0],1)
            self.assertGreaterEqual(http.call_count,2)
            gameplay.assert_called_once_with(12345)

    def test_crash_after_initial_readiness_still_fails(self):
        with tempfile.TemporaryDirectory() as directory:
            log=Path(directory)/"log"
            log.write_bytes(smoke.READY_MARKER)
            process=Mock()
            clock, now=self.clock()
            process.poll.side_effect=lambda: -1073740791 if now[0] >= 0.5 else None
            with clock, patch.object(smoke,"request_status",return_value=True), \
                    patch.object(smoke,"gameplay_listening",return_value=True), \
                    self.assertRaisesRegex(RuntimeError,"0xC0000409"):
                smoke.wait_until_ready(process,log,1,2,5,2)

    def test_http_probe_connects_only_to_loopback_and_checks_creation(self):
        connection=Mock()
        response=connection.getresponse.return_value
        response.status=200
        response.read.return_value=json.dumps(dict(playersOnline=0,characterCreatorOnline=True)).encode()
        with patch.object(smoke.http.client,"HTTPConnection",return_value=connection) as connect:
            self.assertTrue(smoke.request_status(12345))
        connect.assert_called_once_with("127.0.0.1",12345,timeout=1)
        connection.close.assert_called_once()
        response.read.return_value=b'{"playersOnline":0,"characterCreatorOnline":false}'
        with patch.object(smoke.http.client,"HTTPConnection",return_value=connection):
            self.assertFalse(smoke.request_status(12345))

    def test_failure_cleans_up_only_the_launched_process(self):
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory)
            exe=root/"Oberin Server/Oberin Server.exe"
            exe.parent.mkdir()
            exe.write_bytes(b"fixture")
            process=Mock()
            process.poll.return_value=None
            with patch.object(smoke.sys,"platform","win32"), patch.object(smoke,"free_port",side_effect=[12345,12346]), \
                    patch.object(smoke.subprocess,"Popen",return_value=process) as launch, \
                    patch.object(smoke,"wait_until_ready",side_effect=RuntimeError("fixture failure")), \
                    self.assertRaisesRegex(RuntimeError,"fixture failure"):
                smoke.smoke(root)
            self.assertEqual(launch.call_args.args,([str(exe.resolve())],))
            self.assertEqual(launch.call_args.kwargs['cwd'],exe.parent.resolve())
            world=Path(launch.call_args.kwargs['env']['OBERIN_RUNTIME_SERVER_ROOT'])
            self.assertFalse(world.exists())
            process.terminate.assert_called_once()
            process.wait.assert_called_once_with(timeout=10)
            self.assertNotIn('creationflags',launch.call_args.kwargs)

    def test_timeout_cleanup_escalates_to_kill_with_a_bound(self):
        process=Mock()
        process.poll.return_value=None
        process.wait.side_effect=[subprocess.TimeoutExpired("fixture",10),1]
        smoke.stop(process)
        process.terminate.assert_called_once()
        process.kill.assert_called_once()
        self.assertEqual(process.wait.call_count,2)


if __name__ == '__main__':
    unittest.main()
