"""Synthetic launcher/path tests; these do not establish native platform parity."""

import importlib.util
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import Mock, patch


SPEC = importlib.util.spec_from_file_location("run_native", Path(__file__).resolve().parents[1] / "run_native.py")
cli = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(cli)


class LaunchTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="oberin commands with spaces ")
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name).resolve()
        self.repo = self.root / "repository with spaces"
        self.home = self.root / "user home"

    def package(self, component="server", system="Linux", machine="x86_64", variant="debug"):
        name = "Oberin " + component.title()
        directory = self.repo / "dist" / variant / cli.host_tag(system, machine) / name
        if system == "Linux":
            executable = directory / f"launch-oberin-{component}.sh"
        elif system == "Darwin":
            executable = directory / f"{name}.app" / "Contents" / "MacOS" / name
        else:
            executable = directory / f"{name}.exe"
        executable.parent.mkdir(parents=True, exist_ok=True)
        executable.touch()
        return executable

    def prepare(self, component="server", system="Linux", machine="x86_64", env=None, variant="debug"):
        return cli.prepare_launch(component, variant, self.repo, system, machine, env or {}, self.home)

    def test_host_arch_aliases_and_unsupported_hosts(self):
        for system, machine, expected in (("Windows", "AMD64", "windows-x86_64"),
                                           ("Darwin", "arm64", "macos-arm64"),
                                           ("Linux", "aarch64", "linux-arm64")):
            self.assertEqual(cli.host_tag(system, machine), expected)
        for system, machine in (("Other", "x86_64"), ("Linux", "unknown")):
            with self.assertRaises(ValueError):
                cli.host_tag(system, machine)

    def test_missing_package_does_not_create_state(self):
        with self.assertRaisesRegex(ValueError, "just build"):
            self.prepare()
        self.assertFalse(self.home.exists())

    def test_first_world_enables_creation_and_forces_loopback(self):
        executable = self.package()
        actual, env = self.prepare(env={"OBERIN_CHARACTER_CREATION_BIND_ADDRESS": "0.0.0.0"})
        self.assertEqual(actual, executable)
        self.assertEqual(env["OBERIN_CHARACTER_CREATION_BIND_ADDRESS"], "127.0.0.1")
        state = Path(env["OBERIN_RUNTIME_SERVER_ROOT"])
        self.assertNotIn(self.repo, state.parents)
        self.assertEqual((state / "CC Status").read_text(), "On\n")

    def test_disabled_creation_and_live_data_survive_relaunch(self):
        self.package()
        _, env = self.prepare()
        state = Path(env["OBERIN_RUNTIME_SERVER_ROOT"])
        (state / "CC Status").unlink()
        (state / "World Save").write_bytes(b"existing test world")
        self.prepare()
        self.assertFalse((state / "CC Status").exists())
        self.assertEqual((state / "World Save").read_bytes(), b"existing test world")

    def test_existing_marker_is_not_overwritten(self):
        self.package()
        _, env = self.prepare()
        marker = Path(env["OBERIN_RUNTIME_SERVER_ROOT"]) / "CC Status"
        marker.write_text("existing marker")
        self.prepare()
        self.assertEqual(marker.read_text(), "existing marker")

    def test_existing_empty_directory_does_not_enable_creation(self):
        self.package()
        state = self.root / "operator selected state"
        state.mkdir()
        _, env = self.prepare(env={"OBERIN_RUNTIME_SERVER_ROOT": str(state)})
        self.assertEqual(env["OBERIN_RUNTIME_SERVER_ROOT"], str(state))
        self.assertFalse((state / "CC Status").exists())

    def test_relative_root_and_generated_output_are_rejected(self):
        self.package()
        for state in (Path("relative"), self.repo / "dist" / "live", self.repo / "OberinGame" / "build" / "live", self.repo):
            with self.subTest(state=state), self.assertRaises(ValueError):
                self.prepare(env={"OBERIN_RUNTIME_SERVER_ROOT": str(state)})

    @unittest.skipIf(os.name == "nt", "symlink permission differs on Windows")
    def test_symlink_into_output_is_rejected(self):
        self.package()
        alias = self.root / "state alias"
        alias.symlink_to(self.repo / "dist", target_is_directory=True)
        with self.assertRaises(ValueError):
            self.prepare(env={"OBERIN_RUNTIME_SERVER_ROOT": str(alias / "live")})

    def test_mac_windows_package_paths_and_roots_with_spaces(self):
        for system, machine in (("Darwin", "arm64"), ("Darwin", "x86_64"), ("Windows", "AMD64")):
            with self.subTest(system=system, machine=machine):
                executable = self.package(system=system, machine=machine)
                actual, env = self.prepare(system=system, machine=machine)
                self.assertEqual(actual, executable)
                self.assertIn("Dev Server", env["OBERIN_RUNTIME_SERVER_ROOT"])

    def test_client_isolated_from_server_and_retains_other_environment(self):
        self.package(component="client")
        _, env = self.prepare(component="client", env={"SDL_RENDER_DRIVER": "software"})
        self.assertEqual(env["SDL_RENDER_DRIVER"], "software")
        self.assertIn("Dev Client", env["OBERIN_RUNTIME_CLIENT_ROOT"])
        self.assertNotIn("OBERIN_CHARACTER_CREATION_BIND_ADDRESS", env)
        self.assertTrue(Path(env["XDG_CONFIG_HOME"]).is_dir())
        self.assertEqual(Path(env["XDG_CONFIG_HOME"]).parent, Path(env["OBERIN_RUNTIME_CLIENT_ROOT"]))

    def test_release_selection(self):
        executable = self.package(variant="release")
        self.assertEqual(self.prepare(variant="release")[0], executable)

    def test_windows_interrupt_waits_for_native_shutdown_without_killing(self):
        child = Mock()
        child.wait.side_effect = [KeyboardInterrupt, KeyboardInterrupt, 0]
        executable = self.package(system="Windows", machine="AMD64")
        with patch.object(cli.subprocess, "Popen", return_value=child), patch("builtins.print"):
            self.assertEqual(cli.wait_for_windows(executable, {}), 0)
        self.assertEqual(child.wait.call_count, 3)
        child.kill.assert_not_called()
        child.terminate.assert_not_called()

    def test_invalid_headless_client_rejected_before_launch(self):
        import sys
        result = subprocess.run([sys.executable, str(Path(cli.__file__)), "client", "--headless"], capture_output=True, text=True)
        self.assertEqual(result.returncode, 2)
        self.assertIn("only supported for the server", result.stderr)


