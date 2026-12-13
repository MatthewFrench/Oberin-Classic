"""Inspect public Release bundles without extracting or running their contents."""
import hashlib
import json
from pathlib import Path, PurePosixPath
import posixpath
import re
import stat
import struct
import tarfile
import zipfile


# Public font binaries and their exact upstream notices are verified independently
# of the working tree. System-installed Mac fonts never enter this inventory.
FONT_HASHES = {
    "BlackChancery-Regular.ttf": "532c89b9841cfbced0f4337863d6b062f4e8b92902f73d369bd302a2b39234d2",
    "DancingScript-Regular.ttf": "48ceb5145740383b3d21dbce5f3010bc456829d46ad92fc0df5fd7ce36c62371",
    "FiraMono-Regular.ttf": "2e00b0cf3106a3d792f35711b7722740b76c02ee7300ea8c60f940584b7a8ac9",
    "NotoSansJP-Regular.otf": "dff723ba59d57d136764a04b9b2d03205544f7cd785a711442d6d2d085ac5073",
    "NotoSansJP-Variable.ttf": "c2f3b4d463500a2ddcd3849cded1fceeb9fd6d1c32e6cbecd568453ba50fc68f",
    "Tangerine-Regular.ttf": "3f5db6010de48f7173939f16621c0e0e794b589eec04e3b04e0a81be848dfab9",
    "TeXGyreChorus-Regular.otf": "b26e0f8edc4c56d881be73c871fb3fbeed045873f9a3202ccad967256d192e65"
}
FONT_NOTICE_HASHES = {
    "BlackChancery/NOTICE.txt": "046122b7c2fb7c4105ffbdfd843989fba0dd5971e27328ea45b830fd3947d721",
    "DancingScript/OFL.txt": "6f090277c00af96651ce6dbcc38ff1591047a3bffef486e80b6a32e8276a8201",
    "FiraMono/OFL.txt": "99bfb7c1e845b79d1031fcf37e678178eb4a8c7cc74a3f218ddf7223083a6fcd",
    "NotoSansJP/COPYRIGHT.txt": "b6b3693024ca3a2c98589ff66ab87c4140ff655d4bf27dc7f602b332570c5b3b",
    "NotoSansJP/OFL.txt": "6a73f9541c2de74158c0e7cf6b0a58ef774f5a780bf191f2d7ec9cc53efe2bf2",
    "NotoSansJP-Variable/OFL.txt": "1c05c68c34f9708415aada51f17e1b0092d2cea709bf4a94cd38114f9e73d7d9",
    "Tangerine/OFL.txt": "adadb8d5d34fe2218dca0f4a4919a9b6f81dfaebb289e5446ac7b3063d6965e9",
    "TeXGyreChorus/GUST-FONT-LICENSE.txt": "2bd69affc3da00715116f713f57eab9707e96daf3562ad0215987b15b9c16f73",
    "TeXGyreChorus/LPPL-1.3c.txt": "3d262cdf34dafa6955f703c634a8c238ec44109bc8dd6ef34fb7aa54809f7e66",
    "TeXGyreChorus/MANIFEST-TeX-Gyre-Chorus.txt": "f605b07ca7d34a5beff322c4177db1dbad02163b77b24d99c0d33124f102f633",
    "TeXGyreChorus/README-TeX-Gyre-Chorus.txt": "e36730e8a5ddee2e176ddc5b0d788fc3c1c3017df47c00c87fc50ccd1087b0b6"
}
GAME = Path(__file__).resolve().parents[2]
SERVER_SEED_ENTRIES = (
    "Chests Settings", "Creature Settings", "Custom Trade Settings", "Item Settings",
    "Lighting Areas", "Login Message", "NPC Settings", "Oberin Config", "Oberin Halls",
    "Oberin Containers", "Oberin Signs", "Server Settings", "Weapon Settings",
)
PLATFORMS = ("macos-arm64", "macos-x86_64", "linux-x86_64", "windows-x86_64")
NOTICES = (
    "LICENSE", "ASSETS_LICENSE.md", "TRADEMARKS.md", "README.txt",
    "ThirdParty/Pomme/LICENSE.md", "ThirdParty/OpenPlay/APPLE_LICENSE.txt",
    "ThirdParty/OpenPlay/MODIFICATIONS.md",
    "ThirdParty/SDL3/LICENSE.txt", "ThirdParty/SDL3_ttf/LICENSE.txt",
    "ThirdParty/FreeType/LICENSE.TXT", "ThirdParty/TIFF/LICENSE.md",
    "ThirdParty/DearImGui/LICENSE.txt", "ThirdParty/Argon2/LICENSE",
    "ThirdParty/nlohmann-json/LICENSE.MIT", "ThirdParty/curl/copyright",
)


