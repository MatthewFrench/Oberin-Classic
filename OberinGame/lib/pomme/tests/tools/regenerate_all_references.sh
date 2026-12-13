#!/usr/bin/env bash
set -euo pipefail

# Generate candidate RGBA outputs and PNG previews for manual comparison.
#
# WHEN TO USE:
#   - To inspect how a parser change affects decoded images
#   - To examine newly added image fixtures
# These outputs come from the current decoder, so they are not independent
# correctness evidence. Do not replace the checked historical reference archive
# or its manifest merely to make tests pass. Baseline changes require separate
# provenance and visual review.
#
# WHAT IT DOES:
#   - Rebuilds POMME test tools
#   - Regenerates all 437 RGBA reference files (raw pixel data for byte-for-byte comparison)
#   - Regenerates all 437 PNG files (human-viewable versions for manual inspection)
#   - Covers: 367 General.pxt resources + 70 client images (>5000 series)
#
# OUTPUT LOCATIONS:
#   - RGBA: lib/pomme/tests/test_data/reference_outputs/
#   - PNG:  lib/pomme/tests/test_data/reference_outputs_png/
#
# VALIDATION:
#   Compare generated outputs against the preserved historical expectations.
#   Passing tests against self-generated outputs does not establish correctness.

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
POMME_DIR="$(cd "$SCRIPT_DIR/../.." && pwd)"
BUILD_DIR="$POMME_DIR/build_test"
TESTS_DIR="$POMME_DIR/tests"
GENERAL_PXT="$TESTS_DIR/test_data/resources/General.pxt"
CLIENT_IMAGES="$TESTS_DIR/test_data/client_images"
REF_OUT="$TESTS_DIR/test_data/reference_outputs"
PNG_OUT="$TESTS_DIR/test_data/reference_outputs_png"

echo "========================================"
echo "Generating Candidate Outputs for Manual Comparison"
echo "========================================"

# Build tools
echo "Building POMME test tools..."
cmake -B "$BUILD_DIR" -DPOMME_BUILD_TESTS=ON
cmake --build "$BUILD_DIR"

mkdir -p "$REF_OUT/general_pxt"
mkdir -p "$REF_OUT/client_images"
mkdir -p "$PNG_OUT/general_pxt"
mkdir -p "$PNG_OUT/client_images"

# Converter for TGA→PNG
convert_tga_to_png() {
  local tga="$1" png="$2"
  if command -v sips >/dev/null 2>&1; then
    sips -s format png "$tga" --out "$png" >/dev/null 2>&1
  elif command -v convert >/dev/null 2>&1; then
    convert "$tga" "$png" 2>/dev/null
  else
    echo "ERROR: Need 'sips' or 'convert' in PATH" >&2
    return 1
  fi
}

# Generate from General.pxt resources
if [[ -f "$GENERAL_PXT" ]]; then
  echo ""
  echo "Regenerating General.pxt resources..."
  
  # Get all PICT IDs from the test file
  PICT_IDS=$(grep '{[0-9]*, "reference_outputs/general_pxt/pict_id_' \
    "$TESTS_DIR/regression/test_resource_pixel_perfect.cpp" | \
    sed -E 's/.*\{([0-9]+),.*/\1/')
  
  total=$(echo "$PICT_IDS" | wc -l | tr -d ' ')
  current=0
  start_time=$(date +%s)
  
  for id in $PICT_IDS; do
    current=$((current + 1))
    img_start=$(date +%s%N)
    
    rgba="$REF_OUT/general_pxt/pict_id_${id}.rgba"
    tga="/tmp/pict_${id}.tga"
    png="$PNG_OUT/general_pxt/pict_id_${id}.png"
    
    # Generate RGBA reference from PICT (also creates .dims file with dimensions)
    if "$BUILD_DIR/tests/gen_rgba_from_rsrc_pict_id" "$GENERAL_PXT" "$id" "$rgba" 2>/dev/null; then
      # Read dimensions from .dims file
      read w h < "${rgba}.dims"
      
      # Generate TGA from RGBA (guaranteed exact match)
      "$BUILD_DIR/tests/rgba_to_png" "$rgba" "$w" "$h" 2>/dev/null
      
      # Convert TGA to PNG for viewing
      convert_tga_to_png "${rgba%.rgba}.tga" "$png"
      rm "${rgba%.rgba}.tga" "${rgba}.dims"  # Clean up temp files
      
      img_time=$((($(date +%s%N) - img_start) / 1000000))
      elapsed=$(($(date +%s) - start_time))
      printf "[%3d/%3d] Picture %4d ✓ (%3dms, elapsed: %dm%02ds)\n" \
        "$current" "$total" "$id" "$img_time" $((elapsed / 60)) $((elapsed % 60))
    else
      echo "[%3d/%3d] Picture %4d FAILED" "$current" "$total" "$id"
    fi
  done
else
  echo "ERROR: General.pxt not found at $GENERAL_PXT"
  exit 1
fi

# Generate from client images (>5000 series)
if [[ -d "$CLIENT_IMAGES" ]]; then
  echo ""
  echo "Regenerating client images (>5000 series)..."
  
  # Get all PICT IDs from the test file (note: client_images uses "pict_NNN" not "pict_id_NNN")
  CLIENT_IDS=$(grep '{[0-9]*, "reference_outputs/client_images/pict_' \
    "$TESTS_DIR/regression/test_client_images_pixel_perfect.cpp" | \
    sed -E 's/.*\{([0-9]+),.*/\1/')
  
  total=$(echo "$CLIENT_IDS" | wc -l | tr -d ' ')
  current=0
  start_time=$(date +%s)
  
  for id in $CLIENT_IDS; do
    current=$((current + 1))
    img_start=$(date +%s%N)
    
    pict_file="$CLIENT_IMAGES/${id}.pxt"
    rgba="$REF_OUT/client_images/pict_${id}.rgba"
    tga="/tmp/pict_${id}.tga"
    png="$PNG_OUT/client_images/pict_${id}.png"
    
    if [[ -f "$pict_file" ]]; then
      # Generate RGBA reference (also creates .dims file with dimensions)
      if "$BUILD_DIR/tests/gen_rgba_from_pict" "$pict_file" "$rgba" 2>/dev/null; then
        # Read dimensions from .dims file
        read w h < "${rgba}.dims"
        
        # Generate TGA from RGBA (guaranteed exact match)
        "$BUILD_DIR/tests/rgba_to_png" "$rgba" "$w" "$h" 2>/dev/null
        
        # Convert TGA to PNG for viewing
        convert_tga_to_png "${rgba%.rgba}.tga" "$png"
        rm "${rgba%.rgba}.tga" "${rgba}.dims"  # Clean up temp files
        
        img_time=$((($(date +%s%N) - img_start) / 1000000))
        elapsed=$(($(date +%s) - start_time))
        printf "[%3d/%3d] Picture %4d ✓ (%3dms, elapsed: %dm%02ds)\n" \
          "$current" "$total" "$id" "$img_time" $((elapsed / 60)) $((elapsed % 60))
      else
        echo "[%3d/%3d] Picture %4d FAILED" "$current" "$total" "$id"
      fi
    else
      echo "[%3d/%3d] Picture %4d NOT FOUND" "$current" "$total" "$id"
    fi
  done
fi

echo ""
echo "========================================"
echo "Regeneration Complete!"
echo "========================================"
echo "RGBA references: $REF_OUT"
echo "PNG previews:    $PNG_OUT"
echo ""
echo "Next: Compare these candidates with the preserved historical expectations."
echo "Do not replace the checked reference archive or manifest automatically."