class PackagingSafetyTests(unittest.TestCase):
    def test_bad_build_directory_does_not_replace_existing_output(self):
        script = Path(__file__).resolve().parents[1] / "ci" / "package_native_host.cmake"
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory)
            output = base / "package"
            output.mkdir()
            marker = output / "keep.txt"
            marker.write_text("last good package")
            for build in (base / "missing", output / "build"):
                with self.subTest(build=build):
                    result = subprocess.run(["cmake", f"-DOUT_ROOT={output}", f"-DBUILD_DIR={build}",
                                             "-DRUN_WORKFLOW_BUILDS=OFF", "-P", str(script)],
                                            capture_output=True, text=True)
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn("BUILD_DIR", result.stderr)
                    self.assertEqual(marker.read_text(), "last good package")

    def test_output_overlap_fails_before_build_and_preserves_live_data(self):
        script = Path(__file__).resolve().parents[1] / "ci" / "package_native_host.cmake"
        with tempfile.TemporaryDirectory(prefix="oberin package spaces ") as directory:
            base = Path(directory)
            for variable in ("OBERIN_RUNTIME_SERVER_ROOT", "OBERIN_RUNTIME_CLIENT_ROOT",
                             "OBERIN_RUNTIME_SERVER_SEED_ROOT"):
                for relation in ("same", "child", "parent"):
                    output = base / variable / relation / "output"
                    state = output if relation == "same" else output / "state" if relation == "child" else output.parent
                    state.mkdir(parents=True)
                    marker = state / "keep.txt"
                    marker.write_text("preserve this state")
                    env = dict(os.environ, **{variable: str(state)})
                    result = subprocess.run(["cmake", f"-DOUT_ROOT={output}", "-P", str(script)], env=env,
                                            capture_output=True, text=True)
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn("OUT_ROOT overlaps", result.stderr)
                    self.assertEqual(marker.read_text(), "preserve this state")