def _digest(path):
    value = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(65536), b""):
            value.update(chunk)
    return value.hexdigest()


def expected_resources(role):
    """Inventory the canonical runtime inputs, including empty data forks.

    Extracted image/audio inspection copies and desktop metadata are not runtime
    inputs. This works from a source archive as well as a Git checkout.
    """
    expected = {}

    def add(path, name):
        if path.is_symlink() or not path.is_file():
            raise ValueError("Missing canonical source file " + name)
        if name in expected:
            raise ValueError("Duplicate canonical source file " + name)
        expected[name] = _digest(path)

    def files(directory):
        if not directory.is_dir():
            raise ValueError("Missing canonical source directory " + str(directory))
        return sorted(p for p in directory.rglob("*") if p.is_file() and
                      not any(part.startswith(".") for part in p.relative_to(directory).parts))

    assets = GAME / "assets"
    for name in ("Oberin World", "Healthbar Settings.txt"):
        add(assets / name, name)
    graphics = assets / "Oberin Graphics"
    for path in files(graphics):
        if path.parent == graphics and (path.suffix == ".pxt" or
                path.name in ("General.pxt.rsrc", "Emblems.pxt.rsrc")):
            add(path, "Oberin Graphics/" + path.name)
    for path in files(assets / "fonts"):
        if path.name == "Geneva.ttf":
            continue
        relative = path.relative_to(assets / "fonts").as_posix()
        name = "fonts/" + relative
        add(path, name)
        if path.suffix.lower() in (".ttf", ".otf", ".ttc") and relative not in FONT_HASHES:
            raise ValueError("Unlisted community font: " + name)
    for name, pinned in {**FONT_HASHES, **{"licenses/" + key: value for key, value in FONT_NOTICE_HASHES.items()}}.items():
        if not (assets / "fonts" / name).is_file():
            raise ValueError("Missing canonical font or notice: " + name)
        # Private preservation retains a different Tangerine. Shipping and
        # exporting must still use the pinned public font bytes.
        expected["fonts/" + name] = pinned
    for suffix in (".rsrc", ".rsrc.rsrc"):
        name = "Oberin" + role + suffix
        add(GAME / "rsrc" / name, name)
    if role == "Client":
        sounds = assets / "Oberin Sounds"
        for path in files(sounds):
            if path.parent == sounds and (path.name in ("Sounds.sds", "Sounds.sds.rsrc") or
                    re.fullmatch(r"music [0-9]+(?:\.(?:aif|aifc|aiff|mp3))?|music_[0-9][0-9]\.(?:aif|aifc|aiff|mp3)", path.name)):
                add(path, "Oberin Sounds/" + path.name)
    elif role == "Server":
        seed = GAME / "serversettings"
        for entry in SERVER_SEED_ENTRIES:
            path = seed / entry
            for file in files(path) if path.is_dir() else (path,):
                name = file.relative_to(seed).as_posix()
                add(file, name)
        manifest = json.loads((GAME.parent / "data/historical-world/manifest.json").read_text(encoding="utf-8"))
        records = manifest["included"]
        canonical = {record["path"]: record["output_sha256"] for record in records}
        retained = {name: value for name, value in expected.items()
                    if name.startswith(("Oberin Halls/", "Oberin Containers/"))}
        if manifest["member_count"] != 1147 or len(records) != 1147 or len(canonical) != 1147 or retained != canonical:
            raise ValueError("Historical hall/container source differs from its 1,147-file manifest")
    else:
        raise ValueError("Unknown asset role")
    return expected


def _name(name):
    while name.startswith("./"):
        name = name[2:]
    name = name.rstrip("/")
    if not name or name.startswith("/") or "\\" in name or any(
            part in ("", ".", "..") for part in name.split("/")):
        raise ValueError("Unsafe archive member path")
    return name


