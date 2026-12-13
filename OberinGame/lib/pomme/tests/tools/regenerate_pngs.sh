#!/usr/bin/env bash
set -euo pipefail

# Regenerate human-viewable PNGs for PICT fixtures and selected resource PICT IDs.
# Requires: macOS 'sips' or ImageMagick 'convert' for TGA→PNG conversion.
# Location: run from anywhere; script resolves paths relative to itself.

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
POMME_DIR="$(cd "$SCRIPT_DIR/../.." && pwd)"            # .../lib/pomme
BUILD_DIR="$POMME_DIR/build_test"
TESTS_DIR="$POMME_DIR/tests"
MISC_DIR="$TESTS_DIR/test_data/formats/misc"
PNG_OUT="$TESTS_DIR/test_data/reference_outputs_png"
# Prefer test-local General.pxt when available
if [[ -f "$TESTS_DIR/test_data/resources/General.pxt" ]]; then
  GENERAL_PXT="$TESTS_DIR/test_data/resources/General.pxt"
else
  GENERAL_PXT="$(cd "$POMME_DIR/../.." && pwd)/assets/Oberin Graphics/General.pxt"
fi

# Converter selection
convert_tga_to_png() {
  local tga="$1" png="$2"
  if command -v sips >/dev/null 2>&1; then
    sips -s format png "$tga" --out "$png" >/dev/null
  elif command -v convert >/dev/null 2>&1; then
    convert "$tga" "$png"
  else
    echo "ERROR: Need 'sips' (macOS) or 'convert' (ImageMagick) in PATH" >&2
    return 1
  fi
}

# Build tools
cmake -B "$BUILD_DIR" -DPOMME_BUILD_TESTS=ON
cmake --build "$BUILD_DIR"

mkdir -p "$PNG_OUT"

# PICT → PNG for raw fixtures
if compgen -G "$MISC_DIR/*.pict" > /dev/null; then
  for pict in "$MISC_DIR"/*.pict; do
    base="$(basename "$pict" .pict)"
    tga="/tmp/${base}.tga"
    png="$PNG_OUT/${base}.png"
    echo "[PICT] $base"
    "$BUILD_DIR/tests/gen_tga_from_pict" "$pict" "$tga"
    convert_tga_to_png "$tga" "$png"
  done
else
  echo "No raw PICT fixtures found in $MISC_DIR"
fi

# Resource PICT IDs to export from General.pxt (update as needed)
IDS=(201 202 198 231 240 242 244 1239 203 204 245 246 208 209 210 226 134 1001 1005 1043 1057 1092)

if [[ -f "$GENERAL_PXT" ]]; then
  for id in "${IDS[@]}"; do
    tga="/tmp/pict_${id}.tga"
    png="$PNG_OUT/pict_id_${id}.png"
    echo "[RSRC] id=$id"
    "$BUILD_DIR/tests/gen_tga_from_rsrc_pict_id" "$GENERAL_PXT" "$id" "$tga" || {
      echo "WARN: Failed to export id=$id from $GENERAL_PXT" >&2
      continue
    }
    convert_tga_to_png "$tga" "$png"
  done
else
  echo "WARN: Resource file not found: $GENERAL_PXT"
fi

echo "Done. PNGs in: $PNG_OUT"
