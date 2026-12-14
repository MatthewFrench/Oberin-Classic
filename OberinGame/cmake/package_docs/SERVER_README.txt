Oberin server
=============

Keep this entire folder together, including resources, libraries, tools and
Legal. Store live accounts and world state in a separate writable directory.
Start on a trusted private network with a firewall and disposable passwords.

Quick start on one computer
---------------------------
Keep the whole folder together. Start the local server using the launcher
beside this file. It creates a private world for your user on first launch,
enables character creation for that new world and accepts local connections only.

  macOS 26 or later    Open Start Local World.command
  Windows 11 x64       Open Start Local World.cmd
  Ubuntu 24.04 x64     Run ./start-local-world.sh in a terminal

Leave the server running. Open the matching client, leave Local Server
selected and click Create a Character. To return later, use the same launcher
and log in with your existing character. Quit the server normally to save.
The server window shows where your files and settings are saved. Click Show
in Finder on Mac or Open folder on Windows and Linux to see the active world.
On Mac the launcher uses ~/Library/Application Support/Oberin/Local World.
Opening the app directly uses ~/Library/Application Support/Oberin/Server.

Windows startup troubleshooting
--------------------------------
Use Extract All on the Windows Server ZIP before opening Start Local World.cmd.
Keep Oberin Server.exe, every DLL, resources and subfolders together. Quit any
other Oberin Server first. Leave the launcher's console open while playing.

If v0.1.26 or v0.1.27 stopped with a blank window and exit code -1073740791,
update both the client and server to v0.1.28 or later. Extract each into a new
folder to avoid reusing an old networking module.

Starting with v0.1.26, the launcher reports missing package files and keeps
early exits or errors visible. Note its error and exit code. Paste this path
into File Explorer's address bar and open the log with Notepad.

  %LOCALAPPDATA%\Oberin\Local World startup.log

The next launch replaces the startup log, so copy the relevant lines first.
If startup reached application logging, another log may be available here.

  %LOCALAPPDATA%\Oberin\Local World\Oberin Logs\Oberin Error Log

Worlds and accounts are in %LOCALAPPDATA%\Oberin\Local World. Keep that folder
when replacing or re-extracting the application. Release downloads already
include the Visual C++ runtime.

To report a failure, include your Windows version, ZIP filename, exit code and
the last 20-30 lines around the error. Remove passwords, account details,
player names, chat, IP addresses and personal folder names from that excerpt.
Do not upload the whole world or Accounts folder.

Mac launch alert
----------------
Official Mac releases since v0.1.26 are signed with Developer ID and notarized.
Extract the complete download before opening them. A normal first-open
confirmation can still appear for a downloaded app. Start Local World.command
is a separate shell script and may need its own approval. Check the filename
in any alert. For an older unsigned app, get the current release first.

If macOS cannot verify the file and you trust your download from the official
release page, click Done. Open Apple menu > System Settings > Privacy & Security.
Scroll to Security, find that file, click Open Anyway and confirm. The option
normally appears for about an hour after the blocked attempt. Do not override
a warning about damage or detected malware. See the illustrated FAQ at
https://github.com/MatthewFrench/Oberin-Classic/blob/main/Documentation/FAQ.md

1. Advanced setup with a different world directory
--------------------------------------------------
Open a terminal in this folder and choose an absolute state directory outside
the package. Set the same variables on every launch.

Linux:
  export OBERIN_RUNTIME_SERVER_ROOT="$HOME/.local/share/oberin-private-server"
  export OBERIN_CHARACTER_CREATION_BIND_ADDRESS=127.0.0.1
  ./launch-oberin-server.sh

For a Linux server without a display, replace the last line with:
  SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./launch-oberin-server.sh

macOS Terminal:
  export OBERIN_RUNTIME_SERVER_ROOT="$HOME/Library/Application Support/Oberin/Private Server"
  export OBERIN_CHARACTER_CREATION_BIND_ADDRESS=127.0.0.1
  "./Oberin Server.app/Contents/MacOS/Oberin Server"

