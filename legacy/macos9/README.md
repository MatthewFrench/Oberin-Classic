> Community export notice
>
> The historical Mac OS 9 archive payloads described below are omitted
> from this native source distribution pending their redistribution review.
> The preservation documentation and manifest remain available. These
> historical inputs are unnecessary for the modern native build.

# Classic Mac / Mac OS 9 preservation archive

These reviewed archives preserve the supplied classic source, resource forks, CodeWarrior projects, and available link/runtime inputs separately from the modern native build. They are not inputs to the modern CMake build and are not maintained as another supported build target.

No classic build, installer, or bundled executable was run. A working OS 9 development environment and the relevant CodeWarrior/Apple SDKs are not supplied. Preserve the directory structure and resource forks when bringing these files onto a classic Mac.

## Contents

- `original-game/game-source-2018.zip`: the supplied January 2018 game source, world map, creature data, and original sound inputs. Runtime logs/network dumps, debugger output and Finder metadata were omitted.
- `original-game/game-resource-2018.zip`: the separately supplied March 2018 Oberin resource file, including its AppleDouble companion.
- `character-creator/character-creator-and-watcher.zip`: historical character-creator/server/watcher source, projects, resources and available classic libraries. Nested distribution ZIPs were checked and repacked too. Saved accounts, identity logs, runtime markers and generated IDE caches were omitted.
- `shared-assets/`: supplied graphics, sound and client/server resource archives, retaining resource-fork companions. These snapshots are not asserted to be exactly contemporary with the 2018 source.
- `openplay/source-and-projects.zip`: the full supplied OpenPlay source/project snapshot, including CodeWarrior 6/7/8 projects, XML exports, and license material. It comes from the 0.1.25 intake and contains later work; it is preserved for source and build-input provenance, not claimed as a pristine 2018 revision.
- `openplay/prebuilt-classic-modules.zip`: available old classic link/runtime binaries and resource companions. They are unexecuted archival inputs, not trusted new production releases. Debug symbols were omitted. Review the source/license context before redistribution or rebuilding.
- `supplemental/classic-projects-and-settings.zip`: the supplied Oberin CodeWarrior project/export, unused legacy source files and CR-line-ending settings, with account saves omitted. Modern LF settings are canonical for the native release.
- `supplemental/historical-world-definitions.zip`: old settings and signs from the historical-data repository. Its 991 respawning-chest declarations differ from the modern seed's 854. This is a historical reference, not an automatic overwrite of modern game content.
- `manifest.json`: source provenance, archive hashes, per-member hashes/sizes, nested-archive records and excluded categories. Private account names, hardware identifiers and secret values are not recorded.

## Resource-fork and completeness caveats

Classic Mac files may have a zero-byte data fork and a nonempty resource fork. Keep `__MACOSX/._*` AppleDouble companions with their corresponding files, and use a resource-fork-aware extraction/import tool on the receiving Mac. Do not treat all zero-byte files as disposable.

The supplied January 2018 source ZIP already contains 107 zero-byte files and no AppleDouble companions. Separate resource archives preserve the additional inputs that were actually provided. Missing original forks have not been reconstructed, and a complete historical build has not been verified. The different-dated snapshots are kept separate rather than silently assembled into an invented historical revision.

Old macOS DMGs, the opaque OS 9 installer SIT, screenshots and website galleries are not part of this source/build archive. They remain in the private source intake; copying old installer packages would not establish source buildability or complete a privacy review.

## Security and new servers

Historical account files and character-creator logs are intentionally absent. Create new local accounts when hosting; never reuse saved development/GM accounts or shared user passwords.

The old source still contains a shared OpenPlay session password compiled into both character-creator host and client. It is preserved to document the original protocol, is publicly readable here, and must not be treated as an authentication secret. The legacy networking stack has not been audited for safe public hosting.

Original guild halls and saved container inventories are included in the modern default LF seed. They are distinct from static world definitions; provenance is documented in [data/historical-world](../../data/historical-world/README.md). Do not copy archival settings or mutable world state over a live server without a backup and a deliberate migration plan.

Archive repacking changed ZIP metadata/compression and omitted the categories above. Remaining source and resource member bytes were preserved, except nested ZIP containers were also rebuilt under the same policy. Per-member SHA-256 values allow the retained payloads to be checked.
