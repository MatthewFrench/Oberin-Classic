#!/usr/bin/env python3
"""Start the shipped Windows Release server in a disposable local world."""
import argparse
import errno
import http.client
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time

READY_MARKER = b"Network initialization complete after"


def free_port(*, gameplay=False):
    # Windows can reserve different port ranges for TCP and UDP. Pick a
    # compatible test fixture before starting the server exactly once.
    for _ in range(32):
        with socket.socket() as endpoint:
            endpoint.bind(("127.0.0.1", 0))
            port = endpoint.getsockname()[1]
            if gameplay:
                with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as udp:
                    try:
                        udp.bind(("127.0.0.1", port))
                    except OSError as error:
                        if error.errno not in (errno.EACCES, errno.EADDRINUSE) and getattr(
                                error, "winerror", None) not in (10013, 10048):
                            raise
                        continue
            return port
    raise RuntimeError("No shared TCP and UDP port available for the test world")


def server_environment(world, game_port, http_port):
    environment = {key: value for key, value in os.environ.items()
                   if not key.upper().startswith(("OBERIN_", "DYLD_", "LD_"))
                   and key.upper() not in ("OPENPLAY_LIB", "SDL_VIDEODRIVER", "SDL_VIDEO_DRIVER",
                                           "SDL_AUDIODRIVER", "SDL_AUDIO_DRIVER", "SDL_RENDER_DRIVER")}
    environment.update(OBERIN_RUNTIME_SERVER_ROOT=str(world), OBERIN_OPENPLAY_LOOPBACK_ONLY="1",
                       OBERIN_SERVER_TCP_PORT=str(game_port), OBERIN_CHARACTER_CREATION_PORT=str(http_port),
                       OBERIN_CHARACTER_CREATION_BIND_ADDRESS="127.0.0.1", OBERIN_STRICT_RESOURCE_CHECKS="1",
                       SDL_VIDEODRIVER="windows", SDL_AUDIODRIVER="dummy")
    return environment


def request_status(port):
    connection = http.client.HTTPConnection("127.0.0.1", port, timeout=1)
    try:
        connection.request("GET", "/status")
        response = connection.getresponse()
        if response.status != 200:
            return False
        value = json.loads(response.read(65536))
        return isinstance(value, dict) and value.get("playersOnline") == 0 and value.get("characterCreatorOnline") is True
    except (OSError, http.client.HTTPException, ValueError):
        return False
    finally:
        connection.close()


def gameplay_listening(port):
    try:
        with socket.create_connection(("127.0.0.1", port), timeout=1):
            return True
    except OSError:
        return False


def diagnostics(process, log):
    # Summarize fixed milestones. Raw server output may contain machine paths.
    data = log.read_bytes()[-65536:] if log.exists() else b""
    code = process.poll()
    return dict(exit_code=code, exit_hex=None if code is None else f"0x{code & 0xffffffff:08X}",
                worker_thread_created=b"Worker thread created:" in data,
                networking_initialized=READY_MARKER in data)


def wait_until_ready(process, log, game_port, http_port, timeout, settle_seconds):
    deadline = time.monotonic() + timeout
    ready_at = None
    while time.monotonic() < deadline:
        if process.poll() is not None:
            raise RuntimeError("Packaged server exited during startup: " + json.dumps(diagnostics(process, log)))
        if ready_at is None:
            data = log.read_bytes()[-65536:] if log.exists() else b""
            if READY_MARKER in data and request_status(http_port) and gameplay_listening(game_port):
                ready_at = time.monotonic()
        elif time.monotonic() - ready_at >= settle_seconds:
            if process.poll() is None and request_status(http_port):
                return dict(passed=True, native_windows_video=True, account_creation_enabled=True,
                            gameplay_listening=True, steady_seconds=settle_seconds)
            raise RuntimeError("Packaged server lost readiness: " + json.dumps(diagnostics(process, log)))
        time.sleep(0.2)
    raise RuntimeError("Packaged server startup timed out: " + json.dumps(diagnostics(process, log)))


def stop(process):
    if process.poll() is None:
        process.terminate()
        try:
            process.wait(timeout=10)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait(timeout=10)


def smoke(package, timeout=90, settle_seconds=15):
    if sys.platform != "win32":
        raise ValueError("This smoke test requires native Windows")
    if not 0 < settle_seconds < timeout <= 300:
        raise ValueError("Use a positive settle time shorter than the startup timeout, at most 300 seconds")
    executable = package.resolve() / "Oberin Server" / "Oberin Server.exe"
    if not executable.is_file():
        raise ValueError("The packaged Oberin Server.exe is missing")
    with tempfile.TemporaryDirectory(prefix="oberin-windows-smoke-") as temporary:
        root = Path(temporary)
        world = root / "Test World"
        world.mkdir()
        game_port = free_port(gameplay=True)
        for _ in range(32):
            http_port = free_port()
            if http_port != game_port:
                break
        else:
            raise RuntimeError("No distinct account-service port available for the test world")
        log = root / "server-startup.log"
        environment = server_environment(world, game_port, http_port)
        with log.open("wb") as output:
            process = subprocess.Popen([str(executable)], cwd=executable.parent, env=environment,
                                       stdout=output, stderr=subprocess.STDOUT)
            try:
                result = wait_until_ready(process, log, game_port, http_port, timeout, settle_seconds)
                if (world / "CC Status").read_text().strip() != "On":
                    raise RuntimeError("The fresh packaged world did not persist enabled character creation")
                return result
            finally:
                # This disposable world has no player accounts. Termination is
                # cleanup, not a test of normal account-save shutdown behavior.
                stop(process)


def smoke_series(package, timeout=90, settle_seconds=15, starts=1):
    """Require every independent startup to succeed; never retry a failure."""
    if type(starts) is not int or not 1 <= starts <= 20:
        raise ValueError("Use between 1 and 20 independent startups")
    if not 0 < settle_seconds < timeout <= 300:
        raise ValueError("Use a positive settle time shorter than the startup timeout, at most 300 seconds")
    results = []
    for index in range(starts):
        # Exercise startup races repeatedly, keeping the full readiness hold
        # on the last run. Each smoke() owns a fresh world and cleans it up.
        steady = settle_seconds if index == starts - 1 else min(2, settle_seconds)
        print(f"Checking packaged Windows server startup {index + 1}/{starts}...", flush=True)
        try:
            results.append(smoke(package, timeout, steady))
        except (ValueError, RuntimeError, OSError) as error:
            raise RuntimeError(f"Packaged Windows server startup {index + 1}/{starts} failed: {error}") from None
    if starts == 1:
        return results[0]
    return dict(passed=True, starts=starts, results=results)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--packages", type=Path, required=True, help="Folder containing Oberin Server")
    parser.add_argument("--report", type=Path)
    parser.add_argument("--timeout", type=float, default=90)
    parser.add_argument("--settle-seconds", type=float, default=15)
    parser.add_argument("--starts", type=int, default=1,
                        help="Independent fresh-world starts (1–20). Earlier runs hold readiness for at most 2 seconds.")
    args = parser.parse_args()
    result = smoke_series(args.packages, args.timeout, args.settle_seconds, args.starts)
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(result, indent=2) + "\n")
    print("Packaged Windows server passed native-window startup, loopback gameplay and account-service readiness checks.")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, RuntimeError, OSError) as error:
        raise SystemExit(str(error))
