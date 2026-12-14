# Host an Oberin server

Build or extract matching native client/server packages using [Building](BUILDING.md). Start with a local world, then choose how other players will reach it.

Oberin Classic uses a legacy, unencrypted gameplay protocol. Use passwords unique to this game, keep backups and limit who can reach the host. A private VPN can protect traffic between invited players. HTTPS for character creation protects registration traffic only.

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

## Let other players connect

The native game uses IPv4. In the client's **Other** field, enter a hostname or IPv4 address, optionally followed by a gameplay port, such as `192.168.1.50:44777`. Leave out `http://`, `https://` and URL paths. **Local Server** always means the player's own computer.

| Service | Default listener | What to allow |
| --- | --- | --- |
| Gameplay | TCP and UDP 44777 | Both protocols to the hosting computer |
| Account creation | HTTP on 127.0.0.1 TCP 44779 | Keep local, or use the HTTPS proxy below |
| Optional public account proxy | HTTPS TCP 443 | TCP 443, plus TCP 80 for Caddy's default certificate setup and redirect |

### On the same LAN

1. Find the hosting computer's LAN IPv4 address in its network settings, for example `192.168.1.50`. Reserving it in the router's DHCP settings keeps it stable.
2. Stop the local server. Use the [custom launch commands](#development-and-custom-worlds) below, with `OBERIN_OPENPLAY_LOOPBACK_ONLY=0` and the intended world directory. The **Start Local World** launchers force local-only access and discard network overrides.
3. Allow the server application, or TCP and UDP 44777, through the host firewall for your LAN. Keep the firewall enabled. Router port forwarding is unnecessary for players on that LAN.
4. Create accounts using one of the [registration options](#registration-for-remote-players). Players then choose **Other**, enter the host's LAN address and sign in. Test login and movement from a second computer before inviting more players.

If the two computers cannot communicate, check that they are on the same network and that guest Wi-Fi or client isolation is not separating them.

### Traditional router port forwarding

First get LAN play working. The host needs a reachable public IPv4 address and control of the router that receives Internet traffic.

1. Reserve the host's LAN address, such as `192.168.1.50`.
2. In the router's **Port Forwarding**, **NAT Forwarding** or **Virtual Server** settings, forward external **44777 TCP** to `192.168.1.50` port **44777 TCP**. Add the same rule for **UDP**, or choose **TCP/UDP** if the router combines them. The [TP-Link setup guide](https://www.tp-link.com/us/support/faq/1379/) shows common names for these controls.
3. Allow those ports through the host firewall. Leave raw account HTTP port **44779** closed to the Internet. Choose an account-creation method below.
4. Give players the router's public IPv4 address or a DNS hostname pointing to it. Players choose **Other** and enter that address. A dynamic DNS name can keep the address usable if the ISP changes it.
5. Test from outside the LAN, such as another home connection. Inside your own LAN, continue using the host's LAN address if the router cannot route its public address back inside. Confirm login, movement and reconnecting with an actual client; a TCP port check alone does not test UDP gameplay.

You can change the gameplay port with `OBERIN_SERVER_TCP_PORT`. It changes both TCP and UDP despite the variable's name. Keep the internal and external port numbers the same, and include `:port` in the address supplied to players.

### Double NAT or carrier-grade NAT

If forwarding works on the LAN but nobody can reach the public address, compare your router's WAN address with the public address reported by your ISP. A private WAN address, an address in `100.64.0.0/10`, or a mismatch can indicate another NAT layer. See the [router troubleshooting guide](https://www.tp-link.com/uk/support/faq/785/).

- **Two routers you control** need a forwarding rule at each layer, from the outer router to the inner router and then to the host. Alternatively, use your ISP/router instructions to put one router in bridge or access-point mode.
- **ISP-managed CGNAT** cannot be fixed by a rule on your own router. Ask the ISP for a public IPv4 address, use a hosted VM, or use a private VPN with your players.

Oberin Classic does not automatically configure a router or provide a built-in relay. Opening additional random ports will not resolve an upstream NAT layer.

### A hosted VM

1. Choose a supported OS and architecture from [the downloads](https://github.com/MatthewFrench/Oberin-Classic/releases). The Linux package targets an Ubuntu 24.04-compatible x86-64 environment and needs the desktop/system libraries described in [Building](BUILDING.md#prerequisites), even when run headlessly.
2. Extract the full server folder and choose a persistent writable world directory. Use the custom launch commands below, with the Linux headless command if the VM has no display. Run under a dedicated ordinary user and back up the world outside the VM.
3. Allow TCP and UDP 44777 in both the provider's firewall/security group and the operating-system firewall. Limit SSH or other administration to your own access. Provider rules are separate from the host firewall; [AWS's security-group guide](https://docs.aws.amazon.com/AWSEC2/latest/UserGuide/security-group-rules-reference.html) illustrates that distinction.
4. Give players the VM's public IPv4 address or DNS name and arrange registration below. If using Caddy, also allow its TCP 80 and 443 listeners. Keep 44779 local.
5. Confirm the server survives your terminal disconnect using your OS's service manager, with the same working directory and environment variables. Test reconnecting and saved-world recovery before listing the server.

### A private VPN

1. Install and authorize the host and invited players on the same private VPN, such as Tailscale. Such tools can connect through NAT without traditional game-port forwarding, subject to their [network requirements](https://tailscale.com/docs/reference/faq/firewall-ports).
2. Launch Oberin with `OBERIN_OPENPLAY_LOOPBACK_ONLY=0`. Allow the invited VPN peers to reach TCP and UDP 44777 through the VPN access policy and host firewall. Restrict the host firewall's gameplay rules to the VPN interface or address range.
3. Players choose **Other** and use the host's VPN IPv4 address. Clear any client-side `OBERIN_OPENPLAY_LOOPBACK_ONLY` override too. Use one of the registration methods below, since the creator still requires HTTPS for a VPN IP.

Use an IPv4 route. The native transport does not support general IPv6-only servers or HTTP proxy/relay addresses.

Once others can connect and you are ready to welcome players, add your world to the [community servers list](README.md#community-servers).

## Development and custom worlds

For development, run `just server` from the repository root, or `just server-headless` without a display. It keeps the world outside the checkout, binds account HTTP to loopback and enables account creation for a new world. See [Build and run](BUILDING.md#build-and-run) for the state-directory defaults.

For custom hosting, keep the whole **Oberin Server** folder and launch the executable directly from a terminal in that folder with an explicit writable root. The examples create a separate **Private Server** world. To host your existing local world, substitute its directory from the table above. The local world launcher deliberately ignores custom network and world overrides.

### Linux

```sh
export OBERIN_RUNTIME_SERVER_ROOT="$HOME/.local/share/oberin-private-server"
export OBERIN_OPENPLAY_LOOPBACK_ONLY=0
export OBERIN_SERVER_TCP_PORT=44777
export OBERIN_CHARACTER_CREATION_BIND_ADDRESS=127.0.0.1
export OBERIN_CHARACTER_CREATION_PORT=44779
./launch-oberin-server.sh
```

For a headless server, replace the last line with:

```sh
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./launch-oberin-server.sh
```

### macOS

```sh
export OBERIN_RUNTIME_SERVER_ROOT="$HOME/Library/Application Support/Oberin/Private Server"
export OBERIN_OPENPLAY_LOOPBACK_ONLY=0
export OBERIN_SERVER_TCP_PORT=44777
export OBERIN_CHARACTER_CREATION_BIND_ADDRESS=127.0.0.1
export OBERIN_CHARACTER_CREATION_PORT=44779
"./Oberin Server.app/Contents/MacOS/Oberin Server"
```

### Windows PowerShell

```powershell
$env:OBERIN_RUNTIME_SERVER_ROOT = "$env:LOCALAPPDATA\Oberin\Private Server"
$env:OBERIN_OPENPLAY_LOOPBACK_ONLY = "0"
$env:OBERIN_SERVER_TCP_PORT = "44777"
$env:OBERIN_CHARACTER_CREATION_BIND_ADDRESS = "127.0.0.1"
$env:OBERIN_CHARACTER_CREATION_PORT = "44779"
& ".\Oberin Server.exe"
```

Set the same variables on every launch. A double-clicked application does not inherit settings from a separate terminal. For local-only gameplay, set `OBERIN_OPENPLAY_LOOPBACK_ONLY=1` for both the server and client before launching them. Use `0` or unset the variable for network play; any other nonempty value, including `false`, restricts it to loopback. See [Building](BUILDING.md#prerequisites) for tested platforms.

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

## Registration for remote players

Existing characters can log in over the gameplay connection without exposing the account service. The native creator permits plaintext HTTP only on loopback. That restriction also applies to LAN and VPN addresses. Choose one of these approaches.

### Create accounts on the host

Use the matching client on the server computer, select **Local Server**, and create the characters there, or use the terminal helper above. Give each player their account details privately and use a password they do not use elsewhere. You can close registration afterward with `/ccoff` while existing players continue to log in.

### Use an existing SSH connection for registration

For players who already have authorized SSH access to the host, forward a local port to its loopback account service.

```sh
ssh -N -L 127.0.0.1:44780:127.0.0.1:44779 user@server.example.com
```

Keep that connection open. In the client's character creator, open **Advanced** and enter `http://127.0.0.1:44780`. Keep the login screen's gameplay address set to the actual server. This tunnel carries account requests only. The [OpenSSH manual](https://man.openbsd.org/ssh#L) explains local TCP forwarding.

### Offer public HTTPS registration with Caddy

This example runs Caddy and Oberin on the same host. It exposes only the character-creation endpoints. Other requests, including `/private/health` and `/status`, return 404.

1. Obtain a hostname you control, such as `accounts.example.com`, and point its DNS record to the host's public address. If gameplay uses the same hostname, it must resolve to a usable IPv4 address too.
2. Keep `OBERIN_CHARACTER_CREATION_BIND_ADDRESS=127.0.0.1` and `OBERIN_CHARACTER_CREATION_PORT=44779`. Check `http://127.0.0.1:44779/character-creator/status` on the host and confirm registration is enabled.
3. [Install Caddy](https://caddyserver.com/docs/install) and save the following as its Caddyfile, replacing the hostname. For Caddy's default automatic certificate setup, allow TCP 80 and 443 to Caddy through the router or cloud firewall and host firewall. Keep its certificate storage persistent and writable. See [automatic HTTPS requirements](https://caddyserver.com/docs/automatic-https).

```caddyfile
accounts.example.com {
	@read_registration {
		method GET
		path /character-creator/options /character-creator/status
	}
	@create_character {
		method PUT
		path /create
	}

	handle @read_registration {
		reverse_proxy 127.0.0.1:44779
	}
	handle @create_character {
		reverse_proxy 127.0.0.1:44779
	}
	handle {
		respond 404
	}
}
```

Caddy's [method and exact-path matchers](https://caddyserver.com/docs/caddyfile/matchers) narrow the allowed requests. Its [exclusive handle blocks](https://caddyserver.com/docs/caddyfile/directives/handle) send everything else to the fallback. Keep the original paths when proxying; adding a prefix would not match the game service.

4. Run `caddy validate --config /path/to/Caddyfile --adapter caddyfile`, then start or reload your Caddy service using its installation instructions. From another connection, check that `https://accounts.example.com/character-creator/options` returns options and `https://accounts.example.com/private/health` returns 404.
5. Give players `https://accounts.example.com` for **Advanced** in the character creator. The client requires a trusted certificate matching the hostname and does not follow redirects. If your account service uses the same hostname as gameplay on HTTPS port 443, the creator finds it automatically. A gameplay `:port` does not change the HTTPS port.

Do not forward raw 44779, expose Caddy's administration endpoint, or proxy all paths to Oberin. Keep access to the host and saved accounts restricted. Closing registration with `/ccoff` stops account creation even while Caddy remains available. HTTPS here does not encrypt the separate gameplay connection.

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

Use absolute roots outside package/build output, with a different root for each server. Never run two servers against one root. Without an override, the application uses the per-user `Oberin/Server` or `Oberin/Client` data location. On Windows, a direct launch uses `%APPDATA%\Oberin\Server`, which is separate from the local launcher's `%LOCALAPPDATA%\Oberin\Local World`. Set the root explicitly when moving an existing local world to LAN or Internet hosting.

Before updates or imports, quit the server normally or interrupt its launching terminal, wait for it to exit, and back up the **entire** writable root. Never replace live state while the server is running. After restarting, check that characters, positions and possessions persist.

The seed includes [historical guild halls and saved containers](data/historical-world/README.md), but no player accounts. Existing files, including an empty `Halls Locations` index, are not overwritten. Merge history into an established world only after an offline comparison and backup. Preserved ownership does not give new characters access to historical possessions.

## Server identity

For a custom server identity and notification settings, set `OBERIN_SERVER_RUNTIME_CONFIG_PATH` to the absolute path of a private JSON file outside the application package. For local development, copy `OberinGame/server-runtime.local.example.json` to the Git-ignored `OberinGame/server-runtime.local.json` and use that path. Check the startup logs because a missing override falls back to the packaged `Oberin Config/Server Runtime Config.json`.

Use a matching client and server version, and test a new instance with a disposable character before inviting players.

## Protect player data

Restrict filesystem access to the writable root and backups. New accounts use Argon2id password hashes; legacy account files and old backups may contain plaintext passwords. Password hashing does not protect the legacy unencrypted gameplay connection. Use passwords unique to Oberin, keep the host patched and prefer a private encrypted VPN for invited groups. Public hosts should tell players about the protocol's limitations, restrict administration and maintain offline backups.

Logs may contain player names, network addresses, actions and chat. Redact them before sharing. Never publish accounts, credentials or populated runtime directories. Back up and convert legacy accounts deliberately rather than copying them into a live world.
