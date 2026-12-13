# Pomme fixtures

- `formats/`: PICT samples
- `resources/`: shared graphics and resource-fork sidecars
- `client_images/`: individual Oberin pictures and sidecars
- `reference_outputs_v0.1.25.tar.gz`: original raw pixel expectations
- `reference_outputs_v0.1.25.tsv`: per-file sizes, original Git blob IDs and SHA-256 hashes

Zero-byte data-fork placeholders and `.rsrc` sidecars are intentional. Preserve both. `temporary/`, `timings/` and `mismatch/` contain generated test output.

## Reference provenance

The 476 raw references come from Oberin `v0.1.25`, commit `9fd1eb7681ef9591a6328da65ea6cd752319243a`. Every file matches its independently recorded original Git blob ID. The archive contains 467,962,252 uncompressed bytes.

Archive SHA-256: `cb3dbd79b1f4b88202b70327fac50b8db5b68a333868ddf7a5270e4bd5166d81`

CMake checks the archive and extracts it into the build tree. Review image differences against the historical reference before replacing an expectation; do not accept a new output simply to make a failing test pass.
