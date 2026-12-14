# [<img src="OberinGame/assets/icons/linux/oberin-client.png" alt="Download the latest release" width="48" height="48" align="absmiddle" hspace="5">](https://github.com/MatthewFrench/Oberin-Classic/releases/latest)Oberin Classic

**A classic online fantasy world, built together.**

Oberin is an online fantasy role-playing game created by David M. Bourg and Glenn Seemann. Choose a Fighter, Ranger, Rogue, Wizard, Cleric or Druid, explore the world, battle creatures, craft items and trade with other players.

[Play](Documentation/FIRST_STEPS.md) · [Community servers](#community-servers) · [FAQ](Documentation/FAQ.md) · [Build](BUILDING.md) · [Host a server](HOSTING.md) · [Contribute](CONTRIBUTING.md)

[oberin.io](https://oberin.io/) · [oberin.org](https://oberin.org/) · [oberin.net](https://oberin.net/) · [Join the Oberin Discord](https://discord.gg/JhkeSwHfcT)

![A Ranger exploring Oberin Classic](Documentation/images/oberin-native-linux-gameplay.jpg)

*The native Linux client connected to a local world.* [Capture details](Documentation/images/README.md).

This repository includes the native client, server and game resources. Build your own local world, play with friends, and help keep Oberin alive.

## Play without building

Open the [latest release](https://github.com/MatthewFrench/Oberin-Classic/releases/latest) and choose the **Client** for Apple silicon Mac, Intel Mac, Windows x64 or Linux x86-64. Extract the whole folder. Game data, graphics, sound and fonts are included.

**Signed and notarized for Mac.** Starting with v0.1.26, the official Mac client and server apps are signed with Developer ID and notarized by Apple. See the [FAQ](Documentation/FAQ.md) if you get a launch alert.

- **Join a remote world.** Start the client, select **Other** and enter the address from your host.
- **Play locally.** Also download the matching **Server** and use its [local world launcher](HOSTING.md#first-local-server). Leave **Local Server** selected in the client, then click **Create a Character**.

See [Your first session](Documentation/FIRST_STEPS.md) for controls and account setup. The [release workflow](.github/CI.md) describes how packages are built and checked.

## Community servers

Looking for people to play with? Check [GitHub Discussions](https://github.com/MatthewFrench/Oberin-Classic/discussions) or the [Oberin Discord](https://discord.gg/JhkeSwHfcT). In the client, choose **Other** and enter the host’s game address.

**Hosting an Oberin Classic world?** [Open an issue](https://github.com/MatthewFrench/Oberin-Classic/issues/new?template=community_server.yml), [start a discussion](https://github.com/MatthewFrench/Oberin-Classic/discussions/new?category=show-and-tell), or reach out on [Discord](https://discord.gg/JhkeSwHfcT). Share your server name, public game address, supported version, and how players can get an account. I’ll list your server here and on Discord so players can find it and join.

If your world is invite-only, share a public contact method instead of the address. The [hosting guide](HOSTING.md) covers local play, private networks, port forwarding, and hosted servers.

## Get started

### 1. Install the tools for development

You need Git, CMake 3.25+, Ninja, a C++20 compiler, Python 3.12+ and [just 1.33+](https://just.systems/man/en/packages.html). Follow the [platform setup instructions](BUILDING.md#prerequisites) for Linux, macOS or Windows. The first build downloads dependencies.

Development focuses on Apple silicon Macs, Windows 11 x64 and modern Linux x86-64. Our local validation uses one Apple silicon Mac with concurrent Mac, Windows x64 under Wine and Linux x86-64 in Docker clients. Intel Mac builds have also run under Rosetta. See [platform scope](BUILDING.md#platform-scope) and [multiplayer testing](OberinGame/tests/multiplayer/README.md) to repeat the checks.

### 2. Build

If you downloaded the source archive, extract it, open a terminal in the extracted directory, and run `just build`. For a Git checkout, use

```sh
git clone https://github.com/MatthewFrench/Oberin-Classic.git
cd Oberin-Classic
just build
```

This builds and packages the Debug client and server under `dist/debug/<platform>-<architecture>/`. Keep each application folder intact. Use `just release` for Release packages, or follow the [commands without just](BUILDING.md#without-just).

### 3. Start a local world

For a session on one computer, set `OBERIN_OPENPLAY_LOOPBACK_ONLY=1` in both terminals before starting either program. In macOS and Linux shells, run `export OBERIN_OPENPLAY_LOOPBACK_ONLY=1`. In PowerShell, run `$env:OBERIN_OPENPLAY_LOOPBACK_ONLY = "1"`.

```sh
just server
```

Leave that terminal running. On a machine without a display, use `just server-headless`. The development world lives in your per-user `Oberin/Dev Server` data directory, outside the checkout. Account creation is enabled when this directory is first created.

Without that setting, `just server` binds the account service to loopback and gameplay listens on TCP/UDP port `44777` on all interfaces. Use a trusted private network, a firewall and disposable passwords. See [Hosting](HOSTING.md) for persistent worlds, backups and remote connections.

### 4. Create a character and play

In a second terminal at the repository root:

```sh
just client
```

1. Leave **Local Server** selected on the login screen. It is the default for a first run and connects to the server on this computer.
2. Click **Create a Character**. Enter your details and choose your appearance.
3. Click **Choose class** and select a class. Its ten starting skill points are already assigned. You can adjust them or use **Suggested** to restore the defaults.
4. Click **Create & play** to enter the world.

![Oberin character creation: class and starting skills](Documentation/images/oberin-native-character-creator.png)

Your new character starts with an equipped robe, tools, food, potions and reagents. Open **View → Inventory** to see your supplies. Continue with [your first session](Documentation/FIRST_STEPS.md) for chat, items, combat and healing, or [character creation](HOSTING.md#create-a-character-in-the-client) for account setup.

## Contribute

Bug fixes, gameplay improvements, artwork and clearer instructions are welcome. Start with a small change you can try in your local world, run `just test`, and describe what you changed and tested in your pull request. Read [Contributing](CONTRIBUTING.md) for details.

## Game guides and history

- [Menus and controls](OberinGame/Documentation/CLIENT_MENU_SYSTEM.md)
- [Calendar and moon cycles](OberinGame/Documentation/CALENDAR_SYSTEM.md)
- [GM commands](OberinGame/Documentation/GM_COMMANDS.md)
- [Original guild halls and saved containers](data/historical-world/README.md)
- [Classic Mac OS / CodeWarrior guide](Documentation/legacy/CLASSIC_MAC_BUILDING.md) and [preservation archive](legacy/macos9/README.md)

## Licensing and attribution

- **Oberin code** is available under [AGPL-3.0](LICENSE), including commercial code use under its terms. Third-party code retains its own licenses. See [OpenPlay source and changes](OberinGame/lib/openplay/MODIFICATIONS.md).
- **Project-owned game assets:** [noncommercial Oberin community use](ASSETS_LICENSE.md)
- **Names and marks:** [Oberin Trademark Policy](TRADEMARKS.md)

Noncommercial community servers, packages, forks and asset improvements are welcome under the asset terms. Commercial asset reuse, standalone asset packs and reuse in unrelated projects require separate rights-holder permission. Bundled dependencies and third-party assets retain their own licenses and attribution. Keep the applicable notices when sharing the project.

---

Released in partnership with Oberin on the web