Windows PowerShell:
  $env:OBERIN_RUNTIME_SERVER_ROOT = "$env:LOCALAPPDATA\Oberin\Private Server"
  $env:OBERIN_CHARACTER_CREATION_BIND_ADDRESS = "127.0.0.1"
  & ".\Oberin Server.exe"

Windows Release downloads bundle the Visual C++ runtime beside the executable.
Keep every DLL in place. Local builds may require a separate runtime install;
Windows Runtime.txt in this folder identifies which kind of package you have.
Debug downloads require the matching Visual Studio debug runtime.

Check startup errors and confirm that the writable root contains the world
files. A new world includes historical guild halls and containers, but no
player accounts. Existing files are preserved.

Linux's .desktop launcher requires Python 3.8+. A desktop launch does not
inherit variables from a separate terminal; use the terminal commands above
for a configured server.

2. Create a character
---------------------
Character creation is on by default in a new world. You can create your
first character as soon as the server starts. An existing world's settings
are preserved. Check http://127.0.0.1:44779/character-creator/status if needed.

Start the matching client and select Local Server for this computer.
For a remote world or custom address, choose Other and enter its host.
Click Create a Character, enter your details, choose a class and
appearance, allocate ten skill points, then click Create & play.

For terminal setup instead, run from a second terminal in this folder:
  python3 tools/create_account.py --name Aldor --class Fighter --sex Male

Replace Aldor with your character name. The helper prompts for email and a
hidden, confirmed password. It requires Python 3.8+; on Windows use py -3.
Use --help for options. If the result is uncertain, try normal login before
submitting again because the account may already exist.

3. Create an administrator
--------------------------
Stop the server and back up its entire writable root. Use a dedicated account
you control: promotion grants full Developer/operator privileges.

Preview the change:
  python3 tools/bootstrap_admin.py --server-root "/absolute/writable/server-root" --name Aldor --dry-run

Apply while the server is stopped:
  python3 tools/bootstrap_admin.py --server-root "/absolute/writable/server-root" --name Aldor --server-stopped

Use the exact character name and the same root as OBERIN_RUNTIME_SERVER_ROOT.
On Windows, use py -3 and quote your absolute Windows path. Type the requested
confirmation, such as promote Aldor. The flag acknowledges that you stopped
the server; it does not detect or stop a running server for you.

The helper accepts current schema-2 accounts and makes an exact-original
backup in Admin Backups. Passwords, class and guild ownership are preserved.
Run it as the account-file owner and restrict access to the root and backups,
including Windows ACLs.

Restart with the same root and log in. /help lists staff commands. /ccoff
disables account creation; /ccon enables it. Without staff access, stop the
server, remove CC Status from the writable world directory and restart
to disable creation. To enable it again while stopped, create CC Status
with the contents On and no .txt extension. The marker's presence enables
creation, so writing Off to it does not disable creation.

Operate safely
--------------
- Quit normally or interrupt the launching terminal, then wait for the server
  to exit before editing or restoring state. Never run two servers on one root.
- Back up the entire root before updates or imports, and check persistence
  after restart before inviting players.
- Gameplay uses TCP/UDP 44777. Account HTTP defaults to 44779. Binding HTTP to
  loopback does not restrict the gameplay listener.
- OBERIN_CHARACTER_CREATION_PORT changes the HTTP port; 0 disables it.
  OBERIN_CHARACTER_CREATION_BIND_ADDRESS accepts numeric IPv4 and defaults to
  127.0.0.1 on this computer. If you previously relied on a network listener,
  configure its address explicitly. Use a protected HTTPS service for remote
  account creation.
- HTTP has no built-in TLS or status-route authentication. /private/health is
  not private because of its name. Protect remote traffic with a firewall and
  an appropriately authenticated HTTPS proxy. Password hashing is not encryption.
- Restrict filesystem access. Old account files and backups may contain
  plaintext passwords. Logs can contain player names, addresses and chat.
- Keep accounts, credentials and logs out of shared packages and bug reports.
  Obtain a security review before exposing the server to untrusted clients.

For configuration, backups and world migration, see
https://github.com/MatthewFrench/Oberin-Classic/blob/main/HOSTING.md
Licenses and third-party attribution are included in Legal/.

For source and releases, visit https://github.com/MatthewFrench/Oberin-Classic
