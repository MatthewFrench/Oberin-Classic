# OpenPlay networking tests

Run the TCP/UDP and NetSprocket tests from the repository root:

```sh
cmake -S OberinGame --preset client-ninja
cmake --build OberinGame/build/build_client_ninja --target openplay_tests_debug --parallel
ctest --test-dir OberinGame/build/build_client_ninja --output-on-failure -R "^openplay_tests_debug_"
```

CTest sets the OpenPlay module search path. Build before testing; add `-N` to the CTest command to list the selected cases.

For separate native server/client processes, build `openplay_cross_runtime_debug` or `openplay_cross_runtime_release`. The driver accepts `--mode server` or `--mode client`, a required `--port`, and an optional `--host`. Use `--help` for the full options. Start a matching pair and stop both processes when finished.

Keep test ports on a trusted network and save generated logs in the build directory. See [Building](../../../BUILDING.md) for application builds.
