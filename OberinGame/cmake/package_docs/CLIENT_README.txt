Oberin client
=============

Keep this entire folder together, including resources, libraries and Legal.
Fonts, graphics and audio are included. No development tools are required.
To play on your own computer, also download the matching server and use
its local world launcher. Then leave Local Server selected in this client.

Start the client
----------------
Linux: open Launch Oberin Client.desktop (requires Python 3.8+), or run
./launch-oberin-client.sh from a terminal in this directory. Your desktop may
ask you to allow the .desktop launcher. A graphical session is required.
macOS 26 or later: open Oberin Client.app.
Windows: open Oberin Client.exe.
Windows Release downloads bundle the Visual C++ runtime beside the executable.
Keep every DLL in place. Local builds may require a separate runtime install;
Windows Runtime.txt in this folder identifies which kind of package you have.
Debug downloads are for developers with the matching Visual Studio debug runtime.

Mac launch alert
----------------
If macOS cannot verify this app and you trust your download from the official
release page, click Done. Open Apple menu > System Settings > Privacy & Security.
Scroll to Security, find this app, click Open Anyway and confirm. The option
normally appears for about an hour after the blocked attempt. Do not override
a warning about damage or detected malware. See the illustrated FAQ at
https://github.com/MatthewFrench/Oberin-Classic/blob/main/Documentation/FAQ.md

Connect and play
----------------
Local Server is selected by default on a first run. Start the server on this
computer before connecting. For a remote world or a custom address, choose
Other and enter the host supplied by its operator. Gameplay uses TCP port
44777 by default. Use matching client and server versions.

Click Create a Character, fill in your details and choose an appearance.
Click Choose class and pick your class. Keep the suggested skills or adjust
them, then click Create & play.

The creator uses your login server. Registration must be open. Use Advanced
only if your host gave you a separate HTTPS address or a different local
account port. The default local account port is 44779.

If creation succeeds but connecting fails, use normal login. A submitted
request may create an account even if you cancel or lose the response.

Use unique disposable passwords when testing a private server. Password
hashing on the server does not encrypt network traffic.

Settings and support
--------------------
Writable state normally uses your per-user Oberin/Client data directory.
Set OBERIN_RUNTIME_CLIENT_ROOT to an absolute directory when launching from a
terminal to choose another location. Keep mutable data outside this package.

For a bug report, include your platform, architecture, version, reproduction
steps and redacted startup logs. Never share passwords or player account files.
The source repository's BUILDING.md and CONTRIBUTING.md cover development.

Licenses and third-party attribution are included in Legal/.

For source and releases, visit https://github.com/MatthewFrench/Oberin-Classic
