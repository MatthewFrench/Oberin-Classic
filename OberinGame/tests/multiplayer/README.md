# Three-client multiplayer test

Run `just multiplayer-test` from the repository root on macOS or Linux. The recipe builds an instrumented server and client in `OberinGame/build/multiplayer/`, starts a new world on loopback, creates three disposable accounts, and runs three client processes. It saves observations in `OberinGame/build/multiplayer/session.json`. The first build downloads dependencies.

## What the test measures

1. Each character speaks to break initial stealth. The test waits until all three clients resolve the names. Each sends another greeting. Every client must receive the matching sender ID and text.
2. Each pair gives items in both directions. The test checks bread, coal and amber in all three client inventories and the authoritative server inventory after each of the six transfers. It checks the saved accounts again after logout.
3. The Fighter and Ranger equip their starting knives. The test server spawns one ordinary grey wolf next to the starting group. The clients must see the same creature ID. A Fighter attack draws a real injury.
4. The Cleric casts Lesser Heal. The server and injured client must both report recovery. The caster must spend mana and one Ginseng. The runner allows additional casts for normal spell fizzles.
5. The group targets the same wolf. The server must record damage and remove it. All three clients must report falling health for that creature and then its disappearance. Everyone must survive.

The controller calls the normal client action functions and reads the resulting network updates. It does not drive the menus, prescribe damage, or award credit. A shared target does not imply that every attack landed. Combat uses the game's random rolls. Investigate failures with the recorded sequence and states before changing an expectation.

## Repeat without rebuilding

From `OberinGame/`, choose rotation 0, 1 or 2. The default session uses three local copies of one client.

```sh
python3 tests/multiplayer/run_session.py --rotate 1 --report build/multiplayer/rotation-1.json
```

| Rotation | Macfern | Winoak | Linpine |
| --- | --- | --- | --- |
| 0 | Fighter | Ranger | Cleric |
| 1 | Cleric | Fighter | Ranger |
| 2 | Ranger | Cleric | Fighter |

## Cross-platform run on a Mac

Use the same source revision for the Mac, Windows x64 and Linux x86-64 binaries. Build each with `-DOBERIN_MULTIPLAYER_TEST=ON` in a separate directory. These local test builds have a command-file reader and a test-only creature spawn. Never host them publicly. The package workflow rejects test-enabled builds.

Without just, build the Mac test programs from `OberinGame/` using

```sh
cmake --preset all-ninja-release -B build/multiplayer -DOBERIN_MULTIPLAYER_TEST=ON
cmake --build build/multiplayer --parallel 3 --target client_app_release server_app_release
```

For Windows use a dedicated Wine prefix with the required runtime and a Z drive mapping to the host filesystem. Supply the path to the built `Oberin Client.exe` with its DLLs and resources beside it.

For Linux use an already running disposable Docker Desktop container that can reach `host.docker.internal`. No host ports need to be published. Inside the container, build the test client with the same CMake commands at `/work/OberinGame`. Put this executable script at `/run-client.sh` in the container.

```sh
#!/bin/sh
set -eu
build=/work/OberinGame/build/multiplayer
export OPENPLAY_LIB="$build/external/OpenPlay_Release/src/OpenPlay_Release-build"
export LD_LIBRARY_PATH="$build/sdl3_release/lib:$OPENPLAY_LIB${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export SDL_AUDIODRIVER=dummy SDL_RENDER_DRIVER=software
cd "$build/client/release"
exec "./Oberin Client" "$@"
```

Set the two paths and container name for your environment and run all three role assignments.

```sh
for role in 0 1 2; do
  python3 tests/multiplayer/run_session.py \
    --windows-client "$WINDOWS_CLIENT" --wine-prefix "$TEST_WINE_PREFIX" \
    --linux-container "$LINUX_CONTAINER" --rotate "$role" \
    --report "build/multiplayer/cross-$role.json" || exit 1
done
```

All three programs must run concurrently. The runner uses local command files and reads the state each program emits to stdout. It removes temporary world and client data when the session ends. The test accounts use generated passwords passed to the native autologin command. Only use this on a trusted test machine. Reports contain the test names, commands and gameplay state. Do not attach a live server or personal Wine profile.

## Merchant, bank and consumable checks

Use the same opt-in instrumented build for a wider gameplay session.

```sh
python3 tests/multiplayer/run_gameplay.py --report build/multiplayer/gameplay.json
```

The runner creates a disposable world and three ordinary accounts. Before their
first login, it places one at a real merchant that sells bread and another at a
real bank. It supplies test gold, mana potions and reduced health, mana and hunger
in those offline account files. Each reported transaction then uses the normal
client action and server handler.

The session checks ground item drops and partial pickups, bank item and gold
deposits and withdrawals, a merchant purchase and sale, food, healing potions and
mana potions. The client inventories must match the server, including the two
empty bottles produced by the potions. The saved accounts must retain their
inventory, bank contents and gold. Finally, the server and all three clients
restart and the runner compares those balances again.

The script accepts the same binary paths and role rotations as `run_session.py`.
Use `--rotate 1` and `--rotate 2` to give each class a turn at the merchant and bank.
These checks invoke gameplay actions without driving the menus. They do not
cover crafting, pets, death recovery or full-inventory failure cases.

## Crafting and party membership

From `OberinGame/`, run
`python3 tests/multiplayer/run_crafting.py --report build/multiplayer/crafting.json`
with the same instrumented build. The test supplies logs, cloth, shears and
craft skills before the first login. It compares the party list on the client
and server after adding and removing another player. It then checks ingredients,
recipe yields and saved inventory for kindling and bandages. It permits up to
five attempts per recipe to account for random failures.
