#!/usr/bin/env python3
"""Run the same native validation locally and in GitHub Actions. Never publishes."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys

GAME = Path(__file__).resolve().parents[2]


def run(*args):
    print("+ " + " ".join(map(str, args)), flush=True)
    subprocess.run(list(map(str, args)), cwd=GAME, check=True)


def check_linux_desktop(package_root):
    """The headless playtest alone also passes with a dummy-only SDL build."""
    import ctypes
    for role in ("Client", "Server"):
        library = (package_root / ("Oberin " + role) / "libSDL3.so.0").resolve(strict=True)
        if library.parent != package_root / ("Oberin " + role):
            raise ValueError("SDL must be bundled beside the Linux application")
        sdl = ctypes.CDLL(str(library))
        for subsystem, required in (("Audio", {"alsa", "pulseaudio", "pipewire"}),
                                    ("Video", {"x11"})):
            count = getattr(sdl, "SDL_GetNum" + subsystem + "Drivers")
            driver = getattr(sdl, "SDL_Get" + subsystem + "Driver")
            driver.argtypes = [ctypes.c_int]
            driver.restype = ctypes.c_char_p
            names = {driver(i).decode("ascii") for i in range(count())}
            print(role, subsystem, "drivers:", ", ".join(sorted(names)), flush=True)
            if not names.intersection(required):
                raise ValueError(f"Linux {role} lacks a desktop {subsystem} driver")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--release", action="store_true", help="also test and package Release")
    parser.add_argument("--community", action="store_true",
                        help="enforce public source and self-contained player packages")
    args = parser.parse_args()
    os.environ.setdefault("CMAKE_BUILD_PARALLEL_LEVEL", "3")
    os.environ.setdefault("SDL_AUDIODRIVER", "dummy")
    os.environ.setdefault("SDL_RENDER_DRIVER", "software")
    os.environ.setdefault("OBERIN_OPENPLAY_LOOPBACK_ONLY", "1")
    options = []
    if args.community:
        run(sys.executable, "tools/ci/release.py", "check-source")
        options.append("-DOBERIN_REQUIRE_CURL=ON")
        if sys.platform == "darwin":
            options.append("-DCMAKE_OSX_DEPLOYMENT_TARGET=26.0")
        if sys.platform == "win32":
            os.environ["OBERIN_REQUIRE_WINDOWS_CRT"] = "1"
        # An extracted community archive has no .git. A subsequent checkout
        # of that import should use its own commit instead of the import ID.
        manifest = GAME.parent / "COMMUNITY_SOURCE.json"
        if not (GAME.parent / ".git").exists() and manifest.is_file():
            # GitHub's automatic source ZIP may contain the public profile
            # without a revision. The versioned source exporter adds one.
            revision = json.loads(manifest.read_text(encoding="utf-8")).get("source_commit")
            if revision is not None:
                if not isinstance(revision, str) or not re.fullmatch(r"[0-9a-f]{40}", revision):
                    raise ValueError("Invalid source commit in COMMUNITY_SOURCE.json")
                options.append("-DOBERIN_BUILD_PROVENANCE_OVERRIDE=" + revision[:12])
    if sys.platform == "win32":
        os.environ["OBERIN_EFFECTS_BASELINE_ARCH"] = "x86_64-macos"
        os.environ["OBERIN_CREATURES_BASELINE_ARCH"] = "x86_64-macos"
    run(sys.executable, "-m", "unittest", "discover", "-s", "tools/tests", "-v")
    run("cmake", "-DOBERIN_RESOURCE_SCOPE=all", "-P", "cmake/preflight_resource_layout.cmake")
    for variant in (["debug", "release"] if args.release else ["debug"]):
        release = variant == "release"
        configure_args = []
        if sys.platform == "darwin":
            # The SDK curl links to /usr/lib, not an unbundled Homebrew dylib.
            sdk = subprocess.check_output(["xcrun", "--show-sdk-path"], text=True).strip()
            configure_args = ["-DCMAKE_OSX_SYSROOT=" + sdk]
        elif sys.platform == "win32" and os.environ.get("VCPKG_TARGET_TRIPLET"):
            configure_args = ["-DVCPKG_TARGET_TRIPLET=" + os.environ["VCPKG_TARGET_TRIPLET"]]
        run("cmake", "--preset", "all-ninja-release" if release else "all-ninja", *configure_args, *options)
        run("cmake", "--build", "--preset", "all-ninja-ci-release-no-bench" if release else "native-debug-full")
        command = ["ctest", "--preset", "all-ninja-release-required-no-bench" if release else "native-debug-full",
                   "--no-tests=error", "--output-junit", str(GAME / "build" / (variant + "-tests.xml"))]
        if sys.platform.startswith("linux") and not os.environ.get("DISPLAY"):
            command = ["xvfb-run", "--auto-servernum"] + command
        run(*command)
        build_dir = GAME / "build" / ("build_all_ninja_release" if release else "build_all_ninja")
        run("cmake", "-DVARIANT=" + variant, "-DRUN_WORKFLOW_BUILDS=OFF",
            "-DBUILD_DIR=" + str(build_dir),
            "-P", "tools/ci/package_native_host.cmake")
        archives = GAME.parent / "dist" / "archives" / variant
        run(sys.executable, "tools/ci/release.py", "verify", "--directory", archives)
        if args.community:
            expected = os.environ.get("OBERIN_EXPECTED_PLATFORM")
            if expected and not (archives / f"SHA256SUMS-{expected}.txt").is_file():
                raise ValueError("Build did not produce the expected platform: " + expected)
            if release:
                from shipping import check_bundle
                for path in archives.glob("Oberin-*-release.*"):
                    role = path.name.split("-")[1]
                    platform = path.name.split("-", 3)[3].split("-release.")[0]
                    check_bundle(path, role, platform)
                if sys.platform == "linux":
                    check_linux_desktop(GAME.parent / "dist/release/linux-x86_64")
        if release and sys.platform in ("darwin", "linux"):
            run(sys.executable, "tools/ci/packaged_playtest.py")
        elif release and sys.platform == "win32":
            run(sys.executable, "tools/ci/windows_package_smoke.py",
                "--packages", GAME.parent / "dist/release/windows-x86_64", "--starts", "5")


if __name__ == "__main__":
    main()
