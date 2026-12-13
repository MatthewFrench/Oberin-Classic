# Original guild halls and saved containers

The default server seed includes the guild halls and saved containers from the supplied `Oberin-Historical-Data-main` snapshot. Guild names, inventories and ownership are preserved. Player accounts and identity logs are excluded.

- `OberinGame/serversettings/Oberin Halls/`: 41 indexed halls, an older unindexed variant and the hall index
- `OberinGame/serversettings/Oberin Containers/`: 1,104 saved containers
- `OberinGame/assets/Oberin Graphics/Emblems.pxt` and its `.rsrc` sidecar: guild artwork

## Provenance

[manifest.json](manifest.json) records the original and normalized SHA-256 hashes for all 1,147 hall/container files. CR-only line endings were converted to LF; game content and ownership fields were preserved.

Input archive SHA-256: `a8720445f23d354125ed06fd4b87b038b82917a4f2ec6136ff7c69b3da9a01bd`

[guild-artwork.json](guild-artwork.json) records the artwork sources and hashes. Saved containers are separate from the respawning chests defined by the current `Chests Settings`. Older world definitions are retained in the [Classic Mac archive](../../legacy/macos9/README.md).

## Using the world

Follow [Hosting](../../HOSTING.md) and use a fresh writable server root to start with the complete seed. Preserved ownership does not automatically give new characters access to historical guild possessions.

For an existing world, stop the server and back up its entire writable root before merging data. Startup copies missing files only; it does not overwrite an existing hall index or container. Compare coordinates, ownership and contents offline, rehearse the import in a separate copy, and check persistence after restart.