def _architecture(data, platform, name):
    if platform.startswith("macos-"):
        cpu = 0x0100000C if platform == "macos-arm64" else 0x01000007
        ok = len(data) >= 8 and data[:4] == b"\xcf\xfa\xed\xfe" and struct.unpack_from("<I", data, 4)[0] == cpu
        fat = {b"\xca\xfe\xba\xbe": (">", 20), b"\xbe\xba\xfe\xca": ("<", 20),
               b"\xca\xfe\xba\xbf": (">", 32), b"\xbf\xba\xfe\xca": ("<", 32)}
        if len(data) >= 8 and data[:4] in fat:
            endian, stride = fat[data[:4]]
            count = struct.unpack_from(endian + "I", data, 4)[0]
            ok = 0 < count <= 16 and len(data) >= 8 + count * stride
            ok = ok and cpu in [struct.unpack_from(endian + "I", data, 8 + i * stride)[0]
                                for i in range(count)]
    elif platform.startswith("linux-"):
        ok = len(data) >= 20 and data[:6] == b"\x7fELF\x02\x01" and struct.unpack_from("<H", data, 18)[0] == 62
    else:
        offset = struct.unpack_from("<I", data, 60)[0] if len(data) >= 64 else len(data)
        ok = data[:2] == b"MZ" and offset + 26 <= len(data) and data[offset:offset + 4] == b"PE\x00\x00"
        ok = ok and struct.unpack_from("<H", data, offset + 4)[0] == 0x8664 and struct.unpack_from("<H", data, offset + 24)[0] == 0x20B
    if not ok:
        raise ValueError("Wrong or unreadable native architecture in " + name)


