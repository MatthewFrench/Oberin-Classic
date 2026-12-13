"""Exercise incomplete and mislabelled public player bundles without running apps."""
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import struct
import tarfile
import tempfile
import unittest
from unittest.mock import patch
import zipfile

SPEC = importlib.util.spec_from_file_location("shipping", Path(__file__).parents[1] / "ci/shipping.py")
shipping = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(shipping)
FAKE_FONTS = {name: ("test " + name).encode() for name in shipping.FONT_HASHES}
FAKE_FONT_NOTICES = {name: ("test notice " + name).encode() for name in shipping.FONT_NOTICE_HASHES}


def resource_prefix(role, platform):
    component = "Oberin " + role
    return component + "/" + component + ".app/Contents/Resources" if platform.startswith("macos-") else component


def extra_content(role):
    common = {"Healthbar Settings.txt": b"health bars", "Oberin" + role + ".rsrc": b"",
              "Oberin Graphics/8101.pxt": b"later artwork", "Oberin Graphics/General.pxt": b"",
              "Oberin Graphics/Emblems.pxt": b""}
    if role == "Client":
        common.update({"Oberin Sounds/Sounds.sds": b"", "Oberin Sounds/music 6": b"last track"})
    else:
        common.update({"Oberin Containers/Chest 2222-3333": b"stored inventory",
                       "Oberin Halls/Hall 1000-2000": b"guild ownership",
                       "Oberin Signs/Sign 1111-2222": b"a sign", "Creature Settings/Dragon": b"creature",
                       "Oberin Config/Server Runtime Config.json": b'{"schemaVersion":1}'})
    return common


def fixture_hashes(role):
    resources = resource_prefix(role, "macos-arm64") + "/"
    files = fixture(role, "macos-arm64")
    return {name[len(resources):]: hashlib.sha256(data).hexdigest() for name, data in files.items()
            if name.startswith(resources)}


def header(platform):
    if platform.startswith("macos-"):
        cpu = 0x0100000C if platform == "macos-arm64" else 0x01000007
        return b"\xcf\xfa\xed\xfe" + struct.pack("<I", cpu) + bytes(40)
    if platform.startswith("linux-"):
        return b"\x7fELF\x02\x01" + bytes(12) + struct.pack("<H", 62) + bytes(40)
    data = bytearray(128)
    data[:2] = b"MZ"
    struct.pack_into("<I", data, 60, 64)
    data[64:68] = b"PE\x00\x00"
    struct.pack_into("<H", data, 68, 0x8664)
    struct.pack_into("<H", data, 88, 0x20B)
    return bytes(data)


def fixture(role, platform):
    component = "Oberin " + role
    mac = platform.startswith("macos-")
    root = component + "/" + component + ".app/Contents"
    resources = root + "/Resources" if mac else component
    files = {component + "/README.txt": b"Start here"}
    for notice in shipping.NOTICES:
        files[component + "/Legal/" + notice] = b"License notice"
    for name, data in FAKE_FONTS.items():
        files[resources + "/fonts/" + name] = data
    for name, data in FAKE_FONT_NOTICES.items():
        for location in (resources + "/fonts/licenses/", component + "/Legal/ThirdParty/Fonts/licenses/"):
            files[location + name] = data
    for name in ("Oberin World", "Oberin" + role + ".rsrc.rsrc", "Oberin Graphics/5128.pxt",
                 "Oberin Graphics/General.pxt.rsrc", "Oberin Graphics/Emblems.pxt.rsrc"):
        files[resources + "/" + name] = b"Game resource"
    if role == "Client":
        for name in ("Oberin Sounds/Sounds.sds.rsrc", "Oberin Sounds/music 1"):
            files[resources + "/" + name] = b"Game sound"
    else:
        for name in ("Server Settings", "Item Settings", "NPC Settings", "Weapon Settings", "Chests Settings",
                     "Creature Settings/Grey Wolf", "Oberin Halls/Halls Locations"):
            files[resources + "/" + name] = b"World settings"
        for name in ("create_account.py", "bootstrap_admin.py"):
            files[component + "/tools/" + name] = b"Helper script"
        launcher = "Start Local World.command" if mac else "Start Local World.cmd" if platform.startswith("windows-") else "start-local-world.sh"
        files[component + "/" + launcher] = b"Local world launcher"
    if mac:
        files[root + "/Info.plist"] = b"Application manifest"
        native = [root + "/MacOS/" + component, root + "/Frameworks/libSDL3.0.dylib",
                  root + "/Frameworks/OpenPlay.framework/Versions/A/OpenPlay",
                  root + "/PlugIns/tcpip.so.bundle/Contents/MacOS/tcpip.so"]
    elif platform.startswith("windows-"):
        native = [component + "/" + name for name in (component + ".exe", "SDL3.dll", "OpenPlay.dll",
                  "OpenPlay Modules/TCPIP.dll", "msvcp140.dll", "vcruntime140.dll", "vcruntime140_1.dll")]
        files[component + "/Windows Runtime.txt"] = b"Runtime notice"
    else:
        native = [component + "/" + name for name in (component, "libSDL3.so",
                  "OpenPlay Modules/libOpenPlay.so", "OpenPlay Modules/libtcpip.so")]
        files[component + "/launch-oberin-" + role.lower() + ".sh"] = b"#!/bin/sh\nexec ./app\n"
        files[component + "/Launch Oberin " + role + ".desktop"] = b"[Desktop Entry]\nType=Application\n"
    files.update((name, header(platform)) for name in native)
    files.update((resources + "/" + name, data) for name, data in extra_content(role).items())
    return files


class ShippingTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        patcher = patch.dict(shipping.FONT_HASHES, {name: hashlib.sha256(value).hexdigest()
                                                  for name, value in FAKE_FONTS.items()})
        patcher.start()
        self.addCleanup(patcher.stop)
        notices = patch.dict(shipping.FONT_NOTICE_HASHES, {name: hashlib.sha256(value).hexdigest()
                                                         for name, value in FAKE_FONT_NOTICES.items()})
        notices.start()
        self.addCleanup(notices.stop)
        canonical = patch.object(shipping, "expected_resources", side_effect=fixture_hashes)
        canonical.start()
        self.addCleanup(canonical.stop)

    def archive(self, files, platform, *, symlinks=None, nonexecutable=(), duplicate=None):
        path = Path(self.temp.name) / ("bundle.zip" if platform.startswith("windows-") else "bundle.tar.gz")
        if platform.startswith("windows-"):
            with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_DEFLATED) as archive:
                for name, body in files.items():
                    archive.writestr(name, body)
                if duplicate:
                    archive.writestr("./" + duplicate, files[duplicate])
        else:
            with tarfile.open(path, "w:gz") as archive:
                for name, body in list(files.items()) + ([("./" + duplicate, files[duplicate])] if duplicate else []):
                    info = tarfile.TarInfo(name)
                    info.mode = 0o644 if name in nonexecutable else 0o755
                    info.size = len(body)
                    archive.addfile(info, io.BytesIO(body))
                for name, target in (symlinks or {}).items():
                    info = tarfile.TarInfo(name)
                    info.type = tarfile.SYMTYPE
                    info.linkname = target
                    archive.addfile(info)
        return path

    def check(self, files, platform="linux-x86_64", role="Client", **kwargs):
        shipping.check_bundle(self.archive(files, platform, **kwargs), role, platform)

    def test_complete_native_layouts_for_all_roles(self):
        for platform in shipping.PLATFORMS:
            for role in ("Client", "Server"):
                with self.subTest(platform=platform, role=role):
                    self.check(fixture(role, platform), platform, role)

    def test_later_assets_and_saved_world_content_must_be_present_and_unchanged(self):
        for platform in shipping.PLATFORMS:
            for role in ("Client", "Server"):
                for resource, body in extra_content(role).items():
                    path = resource_prefix(role, platform) + "/" + resource
                    files = fixture(role, platform)
                    del files[path]
                    with self.subTest(platform=platform, resource=resource), self.assertRaisesRegex(ValueError, "Missing or broken"):
                        self.check(files, platform, role)
                    files[path] = body + b" changed"
                    with self.subTest(platform=platform, resource=resource), self.assertRaisesRegex(ValueError, "Canonical game content"):
                        self.check(files, platform, role)

    def test_hashing_reads_the_entire_world_file(self):
        files = fixture("Client", "linux-x86_64")
        name = "Oberin Client/Oberin World"
        body = b"map" * (1024 * 1024)
        expected = fixture_hashes("Client")
        expected["Oberin World"] = hashlib.sha256(body).hexdigest()
        with patch.object(shipping, "expected_resources", return_value=expected):
            files[name] = body
            self.check(files)
            files[name] = body[:-1] + b"x"
            with self.assertRaisesRegex(ValueError, "Canonical game content"):
                self.check(files)

    def test_missing_game_resources_and_notices(self):
        original = fixture("Client", "linux-x86_64")
        for name in ("Oberin Client/Oberin World", "Oberin Client/OberinClient.rsrc.rsrc",
                     "Oberin Client/Legal/ThirdParty/Fonts/licenses/Tangerine/OFL.txt",
                     "Oberin Client/Oberin Sounds/Sounds.sds.rsrc"):
            with self.subTest(name=name):
                files = dict(original)
                del files[name]
                with self.assertRaisesRegex(ValueError, "Missing or broken"):
                    self.check(files)

    def test_server_requires_world_settings_and_account_tools(self):
        for name in ("Oberin Server/Server Settings", "Oberin Server/tools/create_account.py"):
            files = fixture("Server", "windows-x86_64")
            del files[name]
            with self.assertRaisesRegex(ValueError, "Missing or broken"):
                self.check(files, "windows-x86_64", "Server")

    def test_server_local_launcher_exists_and_has_execute_permission(self):
        for platform, launcher in (("macos-arm64", "Start Local World.command"),
                                   ("linux-x86_64", "start-local-world.sh"),
                                   ("windows-x86_64", "Start Local World.cmd")):
            name = "Oberin Server/" + launcher
            files = fixture("Server", platform)
            if not platform.startswith("windows-"):
                with self.subTest(platform=platform), self.assertRaisesRegex(ValueError, "not executable"):
                    self.check(files, platform, "Server", nonexecutable=(name,))
            del files[name]
            with self.subTest(platform=platform), self.assertRaisesRegex(ValueError, "Missing or broken"):
                self.check(files, platform, "Server")

    def test_fonts_must_match_the_public_profile(self):
        files = fixture("Client", "linux-x86_64")
        files["Oberin Client/fonts/Tangerine-Regular.ttf"] = b"private version"
        with self.assertRaisesRegex(ValueError, "Unexpected community font"):
            self.check(files)
        files = fixture("Client", "linux-x86_64")
        files["Oberin Client/hidden/gEnEvA.TTF"] = b"font"
        with self.assertRaisesRegex(ValueError, "contains Geneva"):
            self.check(files)

    def test_every_bundled_font_has_an_independent_hash_and_is_required(self):
        for font in FAKE_FONTS:
            name = "Oberin Client/fonts/" + font
            for mutation in ("missing", "changed"):
                files = fixture("Client", "linux-x86_64")
                if mutation == "missing":
                    del files[name]
                else:
                    files[name] = b"unreviewed replacement"
                with self.subTest(font=font, mutation=mutation), self.assertRaises(ValueError):
                    self.check(files)
        files = fixture("Client", "linux-x86_64")
        files["Oberin Client/fonts/Unreviewed.ttf"] = b"another font"
        with self.assertRaisesRegex(ValueError, "Unlisted or misplaced"):
            self.check(files)

    def test_every_font_notice_is_required_and_verified_in_both_locations(self):
        for notice in FAKE_FONT_NOTICES:
            for prefix in ("Oberin Client/fonts/licenses/", "Oberin Client/Legal/ThirdParty/Fonts/licenses/"):
                for mutation in ("missing", "changed"):
                    files = fixture("Client", "linux-x86_64")
                    if mutation == "missing":
                        del files[prefix + notice]
                    else:
                        files[prefix + notice] = b"removed attribution"
                    with self.subTest(notice=notice, prefix=prefix, mutation=mutation), self.assertRaises(ValueError):
                        self.check(files)

    def test_windows_crt_required_unless_explicitly_disabled(self):
        files = fixture("Client", "windows-x86_64")
        del files["Oberin Client/msvcp140.dll"]
        path = self.archive(files, "windows-x86_64")
        with self.assertRaisesRegex(ValueError, "msvcp140"):
            shipping.check_bundle(path, "Client", "windows-x86_64")
        shipping.check_bundle(path, "Client", "windows-x86_64", require_windows_crt=False)

    def test_windows_crt_filenames_are_case_insensitive(self):
        files = fixture("Client", "windows-x86_64")
        files["Oberin Client/MSVCP140.DLL"] = files.pop("Oberin Client/msvcp140.dll")
        self.check(files, "windows-x86_64")

    def test_windows_additional_runtime_and_notice_are_required(self):
        for name in ("vcruntime140_1.dll", "Windows Runtime.txt"):
            files = fixture("Client", "windows-x86_64")
            del files["Oberin Client/" + name]
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, "Missing or broken"):
                self.check(files, "windows-x86_64")

    def test_native_architecture_mismatch(self):
        for platform in shipping.PLATFORMS:
            files = fixture("Client", platform)
            name = next(n for n in files if n.endswith(("/Oberin Client", "/Oberin Client.exe")))
            files[name] = header("windows-x86_64" if platform != "windows-x86_64" else "linux-x86_64")
            with self.subTest(platform=platform), self.assertRaisesRegex(ValueError, "architecture"):
                self.check(files, platform)

    def test_universal_mac_library_includes_required_architecture(self):
        files = fixture("Client", "macos-arm64")
        name = "Oberin Client/Oberin Client.app/Contents/Frameworks/OpenPlay.framework/Versions/A/OpenPlay"
        files[name] = struct.pack(">II", 0xCAFEBABE, 2) + struct.pack(">5I", 0x01000007, 0, 48, 0, 0) + struct.pack(">5I", 0x0100000C, 0, 48, 0, 0)
        self.check(files, "macos-arm64")
        files[name] = struct.pack(">II", 0xCAFEBABE, 1) + struct.pack(">5I", 0x01000007, 0, 28, 0, 0)
        with self.assertRaisesRegex(ValueError, "architecture"):
            self.check(files, "macos-arm64")

    def test_linux_soname_links_must_resolve_inside_the_bundle(self):
        files = fixture("Client", "linux-x86_64")
        files["Oberin Client/libSDL3.so.0.2.10"] = files.pop("Oberin Client/libSDL3.so")
        links = {"Oberin Client/libSDL3.so": "libSDL3.so.0", "Oberin Client/libSDL3.so.0": "libSDL3.so.0.2.10"}
        self.check(files, symlinks=links)
        for target in ("/usr/lib/libSDL3.so", "../../libSDL3.so", "absent.so", "libSDL3.so"):
            with self.subTest(target=target), self.assertRaises(ValueError):
                self.check(files, symlinks={"Oberin Client/libSDL3.so": target})

    def test_launcher_must_be_present_and_executable(self):
        files = fixture("Client", "linux-x86_64")
        name = "Oberin Client/launch-oberin-client.sh"
        with self.assertRaisesRegex(ValueError, "not executable"):
            self.check(files, nonexecutable=(name,))
        del files[name]
        with self.assertRaisesRegex(ValueError, "Missing or broken"):
            self.check(files)

    def test_duplicate_and_unsafe_entries(self):
        files = fixture("Client", "linux-x86_64")
        with self.assertRaisesRegex(ValueError, "Duplicate"):
            self.check(files, duplicate="Oberin Client/README.txt")
        files["Oberin Client/../outside"] = b"data"
        with self.assertRaisesRegex(ValueError, "Unsafe"):
            self.check(files)

    def test_empty_dependency_is_rejected(self):
        files = fixture("Client", "windows-x86_64")
        files["Oberin Client/SDL3.dll"] = b""
        with self.assertRaisesRegex(ValueError, "Empty bundle"):
            self.check(files, "windows-x86_64")


