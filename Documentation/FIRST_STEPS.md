# Your first session

Choose a **Client** from [GitHub Releases](https://github.com/MatthewFrench/Oberin-Classic/releases). Extract the whole folder and keep its contents together. Your fonts, sound, artwork and game files are included.

| System | Start the game |
| --- | --- |
| macOS 26 or later | Choose Apple silicon or Intel, then open `Oberin Client.app`. |
| Windows 11 x64 | Use Extract All, then open `Oberin Client.exe`. Leave the bundled runtime DLLs beside it. |
| Ubuntu 24.04-compatible x86-64 desktop | Run `./launch-oberin-client.sh` in the extracted folder. The optional desktop launcher uses Python 3. |

If you have no server address, download the matching **Server** too. Start its [local world launcher](../HOSTING.md#first-local-server) before opening the client. For installation prompts and signing status, check the notes on the specific release.

If macOS says **“Oberin Client” Not Opened**, see the [Mac security alert instructions](FAQ.md). The FAQ also explains where to find saved worlds and how to reopen character creation.

## Join a world

New local worlds accept character creation right away. You do not need to create a settings file or obtain a staff account.

1. Select your world on the login screen. **Local Server** is selected by default on a first run and connects to a server running on this computer. For a remote world or custom address, choose **Other** and enter the host supplied by its operator.
2. Click **Create a Character**. Enter your name, email and password, confirm it and choose your appearance.
3. Click **Choose class** and select a class. Keep the suggested skills or adjust them. **Reset** frees all ten points and **Suggested** restores the class defaults.
4. Choose **Create & play**. If creation succeeds but the connection fails, use your new name and password on the ordinary login screen.

The creator uses your login server. Only open **Advanced** if the operator gave you a separate account address. If the creator is offline, ask the operator whether registration is open. **Back to login** or Escape leaves the creation screen. A request already received by the server may have created the account, so try normal login after an uncertain response.

## Get your bearings

Open **View → Inventory** to inspect your starter gear and supplies. **View → Stats**, **Character**, **Map** and **Skills** show your character and surroundings. Move the windows where you prefer them. The menus display available keyboard shortcuts.

Use **Options → Sound** and **Music** to set their levels. Open **Options → Hotkeys** to inspect and adjust controls. See [Menus and controls](../OberinGame/Documentation/CLIENT_MENU_SYSTEM.md) for the available actions.

Press **Return**, type a greeting and press **Return** again to speak to nearby players. Press Return on an empty input line to leave chat mode. **View → Text Log** shows recent messages. A new character may initially be invisible to others until speaking or logging out and back in.

## Play with someone

Each simultaneous client needs a different account. Signing in with the same character replaces its previous connection. Multiple clients can share one computer and one local world.

To give an item, open **View → Inventory**, choose the item's **Give** button and click the recipient in the world. A normal click gives one item from a stack. The transfer happens immediately. Check both inventories before returning an item. **Action → Trade** opens a nearby custom NPC trader's service.

Hold **Option** on Mac or **Alt** on Windows/Linux and click a creature to target it for attack. Start near help and watch your health. A Cleric can type `/magery/cleric`, choose **Lesser Heal** in the **Use Skill** window, and click an injured player. The spell needs six mana and one Ginseng and can fizzle. Carry Bandages and use `/healing` to attempt bandaging an adjacent injured player.

## Leave and return

Use **File → Log Off** to return to login. Quit the application normally when finished. Rejoin the same world with the same account to continue your character. A different server runs its own world and accounts.

If something goes wrong, record what you clicked, what you expected and what happened. Include the package name or revision, OS and any compatibility layer in a [bug report](../CONTRIBUTING.md#reporting-problems). Ask the world's operator for account recovery or help with its rules.
