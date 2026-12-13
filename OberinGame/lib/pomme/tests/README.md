# Pomme tests

From `OberinGame/`:

```sh
cmake --preset all-ninja
cmake --build build/build_all_ninja --target pomme_tests_debug --parallel
ctest --test-dir build/build_all_ninja --output-on-failure -R "^pomme_tests_debug_(unit|nonbench)$"
```

Graphics cases may need a graphical session or Xvfb. See [the test guide](../../../tests/README.md) for headless commands.

CMake verifies and extracts the original raw pixel references into the build tree. Mismatches produce actual and expected PNGs for comparison. Missing or invalid references fail the test; exports do not automatically replace them.

Keep generated timing data and mismatch images out of source control. See [fixture provenance](test_data/README.md) for the retained inputs and original reference revision.