@unittest.skipUnless(shutil.which("bash") and shutil.which("ninja"), "Bash and Ninja required for synthetic package builds")
class MultiplayerPackageGuardTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="oberin package guard ")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()
        self.game = self.root / "game"
        self.output = self.root / "package"
        self.output.mkdir()
        self.marker = self.output / "existing.txt"
        self.marker.write_text("previous package")
        self.script = Path(__file__).resolve().parents[1] / "ci/package_native_host.cmake"
        self.write("CMakeLists.txt", """cmake_minimum_required(VERSION 3.25)
project(PackageGuardFixture NONE)
option(OBERIN_MULTIPLAYER_TEST "Test driver" OFF)
file(WRITE "${CMAKE_SOURCE_DIR}/configured.txt" "configured")
string(TOLOWER "${CMAKE_BUILD_TYPE}" variant)
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/client/${variant}" "${CMAKE_BINARY_DIR}/server/${variant}")
add_custom_target(fixture_apps
  COMMAND "${CMAKE_COMMAND}" -E touch "${CMAKE_SOURCE_DIR}/built.txt")
if(ENABLE_DURING_BUILD)
  add_custom_command(TARGET fixture_apps POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -DBUILD_DIR=${CMAKE_BINARY_DIR} -P "${CMAKE_SOURCE_DIR}/enable.cmake")
endif()
""")
        self.write("enable.cmake",
                   'file(APPEND "${BUILD_DIR}/CMakeCache.txt" "\\nOBERIN_MULTIPLAYER_TEST:BOOL=ON\\n")\n')
        self.write("tools/package_platform_bundle.sh", """#!/bin/sh
set -eu
while [ "$#" -gt 0 ]; do
  case "$1" in
    --platform) platform="$2";;
    --arch) arch="$2";;
    --out-root) output="$2";;
  esac
  shift 2
done
mkdir -p "$output/$platform-$arch/Oberin Client" "$output/$platform-$arch/Oberin Server"
echo fixture > "$output/$platform-$arch/Oberin Client/application.stub"
echo fixture > "$output/$platform-$arch/Oberin Server/application.stub"
""")
        self.write("cmake/OberinVersion.cmake", 'set(OBERIN_APP_VERSION "1.2.3")\n')
        self.write("cmake/stage_package_notices.cmake", 'file(MAKE_DIRECTORY "${DEST_DIR}")\n')
        self.write("tools/ci/finalize_package_tree.cmake", "")
        for role in ("CLIENT", "SERVER"):
            self.write(f"cmake/package_docs/{role}_README.txt", "fixture")
        for launcher in ("Start Local World.command", "Start Local World.cmd", "start-local-world.sh"):
            self.write("cmake/package_docs/" + launcher, "fixture")
        for helper in ("bootstrap_admin.py", "create_account.py"):
            self.write("tools/" + helper, "# fixture\n")
        self.presets()

    def write(self, relative, text):
        path = self.game / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        # Synthetic shell scripts must use LF even on a Windows test host.
        path.write_bytes(text.encode("utf-8"))
        return path

    def presets(self, enabled="OFF", enable_during_build=False):
        configure, build, workflows = [], [], []
        for variant in ("debug", "release"):
            suffix = "" if variant == "debug" else "_release"
            name = "all-ninja" if variant == "debug" else "all-ninja-release"
            for configure_name, directory, build_name in (
                    (name, "build_all_ninja" + suffix, f"native-{variant}-apps"),
                    ("client-ninja-linux-gui" + ("-release" if variant == "release" else ""),
                     "build_client_ninja_linux_gui" + suffix, f"gui-{variant}")):
                configure.append({"name": configure_name, "generator": "Ninja",
                                  "binaryDir": "${sourceDir}/build/" + directory,
                                  "cacheVariables": {"CMAKE_BUILD_TYPE": variant.title(),
                                                     "OBERIN_MULTIPLAYER_TEST": enabled,
                                                     "ENABLE_DURING_BUILD": "ON" if enable_during_build else "OFF"}})
                build.append({"name": build_name, "configurePreset": configure_name, "targets": ["fixture_apps"]})
                if build_name.startswith("gui-"):
                    workflows.append({"name": f"client-ninja-linux-gui-{variant}-workflow",
                                      "steps": [{"type": "configure", "name": configure_name},
                                                {"type": "build", "name": build_name}]})
        self.write("CMakePresets.json", json.dumps({"version": 6, "configurePresets": configure,
                                                   "buildPresets": build, "workflowPresets": workflows}))

    def tree(self, name, enabled="OFF", roles=("client", "server"), variant="debug"):
        path = self.game / "build" / name
        for role in roles:
            (path / role / variant).mkdir(parents=True, exist_ok=True)
        path.mkdir(parents=True, exist_ok=True)
        cache = "" if enabled is None else f"OBERIN_MULTIPLAYER_TEST:BOOL={enabled}\n"
        (path / "CMakeCache.txt").write_text(cache)
        return path

    def package(self, variant="debug", platform="macos", automatic=False, build=None):
        command = ["cmake", f"-DGAME_DIR={self.game}", f"-DOUT_ROOT={self.output}",
                   f"-DVARIANT={variant}", f"-DHOST_PLATFORM={platform}",
                   "-DCMAKE_HOST_SYSTEM_PROCESSOR=x86_64", "-DRUN_SMOKE_CHECK=OFF",
                   f"-DRUN_WORKFLOW_BUILDS={'ON' if automatic else 'OFF'}",
                   "-DOBERIN_MULTIPLAYER_TEST=OFF"]
        if build:
            command.append(f"-DBUILD_DIR={build}")
        return subprocess.run([*command, "-P", str(self.script)], capture_output=True, text=True)

    def rejected(self, result):
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("OBERIN_MULTIPLAYER_TEST is enabled", " ".join(result.stderr.split()))
        self.assertEqual(self.marker.read_text(), "previous package")
        self.assertFalse((self.root / "archives").exists())

    def accepted(self, result, variant="debug"):
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertFalse(self.marker.exists())
        self.assertEqual(len(list((self.root / "archives" / variant).glob("Oberin-*.tar.gz"))), 2)

    def test_explicit_build_rejects_enabled_cache_despite_script_override(self):
        for variant in ("debug", "release"):
            for value in ("ON", "TRUE", "YES", "1"):
                with self.subTest(variant=variant, value=value):
                    build = self.tree("explicit", value, variant=variant)
                    self.rejected(self.package(variant=variant, build=build))

    def test_selected_mac_component_fallback_rejects_either_test_app(self):
        for role in ("client", "server"):
            with self.subTest(role=role):
                for component in ("client", "server"):
                    self.tree(f"build_{component}_ninja_release_x86_64",
                              "ON" if component == role else "OFF",
                              roles=(component,), variant="release")
                self.rejected(self.package(variant="release"))

    def test_selected_shared_fallback_rejects_test_apps(self):
        self.tree("build_all_ninja_x86_64", "ON")
        self.rejected(self.package())

    def test_automatic_build_rejects_existing_enabled_cache_before_configure(self):
        self.tree("build_all_ninja", "ON")
        self.rejected(self.package(automatic=True))
        self.assertFalse((self.game / "configured.txt").exists())

    def test_automatic_build_rechecks_configure_and_build_results(self):
        self.presets(enabled="ON")
        self.rejected(self.package(automatic=True))
        self.assertTrue((self.game / "configured.txt").is_file())
        self.assertFalse((self.game / "built.txt").exists())
        # A build step can regenerate its cache. Check it again before staging.
        self.presets(enabled="OFF", enable_during_build=True)
        build = self.game / "build/build_all_ninja"
        shutil.rmtree(build)
        self.rejected(self.package(automatic=True))
        self.assertTrue((self.game / "built.txt").is_file())

    def test_linux_gui_fallback_is_checked_before_output_replacement(self):
        self.tree("build_all_ninja", roles=("server",))
        gui = self.tree("build_client_ninja_linux_gui", "ON", roles=("client",))
        self.rejected(self.package(platform="linux"))
        self.assertFalse((self.game / "configured.txt").exists())
        # Check a flag introduced by the fallback workflow too.
        (gui / "CMakeCache.txt").write_text("OBERIN_MULTIPLAYER_TEST:BOOL=OFF\n")
        self.presets(enabled="ON")
        self.rejected(self.package(platform="linux"))

    def test_explicit_ordinary_or_older_build_still_packages(self):
        for value in ("OFF", None):
            with self.subTest(value=value):
                self.marker.write_text("previous package")
                build = self.tree("explicit", value)
                self.accepted(self.package(build=build))

    def test_unused_test_tree_does_not_block_ordinary_selected_tree(self):
        self.tree("build_all_ninja")
        self.tree("build_client_ninja_linux_gui", "ON", roles=("client",))
        self.accepted(self.package(platform="linux"))

    def test_ordinary_linux_gui_fallback_still_packages(self):
        self.tree("build_all_ninja", roles=("server",))
        self.tree("build_client_ninja_linux_gui", roles=("client",))
        self.accepted(self.package(platform="linux"))
        self.assertTrue((self.game / "built.txt").is_file())

    def test_normal_automatic_build_still_packages_both_variants(self):
        for variant in ("debug", "release"):
            with self.subTest(variant=variant):
                self.marker.write_text("previous package")
                self.accepted(self.package(variant=variant, automatic=True), variant)


class PackageBinaryGuardTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="oberin staged binaries ")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()
        self.script = Path(__file__).resolve().parents[1] / "ci/package_smoke_check.cmake"

    def stage(self, output, platform, role):
        component = output / ("Oberin " + role)
        files = ["README.txt", *("Legal/" + name for name in
                                 ("LICENSE", "ASSETS_LICENSE.md", "TRADEMARKS.md", "README.txt"))]
        if role == "Server":
            files += ["tools/create_account.py", "tools/bootstrap_admin.py"]
        for name in files:
            path = component / name
            path.parent.mkdir(parents=True, exist_ok=True)
            # Documentation may discuss the test option without being a test binary.
            path.write_text("Do not distribute OBERIN_TEST_COMMAND builds.\n")
        resource_files = ["Healthbar Settings.txt", "Oberin World",
                          f"Oberin{role}.rsrc", f"Oberin{role}.rsrc.rsrc"]
        resource_dirs = ["Oberin Graphics", "fonts", "Oberin Logs"]
        if role == "Client":
            resource_dirs += ["Oberin Sounds"]
        else:
            resource_files += ["Server Settings"]
        if platform == "macos":
            bundle = component / f"Oberin {role}.app"
            executable = bundle / "Contents/MacOS" / ("Oberin " + role)
            resources = bundle / "Contents/Resources"
            if role == "Server":
                resource_files += ["Chests Settings", "Custom Trade Settings", "Item Settings",
                                   "Lighting Areas", "Login Message", "NPC Settings", "Weapon Settings",
                                   "Oberin Config/Server Runtime Config.json"]
                resource_dirs += ["Accounts", "Creature Settings", "Oberin Halls", "Oberin Signs",
                                  "AKA IP", "AKA Mac", "CC Logs", "GM Logs", "Oberin Containers"]
            header = b"\xcf\xfa\xed\xfe"
        else:
            resources = component
            executable = component / ("Oberin " + role + (".exe" if platform == "windows" else ""))
            if platform == "windows":
                resource_files += ["SDL3.dll", "OpenPlay.dll", "OpenPlay Modules/TCPIP.dll",
                                   "OberinAppIcon.ico", "OberinAssetFile.ico",
                                   "Apply Asset File Icons.bat", "desktop.ini"]
                header = b"MZ\x00\xff"
            else:
                resource_files += ["libSDL3.so", "libSDL3.so.0", "OpenPlay Modules/libOpenPlay.so",
                                   "OpenPlay Modules/libtcpip.so", "OberinAppIcon.png",
                                   "OberinAssetFile.png", f"launch-oberin-{role.lower()}.sh",
                                   "linux_desktop_launcher.py", f"Launch Oberin {role}.desktop", ".directory"]
                header = b"\x7fELF"
        for name in resource_dirs:
            (resources / name).mkdir(parents=True, exist_ok=True)
        for name in resource_files:
            path = resources / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"fixture")
        executable.parent.mkdir(parents=True, exist_ok=True)
        executable.write_bytes(header + b"\x00\xff" * 4096 + b"OBERIN_TEST_OTHER\x00")
        return executable

    def check(self, output, platform, role=None):
        command = ["cmake", f"-DOUT_ROOT={output}", f"-DPLATFORM={platform}", "-DARCH=x86_64"]
        if role:
            command.append("-DCOMPONENT=" + role.lower())
        return subprocess.run([*command, "-P", str(self.script)], capture_output=True, text=True)

    def test_split_archive_checks_inspect_each_platform_and_role(self):
        for platform in ("linux", "windows", "macos"):
            for role in ("Client", "Server"):
                with self.subTest(platform=platform, role=role):
                    output = self.root / platform / role
                    executable = self.stage(output, platform, role)
                    result = self.check(output, platform, role)
                    self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                    with executable.open("ab") as binary:
                        binary.write(b"\x00OBERIN_TEST_COMMAND\x00")
                    expected = executable.read_bytes()
                    result = self.check(output, platform, role)
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn("multiplayer test driver", result.stderr)
                    self.assertEqual(executable.read_bytes(), expected)

    def test_combined_staging_catches_test_server_with_disabled_cache(self):
        for platform in ("linux", "windows", "macos"):
            with self.subTest(platform=platform):
                output = self.root / platform
                runtime = output / (platform + "-x86_64")
                self.stage(runtime, platform, "Client")
                server = self.stage(runtime, platform, "Server")
                (output / "MANIFEST.txt").write_text("fixture")
                (output / "CMakeCache.txt").write_text("OBERIN_MULTIPLAYER_TEST:BOOL=OFF\n")
                result = self.check(output, platform)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                with server.open("ab") as binary:
                    binary.write(b"\x00OBERIN_TEST_COMMAND\x00")
                result = self.check(output, platform)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("multiplayer test driver", result.stderr)


if __name__ == "__main__":
    unittest.main()
