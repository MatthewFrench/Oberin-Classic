# Cursor snapshots

The references show game cursors `128`–`140` and the connection hourglass `228`. Each native reference directory includes PNGs, hashes and hotspot overlays. The red hotspot marker identifies the click point.

From the repository root:

```sh
cmake -S OberinGame --preset client-ninja
cmake --build OberinGame/build/build_client_ninja --target client_fx_runtime_harness_debug --parallel
ctest --test-dir OberinGame/build/build_client_ninja --output-on-failure -R "^oberin_cursor_snapshots$"
```

CTest supplies the fixtures, profile and output paths. The `arm64-macos` and `x86_64-macos` directories contain historical `v0.1.25` references. On Linux, CTest selects the matching CPU's reference set through `OBERIN_EFFECTS_BASELINE_ARCH`. Generated output keeps its Linux host tag.

Review cursor pixels and hotspot positions together before changing a reference. Missing or mismatched fixtures fail the test.
