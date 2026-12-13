#!/usr/bin/env bash
# Run POMME tests with detailed timing information
# Shows per-test timing and total elapsed time

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$SCRIPT_DIR/../build_test"

if [ ! -d "$BUILD_DIR" ]; then
  echo "Error: Build directory not found: $BUILD_DIR"
  echo "Run: cmake -B build_test -DPOMME_BUILD_TESTS=ON && cmake --build build_test"
  exit 1
fi

echo "========================================"
echo "POMME Test Suite with Timing"
echo "========================================"
echo ""

# Run with Catch2's duration reporting
cd "$BUILD_DIR/tests"

echo "Running all tests with per-test timing..."
echo ""

start_time=$(date +%s)
./pomme_tests --durations yes "$@"
exit_code=$?
end_time=$(date +%s)

elapsed=$((end_time - start_time))
minutes=$((elapsed / 60))
seconds=$((elapsed % 60))

echo ""
echo "========================================"
echo "Total Elapsed Time: ${minutes}m${seconds}s"
echo "========================================"

exit $exit_code
