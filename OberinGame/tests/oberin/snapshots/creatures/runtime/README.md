# Creature snapshots

From the repository root:

```sh
cmake -S OberinGame --preset client-ninja
cmake --build OberinGame/build/build_client_ninja --target client_creature_runtime_harness_debug --parallel
ctest --test-dir OberinGame/build/build_client_ninja --output-on-failure -R "^oberin_creature_runtime_"
```

CTest supplies the profile, fixtures, expected images and output paths. The profile and checksum manifest include the fonts used for names and health overlays. Keep them with the snapshot images.

The `arm64-macos` and `x86_64-macos` directories contain historical `v0.1.25` reference images. On Linux, CTest selects the matching CPU's reference set through `OBERIN_CREATURES_BASELINE_ARCH`. Generated output keeps its Linux host tag.

Missing or mismatched fixtures fail the test. Inspect the generated images before changing a reference. Use the harness's `--help` for explicit path and update options.

On macOS, builds using the installed Geneva font check its bytes against the original fixture manifest and use the historical reference images. Community builds without system Geneva use the `community/` profile and the packaged Noto Sans JP Regular font. On a Mac, configure a community build with `-DOBERIN_USE_SYSTEM_GENEVA=OFF` to exercise this fallback. The two profiles use the same cases and separate name-label references.
