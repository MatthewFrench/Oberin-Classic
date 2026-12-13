# Build Oberin

Run the `just` commands from the repository root. The direct CMake commands below run from `OberinGame/`. Use a fresh build directory when changing compiler or architecture.

## Prerequisites

- Git, [CMake 3.25+](https://cmake.org/download/), [Ninja](https://ninja-build.org/) and a C++20 compiler
- [Python 3.12+](https://www.python.org/downloads/) for development and release checks. The standalone account helpers support Python 3.8+
- [just 1.33+](https://just.systems/man/en/packages.html) for the optional shortcuts
- libcurl development headers and libraries for in-game character creation
- Internet access for dependencies fetched by CMake

CMake builds SDL3 and the other selected dependencies. A separate SDL3 installation is unnecessary. If libcurl is installed outside the usual search paths, set `CURL_ROOT` to its installation prefix and confirm that the CMake summary enables it.

## Platform scope

Development focuses on Apple silicon Macs running macOS 26 or later, Windows 11
x64, and Linux x86-64 with Ubuntu 24.04-compatible system libraries. The current
local Mac packages require macOS 26. Older operating systems and Intel Macs are
best-effort targets. State the minimum OS in each release's notes.

The local validation setup uses one Apple silicon Mac. It runs the native Mac
client, Windows x64 under Wine, and Linux x86-64 in Docker concurrently against a
local server. Intel Mac binaries have also run under Rosetta. Record which
runtime was used when reporting results. These checks cover the applications and
shared gameplay. Native desktop prompts and device-specific behavior may differ.

Separate physical machines are optional. Multiple clients on one computer need
distinct accounts and writable client directories. The [multiplayer runner](OberinGame/tests/multiplayer/README.md)
creates both automatically.

## Install dependencies

### Ubuntu 24.04

```sh
sudo apt-get update
sudo apt-get install --no-install-recommends -y \
  gcc-14 g++-14 git pkg-config cmake ninja-build python3 python3-venv \
  xvfb xauth desktop-file-utils libcurl4-openssl-dev libfontconfig1-dev \
  libasound2-dev libpulse-dev libpipewire-0.3-dev \
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev \
  libxi-dev libxss-dev libxtst-dev libxrender-dev libxkbcommon-dev \
  libwayland-dev wayland-protocols libdecor-0-dev libdrm-dev libgbm-dev \
  libgl1-mesa-dev libgles2-mesa-dev libegl1-mesa-dev \
  libdbus-1-dev libibus-1.0-dev libudev-dev libusb-1.0-0-dev
export CC=gcc-14
export CXX=g++-14
```

Install [just](https://just.systems/man/en/packages.html) for the shortcuts, or
use [the direct CMake commands](#without-just). Keep the compiler environment
settings when opening another terminal for a build.

### Debian 13

```sh
sudo apt-get update
sudo apt-get install --no-install-recommends -y \
  build-essential git pkg-config cmake ninja-build just python3 python3-venv \
  libcurl4-openssl-dev libx11-dev libxext-dev libxrandr-dev libxinerama-dev \
  libxcursor-dev libxi-dev libxfixes-dev libxss-dev libxkbcommon-dev \
  libasound2-dev libpulse-dev libudev-dev libgl-dev libegl-dev
```

For other distributions, see [SDL's Linux dependency guide](https://wiki.libsdl.org/SDL3/README-linux).

### macOS

Install Xcode or the [Xcode Command Line Tools](https://developer.apple.com/documentation/xcode/installing-the-command-line-tools). With Homebrew, install the remaining tools using:

```sh
brew install cmake ninja git python just
```

Use Terminal for the commands below. Architecture-specific and Xcode presets are listed in `OberinGame/CMakePresets.json`.

### Windows

Install Git and Python 3.12 with the `py` launcher. In the [Visual Studio installer](https://visualstudio.microsoft.com/downloads/), select **Desktop development with C++**, a Windows SDK, **C++ Clang compiler for Windows**, and **C++ CMake tools for Windows**.

From PowerShell at the repository root, initialize the x64 compiler environment and install the same CMake and Ninja versions as [native CI](.github/workflows/native.yml). The tools and vcpkg checkout below stay under the ignored `.cache/` directory. Use the same PowerShell session for both blocks. This path works without `just`.

```powershell
$ErrorActionPreference = "Stop"
$repo = (Get-Location).Path
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw "Visual Studio C++ tools are missing" }
& "$vs\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
$clang = "$vs\VC\Tools\Llvm\x64\bin"
if (-not (Test-Path "$clang\clang-cl.exe")) { throw "Install the Visual Studio C++ Clang compiler" }
$env:PATH = "$clang;$env:PATH"
$env:CC = "clang-cl"
$env:CXX = "clang-cl"
Get-Command clang-cl

$tools = Join-Path $repo ".cache/windows-tools"
py -3.12 -m venv $tools
if ($LASTEXITCODE -ne 0) { throw "Python 3.12 environment creation failed" }
& "$tools\Scripts\python.exe" -m pip install --only-binary=:all: cmake==4.2.3 ninja==1.13.0
if ($LASTEXITCODE -ne 0) { throw "Build tool installation failed" }
$env:PATH = "$tools\Scripts;$env:PATH"
```

Install static curl with Windows Schannel using CI's pinned vcpkg revision. The `curl.exe` command alone does not supply development headers or libraries.

```powershell
$vcpkg = Join-Path $repo ".cache/windows-vcpkg"
$env:VCPKG_ROOT = $vcpkg
if (-not (Test-Path "$vcpkg/.git")) {
    git clone https://github.com/microsoft/vcpkg.git $vcpkg
    if ($LASTEXITCODE -ne 0) { throw "vcpkg clone failed" }
}
git -C $vcpkg checkout --detach c52f7bd748185ef0e0daf033d9f2ddfc8a3449ea
if ($LASTEXITCODE -ne 0) { throw "vcpkg revision checkout failed" }
& "$vcpkg\bootstrap-vcpkg.bat" -disableMetrics
if ($LASTEXITCODE -ne 0) { throw "vcpkg bootstrap failed" }
& "$vcpkg\vcpkg.exe" install 'curl[core,ssl,winidn]:x64-windows-static-md' --disable-metrics
if ($LASTEXITCODE -ne 0) { throw "curl installation failed" }
$env:CMAKE_TOOLCHAIN_FILE = "$vcpkg/scripts/buildsystems/vcpkg.cmake"
$env:VCPKG_TARGET_TRIPLET = "x64-windows-static-md"

python OberinGame/tools/ci/native_ci.py --release
if ($LASTEXITCODE -ne 0) { throw "Native validation failed" }
```

The last command builds, tests and packages Debug and Release. Confirm that configuration reports `libcurl enabled via CMake package discovery`. A server window opens briefly while the packaged server starts a temporary loopback world and checks both game and registration services. This test leaves your normal worlds alone. The Release folders are under `dist\release\windows-x86_64`. These instructions target x64 and assume a fresh CMake build tree.

Repeat the developer-shell, `PATH`, compiler and toolchain environment setup in a new terminal. For the optional `just` shortcuts, install `Casey.Just` with `winget install --id Casey.Just --exact`. The launch helpers use `py -3`.

## Build and run

From the repository root:

```sh
just build
just server
```

Leave the server running, then open a second terminal:

```sh
just client
```

Use `just server-headless` on a server without a display. Follow the [first-run walkthrough](README.md#get-started) to create a character, and [Hosting](HOSTING.md) for server configuration.

The launch commands keep writable development state outside the checkout:

- Linux: `$XDG_DATA_HOME/Oberin/Dev Server` and `Dev Client`, defaulting to `~/.local/share/Oberin/`
- macOS: `~/Library/Application Support/Oberin/Dev Server` and `Dev Client`
- Windows: `%LOCALAPPDATA%\Oberin\Dev Server` and `Dev Client`

Set `OBERIN_RUNTIME_SERVER_ROOT` or `OBERIN_RUNTIME_CLIENT_ROOT` to an absolute directory outside build/package output to override these locations. On Linux, the shortcuts also keep legacy preferences under `<state root>/config`; Windows uses its normal per-user preference location.

On macOS, explicit runtime-root overrides also isolate native preference files
and preserve other instances' saved window state. Without an override, the usual
per-user preference location is retained.

For local-only gameplay testing, set `OBERIN_OPENPLAY_LOOPBACK_ONLY=1` on both
server and client launches. This binds OpenPlay's TCP/UDP, discovery and internal
wake sockets to `127.0.0.1`. Unset it (or use `0`) for ordinary hosting; any other
nonempty value enables the restriction. Account HTTP is separately restricted to
loopback by `just server`.

`just server` enables account creation only for a new state directory and preserves existing worlds and settings. It binds account HTTP to loopback. Gameplay still needs a firewall or trusted private network.

## Tests

After `just release`, run `just playtest` on macOS or Linux. It starts a
disposable loopback world and six ordinary clients, checks account creation
and reconnects, restores a backup, and rehearses administrator rollback, an
interrupted server and a failed save. It uses temporary accounts and passes
their generated test passwords to the clients on the local command line.
To test downloads, extract both folders side by side and run
`python3 OberinGame/tools/ci/packaged_playtest.py --packages "/path/to/extracted folder" --recovery`.

Run `just multiplayer-test` on macOS or Linux for an isolated three-player session. It uses a separate build directory and temporary accounts. See [the multiplayer guide](OberinGame/tests/multiplayer/README.md) for cross-platform runs and the release build boundary.

```sh
just test
python3 -m unittest discover -s OberinGame/tools/tests -p 'test_*.py'
```

Use `py -3` for the Python command on Windows. The Python suite also checks the historical world, guild artwork and Classic Mac archives against their recorded hashes. For focused suites and graphics tests on a headless host, see [Tests](OberinGame/tests/README.md).

## Packages

Players can use [GitHub Releases](https://github.com/MatthewFrench/Oberin-Classic/releases) without building. The [local server launchers](HOSTING.md#first-local-server) use a separate world from `just server`.
Windows Release packages include the x64 Visual C++ runtime when built in a Developer PowerShell with `VCToolsRedistDir` set. To select a specific installed runtime, set `OBERIN_WINDOWS_CRT_DIR` to the absolute `x64/Microsoft.VC*.CRT` directory. Set `OBERIN_REQUIRE_WINDOWS_CRT=1` to fail when missing. Local builds without it include installation instructions in `Windows Runtime.txt`.
For CI parity, activation, trusted version tags, and optional Mac notarization,
see [Native builds and releases](.github/CI.md). Repository Actions remains
disabled while private. The `just ci` and `just ci-release` helpers require Python
3.12+ and run locally without publishing.

```sh
just release
```

Debug packages are written to `dist/debug/<platform>-<architecture>/`; Release packages go to `dist/release/<platform>-<architecture>/`. Each contains separate **Oberin Client** and **Oberin Server** folders. Archives and checksum files go to `dist/archives/<variant>/`.

Stop the applications before rebuilding their packages. Packaging recreates its output directory, so never store a live world there. Keep each complete application folder together when moving or distributing it.

On Linux, use `launch-oberin-client.sh` or `launch-oberin-server.sh` in the corresponding folder. These launchers set the bundled library and OpenPlay module paths. The `.desktop` launchers also require Python 3.8+; your desktop may ask you to allow launching them. On macOS open the `.app` bundle; on Windows run the `.exe`.

Before distributing an archive, verify its checksum, extract it into a new directory, and try the client/server together. See the extracted `README.txt` for package-specific instructions.

## Without just

From the repository root, build and package Debug applications:

```sh
cmake -P OberinGame/tools/ci/package_native_host.cmake
```

For Release:

```sh
cmake -DVARIANT=release -P OberinGame/tools/ci/package_native_host.cmake
```

Launch the Debug packages:

```sh
python3 OberinGame/tools/run_native.py server
python3 OberinGame/tools/run_native.py client
```

Add `--headless` for a server without a display, or `--variant release` to launch Release packages. Use `py -3` in place of `python3` on Windows.

### Direct CMake builds

On Windows, the [PowerShell instructions](#windows) above run the full build for you. For direct CMake configuration in that same shell, add `-DVCPKG_TARGET_TRIPLET=x64-windows-static-md -DOBERIN_REQUIRE_CURL=ON` to each **configure** command below. The triplet must match the installed curl library. If an earlier configuration cached a different triplet, reconfigure with `--fresh`.

From `OberinGame/`, build both Debug applications:

```sh
cmake --preset all-ninja
cmake --build --preset native-debug-apps --parallel
```

For Release:

```sh
cmake --preset all-ninja-release
cmake --build --preset native-release-apps --parallel
```

To configure, build and test the Debug applications and harnesses:

```sh
cmake --workflow --preset native-debug-full
```

Client-only and server-only configure presets are `client-ninja` and `server-ninja`. Run `cmake --list-presets` to see the available configurations. For VS Code, open `Oberin.code-workspace` and select a preset in CMake Tools.