def check_bundle(path, role, platform, *, require_windows_crt=True):
    """Require usable resources, notices, fonts and native runtime dependencies.

    This complements release.py's executable/test-driver checks. It does not
    perform a dynamic loader or operating-system signature assessment.
    """
    path = Path(path)
    if role not in ("Client", "Server") or platform not in PLATFORMS:
        raise ValueError("Unknown shipping role or platform")
    component = "Oberin " + role
    mac = platform.startswith("macos-")
    windows = platform.startswith("windows-")
    contents = component + "/" + component + ".app/Contents"
    resources = contents + "/Resources" if mac else component
    executable = contents + "/MacOS/" + component if mac else component + "/" + component + (".exe" if windows else "")
    canonical = {resources + "/" + name: value for name, value in expected_resources(role).items()}
    packaged_fonts = {resources + "/fonts/" + font for font in FONT_HASHES}
    entries = {}

    def collect(name, size, mode, regular, link, stream):
        name = _name(name)
        if name in entries:
            raise ValueError("Duplicate bundle member " + name)
        if not name.startswith(component + "/") and name != component:
            raise ValueError("Unexpected bundle root " + name)
        if PurePosixPath(name).name.casefold() == "geneva.ttf":
            raise ValueError("Community bundle contains Geneva.ttf")
        if PurePosixPath(name).suffix.lower() in (".ttf", ".otf", ".ttc") and name not in packaged_fonts:
            raise ValueError("Unlisted or misplaced community font: " + name)
        header = b""
        digest = None
        if regular:
            with stream() as data:
                # Covers PE header offsets while bounding memory for every file.
                header = data.read(min(size, 1024 * 1024))
                if name in canonical or PurePosixPath(name).name in FONT_HASHES or "/Fonts/licenses/" in name:
                    hasher = hashlib.sha256(header)
                    for chunk in iter(lambda: data.read(65536), b""):
                        hasher.update(chunk)
                    digest = hasher.hexdigest()
        entries[name] = dict(size=size, mode=mode, regular=regular, link=link,
                             header=header if name == executable or name.casefold().endswith((".dll", ".dylib", ".so", "/openplay")) or "/libSDL3.so" in name else b"",
                             digest=digest)

    try:
        if windows:
            with zipfile.ZipFile(path) as archive:
                for item in archive.infolist():
                    mode = item.external_attr >> 16
                    regular = not item.is_dir() and stat.S_IFMT(mode) in (0, stat.S_IFREG)
                    collect(item.filename, item.file_size, mode, regular, None,
                            lambda item=item: archive.open(item))
        else:
            with tarfile.open(path, "r|gz") as archive:
                for item in archive:
                    collect(item.name, item.size, item.mode, item.isfile(),
                            item.linkname if item.issym() else None,
                            lambda item=item: archive.extractfile(item))
    except (OSError, EOFError, tarfile.TarError, zipfile.BadZipFile) as error:
        raise ValueError("Cannot read shipping bundle " + path.name) from error

    def require(name, *, executable=False, allow_empty=False):
        original = name
        seen = set()
        while True:
            if name not in entries or name in seen:
                raise ValueError("Missing or broken bundle file " + original)
            seen.add(name)
            info = entries[name]
            if info["regular"]:
                if info["size"] <= 0 and not allow_empty:
                    raise ValueError("Empty bundle file " + original)
                if executable and not windows and not info["mode"] & 0o111:
                    raise ValueError("Bundle file is not executable " + original)
                return info
            link = info["link"]
            if not link or link.startswith("/") or "\\" in link:
                raise ValueError("Bundle file is not regular " + original)
            name = posixpath.normpath(posixpath.join(posixpath.dirname(name), link))
            if not name.startswith(component + "/"):
                raise ValueError("Bundle link escapes application folder " + original)

    _architecture(require(executable, executable=True)["header"], platform, executable)
    require(component + "/README.txt")
    for notice in NOTICES:
        if notice == "ThirdParty/curl/copyright" and not windows:
            continue
        require(component + "/Legal/" + notice)
    for font, expected in FONT_HASHES.items():
        if require(resources + "/fonts/" + font)["digest"] != expected:
            raise ValueError("Unexpected community font " + font)
    for name, expected in FONT_NOTICE_HASHES.items():
        for prefix in (resources + "/fonts/licenses/", component + "/Legal/ThirdParty/Fonts/licenses/"):
            if require(prefix + name)["digest"] != expected:
                raise ValueError("Unexpected community font notice: " + prefix + name)
    for name, expected in canonical.items():
        info = require(name, allow_empty=True)
        if info["digest"] != expected:
            raise ValueError("Canonical game content differs from source: " + name)
    for asset in ("Oberin World", "Oberin" + role + ".rsrc.rsrc", "Oberin Graphics/5128.pxt",
                  "Oberin Graphics/General.pxt.rsrc", "Oberin Graphics/Emblems.pxt.rsrc"):
        require(resources + "/" + asset)
    if role == "Client":
        require(resources + "/Oberin Sounds/Sounds.sds.rsrc")
        require(resources + "/Oberin Sounds/music 1")
    else:
        for asset in ("Server Settings", "Item Settings", "NPC Settings", "Weapon Settings",
                      "Chests Settings", "Creature Settings/Grey Wolf", "Oberin Halls/Halls Locations"):
            require(resources + "/" + asset)
        for helper in ("create_account.py", "bootstrap_admin.py"):
            require(component + "/tools/" + helper)
        launcher = "Start Local World.command" if mac else "Start Local World.cmd" if windows else "start-local-world.sh"
        require(component + "/" + launcher, executable=True)

    if mac:
        require(contents + "/Info.plist")
        libraries = (contents + "/Frameworks/libSDL3.0.dylib",
                     contents + "/Frameworks/OpenPlay.framework/Versions/A/OpenPlay",
                     contents + "/PlugIns/tcpip.so.bundle/Contents/MacOS/tcpip.so")
    elif windows:
        # Windows loads DLL names without regard to case.
        case_map = {}
        for name in entries:
            folded = name.casefold()
            if folded in case_map:
                raise ValueError("Ambiguous Windows bundle path " + name)
            case_map[folded] = name
        dlls = ["SDL3.dll", "OpenPlay.dll", "OpenPlay Modules/TCPIP.dll"]
        if require_windows_crt:
            dlls += ["msvcp140.dll", "vcruntime140.dll", "vcruntime140_1.dll"]
            require(component + "/Windows Runtime.txt")
        libraries = []
        for dll in dlls:
            requested = component + "/" + dll
            libraries.append(case_map.get(requested.casefold(), requested))
    else:
        require(component + "/launch-oberin-" + role.lower() + ".sh", executable=True)
        require(component + "/Launch Oberin " + role + ".desktop")
        # SDL's usual soname symlinks must resolve to a real packaged library.
        libraries = (component + "/libSDL3.so", component + "/OpenPlay Modules/libOpenPlay.so",
                     component + "/OpenPlay Modules/libtcpip.so")
    for library in libraries:
        _architecture(require(library)["header"], platform, library)
