# Oberin Classic FAQ

## Why does my Mac say “Oberin Client” Not Opened?

Some preview builds have a local signature but have not been notarized by Apple. macOS may show this alert the first time you open the client, the server or its local launcher.

<img src="images/macos-not-opened.png" width="320" alt="macOS says it could not verify Oberin Client is free of malware and offers Move to Trash or Done.">

Only proceed if you recognize the file, downloaded it from the [Oberin Classic release page](https://github.com/MatthewFrench/Oberin-Classic/releases) and trust that build. If you're unsure, stop and wait for a notarized build.

1. Click **Done** to dismiss the alert. **Move to Trash** removes the app.
2. Open the **Apple menu → System Settings → Privacy & Security**.
3. Scroll down to **Security**. Find the message naming the file you just tried to open.
4. Click **Open Anyway** next to that message. Authenticate with Touch ID or your Mac login password if prompted, then confirm **Open** or **Open Anyway**.
5. If the app does not start, open it again in Finder. macOS remembers the exception for that app. If a different component is blocked, check its name and source separately.

**No Open Anyway button?** Try opening the extracted app once more, click **Done**, then return to Privacy & Security. The button normally appears for about an hour after the blocked attempt. On a managed Mac, your administrator may restrict this option.

**Stop if the warning is different.** If macOS says the file is damaged, contains malware or will damage your computer, do not override the warning. Discard the download and report the exact message to the maintainer. Leave your system-wide security settings enabled.

See Apple’s [guide to opening a specific app](https://support.apple.com/guide/mac-help/open-a-mac-app-from-an-unknown-developer-mh40616/mac) and [explanation of Mac security alerts](https://support.apple.com/en-us/102445).

## Why does my Mac say “The application can’t be opened” after an update?

Quit the earlier client completely before opening the new one. If the earlier app is still running when you replace it in Downloads, macOS can report that the old location is busy. Extract the new download into a fresh folder and try again. If a separate verification alert appears, follow the instructions above only for a build you trust. Your saved worlds and preferences can stay in place.

## Which server should I choose?

**Local Server** is selected by default on a first run. Start the matching server on this computer before connecting. You do not need to type an address for a normal local world.

To join a remote world or use a custom connection address, choose **Other** and enter the host supplied by the operator. The character creator follows the selected server. Use **Advanced** only if the operator gave you a separate account-service address.

## Why is Character Creator off after a new download?

Installing a new copy keeps existing worlds. A new world accepts registration automatically. An existing world with registration disabled stays closed, and players who already have characters can still sign in.

- **Joining someone else’s world?** Ask the operator whether registration is open.
- **Starting your own local world?** Quit any running server. Use **Start Local World.command** on Mac, **Start Local World.cmd** on Windows or **start-local-world.sh** on Linux. Use the same launcher each time and select **Local Server** in the client.
- **Reopening registration on a world you run?** Use `/ccon` with a staff account. Without one, stop the server, back up the world and create a plain text file named exactly `CC Status` containing `On` in the server files folder. Check that there is no `.txt` extension. Restart the same world. To close registration, use `/ccoff` or remove that file while the server is stopped.

## Where are my server files?

The server stores accounts, settings, guild halls and containers in a writable folder outside the downloaded app. In builds with a **Server files & settings** panel, use **Show in Finder** or **Open folder** to see the active world. To back it up, stop the server and copy the whole folder.

On a Mac, choose **Go → Go to Folder** in Finder (Shift-Command-G) and paste the appropriate path.

| How you started the server | Default folder on Mac |
| --- | --- |
| Opened Oberin Server.app directly | `~/Library/Application Support/Oberin/Server` |
| Used Start Local World.command | `~/Library/Application Support/Oberin/Local World` |
| Ran the development command `just server` | `~/Library/Application Support/Oberin/Dev Server` |

These are separate worlds. If your character is missing, check how you started the server before creating another account. See [Hosting](../HOSTING.md) for custom locations, other platforms and backups.

[Your first session](FIRST_STEPS.md) · [Report a problem](../CONTRIBUTING.md#reporting-problems)
