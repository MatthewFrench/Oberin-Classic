"""Generate relocatable Linux desktop entries and exec their sibling launchers.

The desktop-entry specification supplies %k as a path or URI. Exec cannot locate
a sibling program directly, so a small Python bootstrap loads this helper from
that location. No package path is interpolated into executable Python code.
"""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import shutil
import signal


LAUNCHERS = {
    "launch-oberin-client.sh": "Oberin Client",
    "launch-oberin-server.sh": "Oberin Server",
}
HELPER_NAME = "linux_desktop_launcher.py"
# Keep %k outside the quoted argument: field expansion inside quotes is undefined.
# URI authorities other than the local host must never select a local helper.
BOOTSTRAP = (
    "import pathlib,runpy,sys,urllib.parse; "
    "p=sys.argv[1]; u=urllib.parse.urlsplit(p); "
    "p=urllib.parse.unquote(u.path) if u.scheme=='file' and "
    "u.netloc in ('','localhost') and not u.query and not u.fragment "
    "else p if not u.scheme else sys.exit('Only local desktop files are supported'); "
    "runpy.run_path(str(pathlib.Path(p).resolve(strict=True).with_name("
    "'linux_desktop_launcher.py')),run_name='__main__')"
)


def write_entry(directory: Path, launcher: str) -> Path:
    """Write a movable desktop entry; terminal launch remains Python-independent."""
    name = LAUNCHERS[launcher]
    shutil.copyfile(Path(__file__), directory / HELPER_NAME)
    entry = directory / ("Launch " + name + ".desktop")
    entry.write_text(
        "[Desktop Entry]\nType=Application\n"
        f"Name={name}\nComment=Launch {name}\n"
        f'Exec=python3 -I -c "{BOOTSTRAP}" %k {launcher}\n'
        "Icon=applications-games\nTerminal=false\nCategories=Game;\n",
        encoding="utf-8",
    )
    entry.chmod(0o755)
    return entry


def launch(launcher: str, arguments: list[str]) -> None:
    """Replace this process with the canonical environment/resource launcher."""
    if launcher not in LAUNCHERS:
        raise ValueError("Unknown Oberin launcher")
    script = Path(__file__).resolve().with_name(launcher)
    # Python ignores these signals at startup. Restore the native launcher's
    # defaults before exec, as subprocess does with restore_signals=True.
    for name in ("SIGPIPE", "SIGXFZ", "SIGXFSZ"):
        if hasattr(signal, name):
            signal.signal(getattr(signal, name), signal.SIG_DFL)
    os.execv(str(script), [str(script), *arguments])


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true")
    parser.add_argument("location", help="Package directory or desktop entry location")
    parser.add_argument("launcher", choices=LAUNCHERS)
    parser.add_argument("arguments", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    if args.write:
        write_entry(Path(args.location), args.launcher)
    else:
        launch(args.launcher, args.arguments)


if __name__ == "__main__":
    main()
