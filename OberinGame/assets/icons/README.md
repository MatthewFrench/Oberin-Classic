# Oberin Cross-Platform Icons

This directory contains platform icon formats derived from the canonical macOS icon assets:

- Client app source: `rsrc/OberinClient.json_resources/icns/128.icns`
- Server app source: `rsrc/OberinServer.json_resources/icns/128.ServerIcon.icns`
- Folder source: `assets/Oberin Graphics/MacFolderIcon_Resource/icns/-16455.icns`
- Generic asset file source: `assets/Oberin Graphics/5128.pxt.json_resources/icns/-16455.icns`

Generated outputs:

- `linux/oberin-client.png`, `linux/oberin-server.png`, `linux/oberin-folder.png`
- `linux/oberin-asset.png`
- `windows/oberin-client.ico`, `windows/oberin-server.ico`, `windows/oberin-folder.ico`
- `windows/oberin-asset.ico`

Notes:

- Windows `.ico` files include multiple sizes for shell/taskbar compatibility.
- Linux uses PNG icons and launcher/folder metadata files in packaged bundles.
