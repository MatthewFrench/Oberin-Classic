# Tests

From the repository root:

```sh
just test
python3 -m unittest discover -s OberinGame/tools/tests -p 'test_*.py'
```

Use `py -3` for Python on Windows. Without `just`, run from `OberinGame/`:

```sh
cmake --workflow --preset native-debug-full
```

The workflow configures and builds before running the Debug tests. For a headless Linux host, install Xvfb and run:

```sh
xvfb-run --auto-servernum env SDL_AUDIODRIVER=dummy SDL_RENDER_DRIVER=software cmake --workflow --preset native-debug-full
```

## Focused runs

The [multiplayer session](multiplayer/README.md) exercises chat, direct exchanges, combat, healing and a shared creature through three real client processes.

After building, list the registered tests or run a matching selection:

```sh
ctest --test-dir build/build_all_ninja -N
ctest --test-dir build/build_all_ninja --output-on-failure -R character_creation
```

- [OpenPlay networking](openplay/README.md)
- [Pomme resources and graphics](../lib/pomme/tests/README.md)
- [Creature snapshots](oberin/snapshots/creatures/runtime/README.md)
- [Cursor snapshots](oberin/snapshots/cursors/README.md)
- [Effect snapshots](oberin/snapshots/effects/README.md)

## Fixtures

Keep checked-in images, profiles, resource sidecars and checksum manifests together. Missing or changed fixtures fail the relevant checks. Review rendering differences before changing an expected image; keep generated diagnostics and timing output out of source control.

Pomme's original pixel references and their source revision are documented in [fixture provenance](../lib/pomme/tests/test_data/README.md).

Use disposable test characters and separate writable roots. For player-facing changes, also try the affected action in a packaged client/server pair, including logging off and restarting.
