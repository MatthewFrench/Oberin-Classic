# Short native commands; CMake presets remain the build source of truth.
set working-directory := "OberinGame"
set windows-shell := ["powershell.exe", "-NoLogo", "-NoProfile", "-Command"]

python := if os() == "windows" { "py -3" } else { "python3" }

# Show the available commands.
default:
    @just --list

# Configure the native Debug tree (without building).
configure:
    cmake --preset all-ninja

# Build Debug client/server and stage runnable packages.
build:
    cmake -P tools/ci/package_native_host.cmake

# Build all Debug harnesses, then run the native behavior tests.
test:
    cmake --workflow --preset native-debug-full

# Run a disposable world and three clients. This build is isolated from packages.
[unix]
multiplayer-test:
    cmake --preset all-ninja-release -B build/multiplayer -DOBERIN_MULTIPLAYER_TEST=ON
    cmake --build build/multiplayer --parallel 3 --target client_app_release server_app_release
    {{ python }} tests/multiplayer/run_session.py --report build/multiplayer/session.json

# Test ordinary Release packages with six local players and disposable saves.
[unix]
playtest:
    {{ python }} tools/ci/packaged_playtest.py --recovery

# Start the packaged Debug client with a separate development state root.
client:
    {{ python }} tools/run_native.py client

# Start a local development server; keep its world outside build output.
server:
    {{ python }} tools/run_native.py server

# Run a server without a display or audio device.
server-headless:
    {{ python }} tools/run_native.py server --headless

# Create an ordinary character; prompt for email and hidden password.
[unix]
account $name $character_class="Fighter" $sex="Male":
    {{ python }} tools/create_account.py --name "$name" --class "$character_class" --sex "$sex"

[windows]
account $name $character_class="Fighter" $sex="Male":
    {{ python }} tools/create_account.py --name "$env:name" --class "$env:character_class" --sex "$env:sex"

# Build and package Release client/server.
release:
    cmake -DVARIANT=release -P tools/ci/package_native_host.cmake

# Package Debug or Release applications (default: Release).
[unix]
package $variant="release":
    cmake "-DVARIANT=$variant" -P tools/ci/package_native_host.cmake

[windows]
package $variant="release":
    cmake "-DVARIANT=$env:variant" -P tools/ci/package_native_host.cmake

# Run the same Debug build, tests and package verification as GitHub Actions.
ci:
    {{ python }} tools/ci/native_ci.py

# Add Release builds and the Release regression suite; never publishes.
ci-release:
    {{ python }} tools/ci/native_ci.py --release

# Verify local Release archives and checksums (Mac also checks extracted signatures).
release-check:
    {{ python }} tools/ci/release.py verify

# FUTURE PUBLIC RELEASE: push a version tag after public/Actions/main/clean checks.
[unix]
release-tag $tag:
    {{ python }} tools/ci/release.py tag --tag "$tag"

[windows]
release-tag $tag:
    {{ python }} tools/ci/release.py tag --tag "$env:tag"
