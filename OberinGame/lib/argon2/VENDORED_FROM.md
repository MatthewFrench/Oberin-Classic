Argon2 source vendored from the official repository:

- Repository: `https://github.com/P-H-C/phc-winner-argon2`
- Upstream tag: `20190702`
- Upstream commit: `62358ba2123abd17fccf2a108a301d4b52c01a7c`

Vendored subset:

- `include/argon2.h`
- `src/argon2.c`
- `src/core.c`
- `src/core.h`
- `src/encoding.c`
- `src/encoding.h`
- `src/ref.c`
- `src/thread.h`
- `src/blake2/blake2-impl.h`
- `src/blake2/blake2.h`
- `src/blake2/blake2b.c`
- `src/blake2/blamka-round-ref.h`

Oberin builds this subset in portable non-threaded mode via `ARGON2_NO_THREADS`.