class SourceInventoryTests(unittest.TestCase):
    """Build a tiny canonical source tree with the full historical path inventory."""
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.root = Path(cls.temp.name)
        cls.game = cls.root / "OberinGame"

        def write(relative, data=b"canonical fixture"):
            path = cls.game / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
            return path

        cls.write = staticmethod(write)
        for relative in ("assets/Oberin World", "assets/Healthbar Settings.txt",
                         "assets/Oberin Graphics/5128.pxt", "assets/Oberin Graphics/Emblems.pxt.rsrc",
                         "assets/Oberin Graphics/General.pxt.rsrc", "assets/Oberin Sounds/music 1",
                         "assets/Oberin Sounds/music 6", "assets/Oberin Sounds/Sounds.sds.rsrc",
                         "assets/fonts/FiraMono-Regular.ttf", "assets/fonts/Tangerine-Regular.ttf",
                         "assets/fonts/BlackChancery-Regular.ttf"):
            write(relative)
        for name in ("Client", "Server"):
            write("rsrc/Oberin" + name + ".rsrc", b"")
            write("rsrc/Oberin" + name + ".rsrc.rsrc")
        write("assets/Oberin Graphics/General.pxt", b"")
        write("assets/Oberin Sounds/Sounds.sds", b"")
        write("assets/Oberin Sounds/Sounds.sds.json", b"inspection")
        write("assets/Oberin Graphics/General.pxt.json_resources/PICT/123.png", b"inspection")
        for name in shipping.FONT_HASHES:
            write("assets/fonts/" + name)
        for name in shipping.FONT_NOTICE_HASHES:
            write("assets/fonts/licenses/" + name)
        write("assets/fonts/Geneva.ttf", b"private preservation copy")
        write("assets/Oberin Graphics/.DS_Store", b"Finder metadata")
        for entry in shipping.SERVER_SEED_ENTRIES:
            if entry in ("Oberin Halls", "Oberin Containers"):
                continue
            tail = {"Creature Settings": "/Grey Wolf", "Oberin Signs": "/Sign 100-200",
                    "Oberin Config": "/Server Runtime Config.json"}.get(entry, "")
            write("serversettings/" + entry + tail)
        write("serversettings/Oberin Config/Server Runtime Config.example.json", b"optional example")
        original = json.loads((shipping.GAME.parent / "data/historical-world/manifest.json").read_text())
        records = []
        for record in original["included"]:
            path = record["path"]
            data = ("historical fixture " + path).encode()
            write("serversettings/" + path, data)
            records.append(dict(path=path, output_sha256=hashlib.sha256(data).hexdigest()))
        cls.historical = records
        cls.manifest = cls.root / "data/historical-world/manifest.json"
        cls.manifest.parent.mkdir(parents=True)
        cls.manifest.write_text(json.dumps(dict(member_count=1147, included=records)))

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def setUp(self):
        patcher = patch.object(shipping, "GAME", self.game)
        patcher.start()
        self.addCleanup(patcher.stop)

    def test_community_and_preservation_source_need_no_git_or_archive_extraction(self):
        self.assertFalse((self.root / ".git").exists())
        client = shipping.expected_resources("Client")
        self.assertEqual(client["OberinClient.rsrc"], hashlib.sha256(b"").hexdigest())
        self.assertIn("Oberin Sounds/music 6", client)
        self.assertEqual(client["fonts/Tangerine-Regular.ttf"], shipping.FONT_HASHES["Tangerine-Regular.ttf"])
        for unexpected in ("fonts/Geneva.ttf", "Oberin Graphics/.DS_Store", "Oberin Sounds/Sounds.sds.json",
                           "Oberin Graphics/General.pxt.json_resources/PICT/123.png"):
            self.assertNotIn(unexpected, client)
        private = self.game / "assets/fonts/Geneva.ttf"
        saved = private.read_bytes()
        private.unlink()
        try:
            self.assertEqual(shipping.expected_resources("Client"), client)
        finally:
            private.write_bytes(saved)

    def test_every_hall_and_container_is_part_of_the_server_contract(self):
        inventory = shipping.expected_resources("Server")
        historical = {name: digest for name, digest in inventory.items()
                      if name.startswith(("Oberin Halls/", "Oberin Containers/"))}
        self.assertEqual(len(historical), 1147)
        self.assertEqual(historical, {r["path"]: r["output_sha256"] for r in self.historical})
        for name in ("Chests Settings", "Custom Trade Settings", "Lighting Areas", "Oberin Signs/Sign 100-200",
                     "Oberin Config/Server Runtime Config.json", "Creature Settings/Grey Wolf"):
            self.assertIn(name, inventory)
        self.assertIn("Oberin Config/Server Runtime Config.example.json", inventory)
        self.assertFalse(any(name.startswith("Oberin Sounds/") for name in inventory))

    def test_missing_or_changed_historical_source_cannot_become_the_expected_hash(self):
        path = self.game / "serversettings" / self.historical[-1]["path"]
        original = path.read_bytes()
        try:
            for value in (None, b"changed possessions"):
                if value is None:
                    path.unlink()
                else:
                    path.write_bytes(value)
                with self.assertRaisesRegex(ValueError, "1,147-file manifest"):
                    shipping.expected_resources("Server")
        finally:
            path.write_bytes(original)

    def test_added_historical_file_is_not_silently_accepted(self):
        path = self.write("serversettings/Oberin Containers/Unreviewed", b"extra")
        try:
            with self.assertRaisesRegex(ValueError, "1,147-file manifest"):
                shipping.expected_resources("Server")
        finally:
            path.unlink()


if __name__ == "__main__":
    unittest.main()
