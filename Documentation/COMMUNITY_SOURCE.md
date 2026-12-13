# Prepare community source

The exporter builds a native source snapshot from one explicit Git revision. It records the resolved commit and a SHA-256 inventory inside the archive. It reads committed blobs, so dirty working files, untracked build output and Git history are absent. Repeating the command with the same revision and font produces identical archive bytes.

From a clean community checkout, run the exporter at the commit you plan to distribute.

```sh
python3 OberinGame/tools/ci/community_source.py --revision HEAD --output dist/Oberin-Classic-source.tar.gz
```

A community checkout includes the verified [Tangerine font](../OberinGame/assets/fonts/README.md). Maintainers with other source trees can supply the verified font through `--tangerine-file` or `--tangerine-archive`. No network access is needed for export.

The output omits Geneva and the historical Mac OS 9 archive payloads. The community tree also leaves out the unused OpenPlay Rendezvous module pending review of its separate licensing. It retains their documentation and manifest, adding a notice explaining the missing historical inputs. The private files remain untouched. All 1,147 historical guild hall and container seed files must match the committed provenance manifest. Resource-fork sidecars remain byte-for-byte intact. Source symlinks and submodules cause an error so their contents cannot silently disappear from the export.

The tool refuses an existing output path and produces its final file only after validation succeeds. It emits `COMMUNITY_SOURCE.json` with the resolved revision and `SOURCE_FILES.sha256` with hashes of the exported files. The checksum file excludes itself. The hash list describes the bytes in this specific export. To verify it, use the extracted archive before importing files into Git or applying line-ending conversions.

```sh
shasum -a 256 -c SOURCE_FILES.sha256
just build
just test
```

Build every player and server package from this same extracted snapshot. The absence of bundled Geneva selects the community font policy: Classic interface IDs 0, 1 and 3 use installed Geneva on macOS when available, otherwise bundled Noto Sans JP OpenType. Fira Mono supplies the Monaco mapping. System Apple Chancery and the bundled script fallbacks remain available, along with the readable Japanese option. System fonts are never copied into the export or packages.

Export, release preparation and shipping checks verify SHA-256 hashes for all seven community font binaries and their eleven license/attribution files. Packages must preserve notices alongside the fonts and under `Legal/ThirdParty/Fonts/licenses`. See the [font inventory](../OberinGame/assets/fonts/README.md) for provenance and terms.

This command applies the documented export transformations. Review source and archive redistribution rights before publication. It does not publish a repository, create a tag, sign applications or certify public hosting.
