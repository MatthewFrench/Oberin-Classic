"""Launch a native development package without rebuilding or replacing its data.

The justfile calls this standard-library helper. It also works directly:
    python3 OberinGame/tools/run_native.py server
Use --variant release to run packages produced by `just release`.
"""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import platform
import signal
import subprocess
import sys
from typing import Mapping


REPOSITORY = Path(__file__).resolve().parents[2]


def host_tag(system: str, machine: str) -> str:
    systems = {"Linux": "linux", "Darwin": "macos", "Windows": "windows"}
    architectures = {"amd64": "x86_64", "x64": "x86_64", "aarch64": "arm64"}
    if system not in systems:
        raise ValueError(f"Unsupported native host: {system}")
    machine = architectures.get(machine.lower(), machine.lower())
    if machine not in ("x86_64", "arm64"):
        raise ValueError(f"Unsupported native architecture: {machine}")
    return f"{systems[system]}-{machine}"


def default_state_root(component: str, system: str, env: Mapping[str, str], home: Path) -> Path:
    if system == "Windows":
        base = Path(env.get("LOCALAPPDATA") or home / "AppData" / "Local")
    elif system == "Darwin":
        base = home / "Library" / "Application Support"
    else:
        base = Path(env.get("XDG_DATA_HOME") or home / ".local" / "share")
    return base / "Oberin" / f"Dev {component.title()}"


def prepare_launch(component: str, variant: str, repository: Path,
                   system: str, machine: str, environment: Mapping[str, str],
                   home: Path) -> tuple[Path, dict[str, str]]:
    """Resolve and validate before creating any state; preserve existing worlds."""
    if component not in ("client", "server") or variant not in ("debug", "release"):
        raise ValueError("Expected client/server and debug/release")
    name = f"Oberin {component.title()}"
    package = repository / "dist" / variant / host_tag(system, machine) / name
    if system == "Linux":
        executable = package / f"launch-oberin-{component}.sh"
    elif system == "Darwin":
        executable = package / f"{name}.app" / "Contents" / "MacOS" / name
    else:
        executable = package / f"{name}.exe"
    if not executable.is_file():
        command = "just build" if variant == "debug" else "just release"
        raise ValueError(f"Package missing: {executable}\nRun `{command}` first.")

    env = dict(environment)
    variable = f"OBERIN_RUNTIME_{component.upper()}_ROOT"
    override = env.get(variable)
    root = Path(override) if override else default_state_root(component, system, env, home)
    if not root.is_absolute():
        raise ValueError(f"{variable} must be an absolute path: {root}")
    root = root.resolve()
    # Reject symlink aliases too. A rebuild must never erase the chosen state.
    for generated in (repository / "dist", repository / "build", repository / "OberinGame" / "build"):
        generated = generated.resolve()
        if root == generated or generated in root.parents or root in generated.parents:
            raise ValueError(f"{variable} must be outside build/package output: {root}")
    env[variable] = str(root)
    if component == "server":
        # This shortcut is deliberately local. Hosting instructions cover other
        # bind addresses; inherited settings must not expose account passwords.
        env["OBERIN_CHARACTER_CREATION_BIND_ADDRESS"] = "127.0.0.1"
        if not root.exists():
            root.mkdir(parents=True, mode=0o700)
            (root / "CC Status").write_text("On\n", encoding="utf-8")
        elif not root.is_dir():
            raise ValueError(f"Server root is not a directory: {root}")
        # Never recreate this marker in an existing world: /ccoff is persistent.
    if system == "Linux":
        # Classic FindFolder preferences predate runtime-root overrides and use
        # XDG_CONFIG_HOME. Isolate these too without touching shared preferences.
        config = root / "config"
        config.mkdir(parents=True, exist_ok=True, mode=0o700)
        env["XDG_CONFIG_HOME"] = str(config)
    return executable, env


def wait_for_windows(executable: Path, env: Mapping[str, str]) -> int:
    # The child shares this console and receives Ctrl-C too. subprocess.call's
    # exception cleanup would kill it before the server can finish saving.
    child = subprocess.Popen([str(executable)], cwd=executable.parent, env=env)
    while True:
        try:
            return child.wait()
        except KeyboardInterrupt:
            print("Waiting for Oberin to finish shutting down...", flush=True)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("component", choices=("client", "server"))
    parser.add_argument("--variant", choices=("debug", "release"), default="debug")
    parser.add_argument("--headless", action="store_true", help="Server only: use SDL dummy video/audio")
    args = parser.parse_args()
    if args.headless and args.component != "server":
        parser.error("--headless is only supported for the server")
    try:
        executable, env = prepare_launch(args.component, args.variant, REPOSITORY,
                                         platform.system(), platform.machine(), os.environ, Path.home())
        if args.headless:
            env.update(SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        print(f"Launching {executable}", flush=True)
        print(f"Writable state: {env[f'OBERIN_RUNTIME_{args.component.upper()}_ROOT']}", flush=True)
        if args.component == "server":
            print("Account HTTP is loopback-only. Native gameplay listeners still need a firewall/private network.", flush=True)
        if os.name == "nt":
            return wait_for_windows(executable, env)
        # Replace this process so Ctrl-C and the native shutdown path work as
        # with the packaged launcher. Undo Python's inherited ignored signals.
        for name in ("SIGPIPE", "SIGXFZ", "SIGXFSZ"):
            if hasattr(signal, name):
                signal.signal(getattr(signal, name), signal.SIG_DFL)
        os.chdir(executable.parent)
        os.execve(str(executable), [str(executable)], env)
    except (OSError, ValueError) as error:
        print(f"Cannot launch Oberin: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
