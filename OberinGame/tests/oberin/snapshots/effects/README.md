# Effect snapshots

From the repository root:

```sh
cmake -S OberinGame --preset client-ninja
cmake --build OberinGame/build/build_client_ninja --target oberin_fx_unit_tests oberin_fx_snapshot_tests client_fx_runtime_harness_debug --parallel
ctest --test-dir OberinGame/build/build_client_ninja --output-on-failure -R "^oberin_fx_"
```

The selection includes unit tests, synthetic effect examples, and runtime captures with both transparent and neutral backgrounds. CTest supplies the required profiles, fixtures and output paths.

## References and outputs

The `arm64-macos` and `x86_64-macos` directories contain historical `v0.1.25` reference images. On Linux, CTest selects the matching CPU's reference set through `OBERIN_EFFECTS_BASELINE_ARCH`. Generated output keeps its Linux host tag.

PNG and GIF captures are cropped around the complete effect. Review animations, canvas reports and image differences together. On a mismatch, the build output includes `actual.png`, `baseline.png`, `diff.png` and a report where available.

Keep the runtime profile and fixture checksum manifest beside the references. Missing or changed fixtures fail the test. Investigate differences before updating a reference; use the runtime harness's `--help` for path and `--fx-update` options.
