# Build and account-service checks

Use [Building](../../../BUILDING.md) for package commands and [Tests](../../tests/README.md) for the native test workflow.

## Account HTTP integration check

This check starts a server with temporary data and requests loopback-only networking. It verifies account creation on first launch, checks the six class options, creates a disposable account, verifies duplicate rejection and checks that disabling creation survives restart. It requires Bun and a built server.

From `OberinGame/` on Linux, run

```sh
bun run tools/ci/ts/character_creation_http_integration_check.ts "build/build_all_ninja/server/debug/Oberin Server"
```

For a packaged Apple silicon Mac Release server, run this from `OberinGame/`

```sh
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy bun run tools/ci/ts/character_creation_http_integration_check.ts "../dist/release/macos-arm64/Oberin Server/Oberin Server.app/Contents/MacOS/Oberin Server"
```

The check selects temporary HTTP and gameplay ports on loopback. It waits for the gameplay listener and compares the guild hall index with the seed on both starts. The test removes temporary data on success. Set `OBERIN_CHARACTER_CREATION_HTTP_KEEP_ARTIFACTS=1` to retain it for investigation.
