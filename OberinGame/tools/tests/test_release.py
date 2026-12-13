import importlib.util
import io
from pathlib import Path
import tarfile
import tempfile
import unittest
from unittest.mock import patch
import zipfile

SPEC = importlib.util.spec_from_file_location("oberin_release", Path(__file__).parents[1] / "ci/release.py")
release = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(release)

CI_SPEC = importlib.util.spec_from_file_location("oberin_native_ci", Path(__file__).parents[1] / "ci/native_ci.py")
native_ci = importlib.util.module_from_spec(CI_SPEC)
CI_SPEC.loader.exec_module(native_ci)


class ReleaseValidationTests(unittest.TestCase):
    def write_archive(self, path, payload=b"synthetic executable", *, duplicate=False,
                      missing=False, symlink=False, prefix=""):
        role = path.name.split("-")[1]
        component = "Oberin " + role
        if "-macos-" in path.name:
            executable = f"{component}/{component}.app/Contents/MacOS/{component}"
        else:
            executable = f"{component}/{component}" + (".exe" if path.suffix == ".zip" else "")
        executable = prefix + executable
        contents = [(prefix + component + "/README.txt", b"Do not ship OBERIN_TEST_COMMAND builds.")]
        if not missing:
            contents.append((executable, payload))
        if duplicate:
            contents.append(("./" + executable, payload))
        if path.suffix == ".zip":
            with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_DEFLATED) as archive:
                for name, data in contents:
                    member = zipfile.ZipInfo(name)
                    if symlink and name == executable:
                        member.create_system = 3
                        member.external_attr = (0o120777 << 16)
                    archive.writestr(member, data)
        else:
            with tarfile.open(path, "w:gz") as archive:
                for name, data in contents:
                    member = tarfile.TarInfo(name)
                    if symlink and name == executable:
                        member.type = tarfile.SYMTYPE
                        member.linkname = "elsewhere"
                        archive.addfile(member)
                    else:
                        member.size = len(data)
                        archive.addfile(member, io.BytesIO(data))

    def write_archives(self, directory, names, platform="linux-x86_64"):
        lines = []
        for name in names:
            self.write_archive(directory / name)
            lines.append(f"{release.digest(directory / name)}  {name}\n")
        (directory / f"SHA256SUMS-{platform}.txt").write_text("".join(lines))

    def test_local_verification_accepts_complete_debug_and_release_pairs(self):
        for platform in release.PLATFORMS:
            for variant in ("debug", "release"):
                with self.subTest(platform=platform, variant=variant), tempfile.TemporaryDirectory() as temporary:
                    directory = Path(temporary)
                    extension = "zip" if platform.startswith("windows") else "tar.gz"
                    names = [f"Oberin-{role}-{release.version()}-{platform}-{variant}.{extension}"
                             for role in ("Client", "Server")]
                    self.write_archives(directory, names, platform)
                    with patch.object(release.sys, "platform", "linux"):
                        self.assertEqual(set(names), set(release.verify(directory)))

    def test_archive_scan_rejects_test_marker_in_each_executable_format(self):
        # Split the marker over two reads to verify scanning the entire binary.
        payload = b"x" * (release.ARCHIVE_READ_CHUNK - 5) + release.TEST_DRIVER_MARKER + b"\0"
        for platform in release.PLATFORMS:
            for role in ("Client", "Server"):
                with self.subTest(platform=platform, role=role), tempfile.TemporaryDirectory() as temporary:
                    extension = "zip" if platform.startswith("windows") else "tar.gz"
                    archive = Path(temporary) / f"Oberin-{role}-{release.version()}-{platform}-release.{extension}"
                    self.write_archive(archive, payload)
                    with self.assertRaisesRegex(ValueError, "Multiplayer test driver"):
                        release.check_shipping_archive(archive, role, platform)
                    self.write_archive(archive, b"ordinary executable", prefix="./")
                    release.check_shipping_archive(archive, role, platform)

    def test_archive_scan_requires_one_regular_executable_without_extracting(self):
        for platform in ("linux-x86_64", "macos-arm64", "windows-x86_64"):
            for options in ({"missing": True}, {"duplicate": True}, {"symlink": True}):
                with self.subTest(platform=platform, options=options), tempfile.TemporaryDirectory() as temporary:
                    extension = "zip" if platform.startswith("windows") else "tar.gz"
                    archive = Path(temporary) / f"Oberin-Client-{release.version()}-{platform}-release.{extension}"
                    self.write_archive(archive, **options)
                    with self.assertRaises(ValueError):
                        release.check_shipping_archive(archive, "Client", platform)
                    self.assertEqual(list(Path(temporary).iterdir()), [archive])

    def test_archive_scan_rejects_invalid_formats(self):
        for platform, extension in (("linux-x86_64", "tar.gz"), ("windows-x86_64", "zip")):
            with self.subTest(platform=platform), tempfile.TemporaryDirectory() as temporary:
                archive = Path(temporary) / f"Oberin-Client-{release.version()}-{platform}-release.{extension}"
                archive.write_bytes(b"not an archive")
                with self.assertRaisesRegex(ValueError, "Cannot inspect archive"):
                    release.check_shipping_archive(archive, "Client", platform)

    def test_local_verification_rejects_incomplete_and_mismatched_pairs(self):
        for variant in ("debug", "release"):
            client = f"Oberin-Client-{release.version()}-linux-x86_64-{variant}.tar.gz"
            server = f"Oberin-Server-{release.version()}-linux-x86_64-{variant}.tar.gz"
            cases = (
                [],
                [client],
                [server],
                [client, server.replace("linux-x86_64", "macos-arm64")],
                [client, server.replace(release.version(), "999.999.999")],
                [client, server.replace(f"-{variant}.", "-release." if variant == "debug" else "-debug.")],
                [client, server.replace(".tar.gz", ".zip")],
            )
            for names in cases:
                with self.subTest(variant=variant, names=names), tempfile.TemporaryDirectory() as temporary:
                    directory = Path(temporary)
                    self.write_archives(directory, names)
                    with self.assertRaises(ValueError):
                        release.verify(directory)

    def test_ci_packages_the_build_tree_that_was_tested(self):
        with patch.object(native_ci.sys, "argv", ["native_ci.py", "--release"]), \
                patch.object(native_ci.sys, "platform", "darwin"), \
                patch.object(native_ci.subprocess, "check_output", return_value="/sdk\n"), \
                patch.object(native_ci, "run") as run, \
                patch.dict(native_ci.os.environ):
            native_ci.main()
        package_calls = [call.args for call in run.call_args_list
                         if "tools/ci/package_native_host.cmake" in call.args]
        self.assertEqual(2, len(package_calls))
        for call, variant, suffix in zip(package_calls, ("debug", "release"), ("", "_release")):
            self.assertIn("-DVARIANT=" + variant, call)
            self.assertIn("-DRUN_WORKFLOW_BUILDS=OFF", call)
            self.assertIn("-DBUILD_DIR=" + str(native_ci.GAME / "build" / ("build_all_ninja" + suffix)), call)

    def test_community_ci_checks_inputs_and_sets_the_mac_baseline(self):
        with patch.object(native_ci.sys, "argv", ["native_ci.py", "--community"]), \
                patch.object(native_ci.sys, "platform", "darwin"), \
                patch.object(native_ci.subprocess, "check_output", return_value="/sdk\n"), \
                patch.object(native_ci, "run") as run, \
                patch.dict(native_ci.os.environ, {}, clear=True):
            native_ci.main()
        self.assertIn("check-source", run.call_args_list[0].args)
        configure = next(call.args for call in run.call_args_list if "--preset" in call.args)
        self.assertIn("-DCMAKE_OSX_SYSROOT=/sdk", configure)
        self.assertIn("-DCMAKE_OSX_DEPLOYMENT_TARGET=26.0", configure)
        self.assertIn("-DOBERIN_REQUIRE_CURL=ON", configure)

    def test_mislabeled_runner_cannot_supply_another_platform(self):
        with patch.object(native_ci.sys, "argv", ["native_ci.py", "--community"]), \
                patch.object(native_ci, "run"), \
                patch.dict(native_ci.os.environ, {"OBERIN_EXPECTED_PLATFORM": "nonexistent"}), \
                self.assertRaisesRegex(ValueError, "expected platform"):
            native_ci.main()

    def test_only_matching_stable_tags_are_accepted(self):
        release.validate_tag("v1.2.3", "1.2.3")
        for tag in ("1.2.3", "v1.2.4", "v1.2.3-rc.1", "v01.2.3", "v1.2.3\n", "v1.2.3;echo bad"):
            with self.subTest(tag=tag), self.assertRaises(ValueError):
                release.validate_tag(tag, "1.2.3")

    def test_community_source_check_requires_pinned_fonts_and_no_archive_payloads(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            fonts = root / "OberinGame/assets/fonts"
            fonts.mkdir(parents=True)
            bundled = fonts / "FiraMono-Regular.ttf"
            bundled.write_bytes(b"approved")
            with patch.object(release.shipping, "FONT_HASHES", {bundled.name: release.digest(bundled)}), \
                    patch.object(release.shipping, "FONT_NOTICE_HASHES", {}):
                release.check_source(root)
                for extra in (fonts / "Geneva.ttf", root / "legacy/macos9/openplay/old.zip"):
                    extra.parent.mkdir(parents=True, exist_ok=True)
                    extra.touch()
                    with self.assertRaisesRegex(ValueError, "community export"):
                        release.check_source(root)
                    extra.unlink()
                bundled.write_bytes(b"modified")
                with self.assertRaisesRegex(ValueError, "community font"):
                    release.check_source(root)

    def test_manual_release_assembles_eight_verified_links_without_github_writes(self):
        with tempfile.TemporaryDirectory() as temp, patch.object(release.sys, "platform", "linux"):
            folder = Path(temp)
            for platform in release.PLATFORMS:
                ext = "zip" if platform.startswith("windows") else "tar.gz"
                names = [f"Oberin-{role}-{release.version()}-{platform}-release.{ext}"
                         for role in ("Client", "Server")]
                self.write_archives(folder, names, platform)
            with patch.object(release.sys, "argv", ["release.py", "assemble", "--directory", temp]), \
                    patch.dict(release.os.environ, {"GITHUB_REPOSITORY": "example/fork",
                                                    "GITHUB_REF_NAME": "main"}), \
                    patch.object(release.shipping, "check_bundle") as check, \
                    patch.object(release.github_release, "sync_draft") as sync:
                release.main()
                sync.assert_not_called()
                self.assertEqual(check.call_count, 8)
            notes = (folder / "RELEASE_NOTES.md").read_text(encoding="utf-8")
            sums = (folder / "SHA256SUMS.txt").read_text().splitlines()
            self.assertEqual(len(sums), 8)
            for line in sums:
                digest, name = line.split("  ")
                self.assertEqual(digest, release.digest(folder / name))
                self.assertIn("example/fork/releases/download/v" + release.version() + "/" + name, notes)
            self.assertIn("not notarized", notes)

    def test_public_source_rejects_missing_changed_or_unlisted_font_inputs(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            fonts = root / "OberinGame/assets/fonts"
            font = fonts / "NotoSansJP-Regular.otf"
            notice = fonts / "licenses/NotoSansJP/COPYRIGHT.txt"
            notice.parent.mkdir(parents=True)
            font.write_bytes(b"pinned proportional fallback")
            notice.write_bytes(b"pinned attribution")
            with patch.object(release.shipping, "FONT_HASHES", {font.name: release.digest(font)}), \
                    patch.object(release.shipping, "FONT_NOTICE_HASHES", {"NotoSansJP/COPYRIGHT.txt": release.digest(notice)}):
                release.check_source(root)
                original = notice.read_bytes()
                for content in (None, b"different notice"):
                    if content is None:
                        notice.unlink()
                    else:
                        notice.write_bytes(content)
                    with self.assertRaisesRegex(ValueError, "font or notice"):
                        release.check_source(root)
                notice.write_bytes(original)
                (fonts / "Extra.ttf").write_bytes(b"unreviewed")
                with self.assertRaisesRegex(ValueError, "font files"):
                    release.check_source(root)

    def test_a_local_draft_never_publishes_or_creates_a_tag(self):
        sha = "1" * 40
        responses = [sha, "", '{"sha":"' + sha + '"}', '[]']
        with patch.object(release.sys, "argv", ["release.py", "draft"]), \
                patch.dict(release.os.environ, {}, clear=True), \
                patch.object(release, "assemble", return_value=(Path("notes"), [Path("file")])), \
                patch.object(release, "command", side_effect=responses) as run, \
                patch.object(release.github_release, "sync_draft", return_value="draft URL") as sync:
            release.main()
            self.assertFalse(sync.call_args.kwargs["publish"])
            self.assertEqual(sync.call_args.kwargs["target"], sha)
            self.assertFalse(any("tag" in call.args or "push" in call.args for call in run.call_args_list))

    def test_manual_run_and_foreign_tags_cannot_publish(self):
        tag = "v" + release.version()
        for repo, event in ((release.REPOSITORY, "workflow_dispatch"), ("example/fork", "push")):
            with self.subTest(repo=repo, event=event), patch.dict(release.os.environ, {
                    "GITHUB_REPOSITORY": repo, "GITHUB_EVENT_NAME": event,
                    "GITHUB_REF": "refs/tags/" + tag}), self.assertRaisesRegex(ValueError, "restricted"):
                release.publish_gate(tag)

    def test_publication_requires_all_platforms_and_matching_bytes(self):
        with tempfile.TemporaryDirectory() as temporary, patch.object(release.sys, "platform", "linux"):
            directory = Path(temporary)
            for platform in release.PLATFORMS:
                lines = []
                for role in ("Client", "Server"):
                    extension = "zip" if platform.startswith("windows") else "tar.gz"
                    name = f"Oberin-{role}-{release.version()}-{platform}-release.{extension}"
                    self.write_archive(directory / name)
                    lines.append(f"{release.digest(directory / name)}  {name}\n")
                (directory / f"SHA256SUMS-{platform}.txt").write_text("".join(lines))
            self.assertEqual(8, len(release.verify(directory, require_all=True)))
            manifest = directory / "SHA256SUMS-linux-x86_64.txt"
            original = manifest.read_text()
            manifest.unlink()
            with self.assertRaises(ValueError):
                release.verify(directory, require_all=True)
            manifest.write_text(original)
            name = original.splitlines()[0].split("  ")[1]
            (directory / name).write_bytes(b"changed after hashing")
            with self.assertRaises(ValueError):
                release.verify(directory, require_all=True)

    def test_publication_rejects_test_driver_even_with_matching_checksums(self):
        with tempfile.TemporaryDirectory() as temporary, patch.object(release.sys, "platform", "linux"):
            directory = Path(temporary)
            for platform in release.PLATFORMS:
                extension = "zip" if platform.startswith("windows") else "tar.gz"
                names = [f"Oberin-{role}-{release.version()}-{platform}-release.{extension}"
                         for role in ("Client", "Server")]
                self.write_archives(directory, names, platform)
            for platform in ("linux-x86_64", "macos-arm64", "windows-x86_64"):
                with self.subTest(platform=platform):
                    extension = "zip" if platform.startswith("windows") else "tar.gz"
                    name = f"Oberin-Server-{release.version()}-{platform}-release.{extension}"
                    executable = directory / name
                    original_digest = release.digest(executable)
                    self.write_archive(executable, b"binary\0" + release.TEST_DRIVER_MARKER + b"\0")
                    manifest = directory / f"SHA256SUMS-{platform}.txt"
                    original_manifest = manifest.read_text()
                    manifest.write_text(original_manifest.replace(original_digest, release.digest(executable)))
                    with self.assertRaisesRegex(ValueError, "Multiplayer test driver"):
                        release.verify(directory, require_all=True)
                    self.write_archive(executable)
                    manifest.write_text(original_manifest.replace(original_digest, release.digest(executable)))
    def test_paths_and_unlisted_archives_are_rejected(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            manifest = directory / "SHA256SUMS-linux-x86_64.txt"
            manifest.write_text("0" * 64 + "  ../outside.tar.gz\n")
            with self.assertRaises(ValueError):
                release.verify(directory)
            manifest.write_text("")
            (directory / "unlisted.zip").write_bytes(b"fixture")
            with self.assertRaises(ValueError):
                release.verify(directory)

    def test_private_repository_and_disabled_actions_block_tagging(self):
        for private, enabled in ((True, False), (True, True), (False, False)):
            with patch.object(release, "command", side_effect=[
                    '{"private":' + str(private).lower() + '}',
                    '{"enabled":' + str(enabled).lower() + '}']), self.assertRaises(ValueError):
                release.require_public_actions()

    def test_macos_dependency_scan_handles_fat_headers_and_rejects_homebrew(self):
        with tempfile.TemporaryDirectory() as temporary:
            app = Path(temporary)
            (app / "binary").write_bytes(b"\xca\xfe\xba\xbe")
            output = ("/temporary/binary (architecture x86_64):\n"
                      "\t/usr/lib/libSystem.B.dylib (compatibility version 1)\n"
                      "/temporary/binary (architecture arm64):\n"
                      "\t@rpath/libSDL3.dylib (compatibility version 1)\n")
            with patch.object(release, "command", return_value=output):
                release.check_macos_dependencies(app)
            with patch.object(release, "command", return_value=output + "\t/opt/homebrew/lib/undeclared.dylib (compatibility version 1)\n"), self.assertRaises(ValueError):
                release.check_macos_dependencies(app)

    def test_moved_remote_tag_is_rejected_and_annotated_tags_are_resolved(self):
        with patch.object(release, "command", side_effect=[
                '{"object":{"type":"commit","sha":"old"}}', "new"]), self.assertRaises(ValueError):
            release.verify_remote_tag("v1.2.3")
        with patch.object(release, "command", side_effect=[
                '{"object":{"type":"tag","sha":"annotation"}}',
                '{"object":{"type":"commit","sha":"same"}}', "same"]):
            release.verify_remote_tag("v1.2.3")


if __name__ == "__main__":
    unittest.main()
