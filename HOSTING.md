# Host an Oberin server

Build or extract matching native client/server packages using [Building](BUILDING.md). Start with a local world and disposable credentials on a trusted private network.

Free, noncommercial community servers may use and modify the covered assets under the [Oberin Assets License](ASSETS_LICENSE.md). Identify independent servers clearly under the [trademark policy](TRADEMARKS.md).

## First local server

For local play, extract the [Server download](https://github.com/MatthewFrench/Oberin-Classic/releases) and open the launcher next to its README. Keep the window open while playing.

| System | Launcher | World directory |
| --- | --- | --- |
| Mac | `Start Local World.command` | `~/Library/Application Support/Oberin/Local World` |
| Windows | `Start Local World.cmd` | `%LOCALAPPDATA%\Oberin\Local World` |
| Linux desktop | `./start-local-world.sh` | `$XDG_DATA_HOME/Oberin/Local World`, defaulting to `~/.local/share/Oberin/Local World` |

These launchers bind account creation and gameplay to this computer. They enable creation when they first create the directory and preserve an existing world's settings. In the matching client, select **Local Server** and [create a character](#create-a-character-in-the-client). **Local Server** is selected by default on a first run. Use the same launcher each time. For a backup, quit the server normally before copying the entire world directory.

The server window shows the active world directory under **Server files & settings**. Use **Show in Finder** on Mac or **Open folder** on Windows and Linux to open it. See the [FAQ](Documentation/FAQ.md) if registration is closed or you need to distinguish a direct launch from a local world.

## Development and custom worlds

For development, run `just server` from the repository root, or `just server-headless` without a display. It keeps the world outside the checkout, binds account HTTP to loopback and enables account creation for a new world. See [Build and run](BUILDING.md#build-and-run) for the state-directory defaults.

For custom hosting, keep the whole **Oberin Server** folder and launch the executable directly from a terminal with an explicit writable root. The local world launcher deliberately ignores custom network and world overrides.

### Linux

```sh
export OBERIN_RUNTIME_SERVER_ROOT="$HOME/.local/share/oberin-private-server"
export OBERIN_CHARACTER_CREATION_BIND_ADDRESS=127.0.0.1
./launch-oberin-server.sh
```

For a headless server, replace the last line with:

```sh
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./launch-oberin-server.sh
```

### macOS

```sh
export OBERIN_RUNTIME_SERVER_ROOT="$HOME/Library/Application Support/Oberin/Private Server"
export OBERIN_CHARACTER_CREATION_BIND_ADDRESS=127.0.0.1
"./Oberin Server.app/Contents/MacOS/Oberin Server"
```

### Windows PowerShell

```powershell
$env:OBERIN_RUNTIME_SERVER_ROOT = "$env:LOCALAPPDATA\Oberin\Private Server"
$env:OBERIN_CHARACTER_CREATION_BIND_ADDRESS = "127.0.0.1"
& ".\Oberin Server.exe"
```

Set the same variables on every launch. A double-clicked application does not inherit settings from a separate terminal. For local-only gameplay, set `OBERIN_OPENPLAY_LOOPBACK_ONLY=1` for both the server and client before launching them. See [Building](BUILDING.md#prerequisites) for tested platforms.

Character creation is **on by default** the first time the server initializes a new, empty world directory. This also works when launching the application directly. An existing world that has registration disabled stays closed after upgrades and restarts. To enable registration manually, stop the server, create a file named exactly `CC Status` containing `On` in the writable world directory, then restart. Do not add a `.txt` extension.

Open `http://127.0.0.1:44779/character-creator/status`; its JSON `status` should be `"OK"`. Start the matching client and select **Local Server** for a world running on this computer. For a remote server or a custom connection address, choose **Other** and enter the host supplied by its operator.

## Create a character in the client

1. Click **Create a Character** on the login screen.
2. Enter your character name and email, enter your password twice and choose an appearance.
3. Click **Choose class** and select a class.
4. Keep the suggested skills or adjust them. **Reset** frees all ten points and **Suggested** restores the class defaults.
5. Click **Create & play** to enter the world.

New characters receive an equipped robe, basic tools, bread, potions and reagents. These supplies are granted once. Account creation does not grant staff privileges.

The creator uses the login server automatically. Local creation defaults to `http://127.0.0.1:44779`. Remote creation uses certificate-verified HTTPS on the selected host. If the operator supplies a separate account service, open **Advanced** and enter the scheme, host and optional port without a path. HTTP is available only for loopback addresses.

**Back to login** or Escape cancels the screen. A request already received by the server cannot be undone. If the result is uncertain, try normal login before submitting again. If creation succeeds but the game connection fails, the account already exists.

If the creator is offline, enable account creation on the server. If the client reports missing account-service support, install libcurl development files and rebuild both applications from the same version.

### Terminal account creation

With the server running and creation enabled, run from the repository root:

```sh
python3 OberinGame/tools/create_account.py --name Aldor --class Fighter --sex Male
```

The helper prompts for email and a hidden, confirmed password. It supplies a starting skill allocation for the chosen class. Use `--help` for options, or `--endpoint` for a different local port or operator-managed HTTPS address. It refuses remote plaintext HTTP by default.

From a standalone server package, use `tools/create_account.py`; on Windows use `py -3`. Passwords are not command-line arguments or saved by the helper. After an uncertain response, try logging in before creating the account again.

## Account creation and status

The account HTTP service provides:

- `/status`: server status and player count
- `/character-creator/status`: account-creation availability
- `/character-creator/options`: class, appearance and starting-skill choices
- `/private/health`: operational details

The presence of `CC Status` at startup enables registration, even if the file contains `Off`. To disable creation without a staff account, stop the server, remove the marker and restart. Staff can use `/ccon` and `/ccoff` to change the live setting.

HTTP defaults to port `44779`. Set `OBERIN_CHARACTER_CREATION_PORT` to another port, or `0` to disable it. Set `OBERIN_CHARACTER_CREATION_BIND_ADDRESS` to a numeric IPv4 address. The default is now `127.0.0.1`. **Upgrading a networked server?** If your proxy runs on another machine, explicitly configure its reachable server interface and restrict access to the proxy. The previous all-interface address was `0.0.0.0`. An invalid address or bind failure prevents the service from starting.

A `/private/` path is not authentication. Keep operational endpoints behind a firewall and an authenticated proxy when needed. For remote account creation, place the loopback HTTP service behind a properly configured HTTPS proxy and protect credential-bearing traffic.

Gameplay uses TCP/UDP port `44777` by default. Binding account HTTP to loopback does not restrict gameplay. Check the actual listeners before opening firewall ports.

## Create the first administrator

Create an ordinary account, stop the server completely and back up its writable root. Use a dedicated account you control: this helper grants full **Developer/operator** privileges, which are more powerful than ordinary GM privileges.

Preview the change from the repository root:

```sh
python3 OberinGame/tools/bootstrap_admin.py --server-root /absolute/writable/server-root --name Aldor --dry-run
```

Apply it while the server is stopped:

```sh
python3 OberinGame/tools/bootstrap_admin.py --server-root /absolute/writable/server-root --name Aldor --server-stopped
```

Use the same root as `OBERIN_RUNTIME_SERVER_ROOT`, the exact character name, and the requested confirmation (`promote Aldor` in this example). `--server-stopped` is your acknowledgement; it does not detect a running server reliably. From a package use `tools/bootstrap_admin.py`; on Windows use `py -3` and quote the absolute Windows path.

The helper accepts current schema-2 accounts and saves an exact-original private backup in `Admin Backups/`. Run it as the account-file owner and restrict access to that directory, including Windows ACLs. Passwords, character class and guild ownership are preserved.

Restart with the same root, log in and use `/help`. See [GM commands](OberinGame/Documentation/GM_COMMANDS.md) for staff tools. Use `/ccoff` when new accounts are no longer needed.

## World data and backups

Keep the complete packaged resources with the executable. On first launch, the server copies missing seed files to its writable root and preserves existing files. A migration error stops startup; resolve the reported conflict or storage problem before retrying.

- `OBERIN_RUNTIME_SERVER_ROOT`: writable server world and accounts
- `OBERIN_RUNTIME_CLIENT_ROOT`: writable client state
- `OBERIN_RUNTIME_SERVER_SEED_ROOT`: optional read-only seed directory
- `OBERIN_RUNTIME_PATH_DEBUG=1`: log the selected paths

Use absolute roots outside package/build output, with a different root for each server. Never run two servers against one root. Without an override, the application uses the per-user `Oberin/Server` or `Oberin/Client` data location.

Before updates or imports, quit the server normally or interrupt its launching terminal, wait for it to exit, and back up the **entire** writable root. Never replace live state while the server is running. After restarting, check that characters, positions and possessions persist.

The seed includes [historical guild halls and saved containers](data/historical-world/README.md), but no player accounts. Existing files, including an empty `Halls Locations` index, are not overwritten. Merge history into an established world only after an offline comparison and backup. Preserved ownership does not give new characters access to historical possessions.

## Server identity

For a custom server identity and notification settings, set `OBERIN_SERVER_RUNTIME_CONFIG_PATH` to the absolute path of a private JSON file outside the application package. For local development, copy `OberinGame/server-runtime.local.example.json` to the Git-ignored `OberinGame/server-runtime.local.json` and use that path. Check the startup logs because a missing override falls back to the packaged `Oberin Config/Server Runtime Config.json`.

Use a matching client and server version, and test a new instance with a disposable character before inviting players.

## Protect player data

Restrict filesystem access to the writable root and backups. New accounts use Argon2id password hashes; legacy account files and old backups may contain plaintext passwords. Password hashing does not protect an unencrypted network connection. Use unique disposable passwords for testing, and arrange a security review before exposing a server to untrusted Internet clients.

Logs may contain player names, network addresses, actions and chat. Redact them before sharing. Never publish accounts, credentials or populated runtime directories. Back up and convert legacy accounts deliberately rather than copying them into a live world.
