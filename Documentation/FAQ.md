# Oberin Classic FAQ

## Why does my Mac say “Oberin Client” Not Opened?

Starting with **v0.1.26**, the official Mac client and server apps are signed with Developer ID and notarized by Apple. Extract the complete download from the [release page](https://github.com/MatthewFrench/Oberin-Classic/releases/latest) before opening an app. macOS can still ask you to confirm opening a downloaded application.

Older releases and unsigned previews may show the verification alert below. **Start Local World.command** is a separate shell script and may need its own approval, even when the server app is notarized. Check which file the alert names.

<img src="images/macos-not-opened.png" width="320" alt="macOS says it could not verify Oberin Client is free of malware and offers Move to Trash or Done.">

Only proceed if you recognize the file, downloaded it from the release page and trust that build. For an older app, download the current notarized release first.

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

## Why does Start Local World.cmd close or stop during startup on Windows?

**Blank window and exit code `-1073740791` on v0.1.26 or v0.1.27?** We reproduced two Windows networking startup failures with that symptom. Use a matching client and server from v0.1.28 or later. Extract each into a fresh folder. Your saved world stays in place.

Starting with **v0.1.26**, the launcher checks for essential package files, saves server output and keeps early exits or errors visible.

1. Quit any other **Oberin Server** running on this computer.
2. Download the Windows **Server** ZIP from the [release page](https://github.com/MatthewFrench/Oberin-Classic/releases). Right-click the ZIP and choose **Extract All**. Open the extracted **Oberin Server** folder. Keep its executable, DLLs, resources and subfolders together.
3. Open **Start Local World.cmd** from that folder. Leave the console open while playing. If it reports a missing file, extract the complete ZIP again. The Release package already includes the Visual C++ runtime.
4. If the server stops, note the displayed error and exit code. Paste `%LOCALAPPDATA%\Oberin\Local World startup.log` into File Explorer's address bar and open the file with Notepad. Copy the relevant lines before trying again, because the next launch replaces this log.

The world lives in `%LOCALAPPDATA%\Oberin\Local World`. If startup got far enough, it also writes `%LOCALAPPDATA%\Oberin\Local World\Oberin Logs\Oberin Error Log`. Keep that world folder when updating or re-extracting the application.

When [reporting a problem](../CONTRIBUTING.md#reporting-problems), include your Windows version, the downloaded ZIP's filename, the exit code and the last 20–30 lines around the error. Check those lines first and remove passwords, account details, player names, chat, IP addresses and personal folder names. Send only the relevant excerpt. Keep the world and Accounts folders private.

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
