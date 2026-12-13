# Game assets

- `Oberin Graphics/`: shared pictures, individual game graphics and guild artwork
- `Oberin Sounds/`: sound and music resources
- `Oberin World`: the world map
- `Healthbar Settings.txt`: health-bar appearance
- [fonts/](fonts/README.md): bundled fonts and their licenses
- [icons/](icons/README.md): application icons and their sources

Keep original resource files and `.rsrc` sidecars together, including intentionally empty data forks. The adjacent JSON inventories and exported resources are inspection copies. Use [rsrcdump](../tools/rsrcdump/README.md) to inspect resource files.

[Building](../../BUILDING.md) stages the required assets with each application. Keep the complete application folder together. Live accounts and world changes belong in a separate writable directory; see [Hosting](../../HOSTING.md).

The [asset license](../../ASSETS_LICENSE.md) covers project-owned game assets. Third-party files retain their own terms and attribution. The [historical world guide](../../data/historical-world/README.md) records the source of retained guild halls, containers and artwork.
