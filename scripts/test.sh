#!/usr/bin/env bash
# Configure + build + run the host-side unit tests of this library, with coverage. From repo-templates.
#
# Usage:
#   ./scripts/test.sh            # configure (if needed), build, and run tests
#   ./scripts/test.sh clean      # remove the test build directory
#   VERBOSE=1 ./scripts/test.sh  # verbose ninja output
#
# Output in build-tests/ : test-results.xml (JUnit), coverage/index.html, coverage/cobertura.xml (Cobertura)
# Fails when the line coverage of the library is below 90 % (strategy 6.3).

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build-tests"
CC_HOST="${CC:-gcc-13}"
CXX_HOST="${CXX:-g++-13}"
GCOV_HOST="${GCOV:-gcov-13}"

if [[ "${1:-}" == "clean" ]]; then
  rm -rf "${BUILD_DIR}"
  exit 0
fi

if [[ ! -f "${BUILD_DIR}/build.ninja" ]]; then
  cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" \
    -G Ninja \
    -DCMAKE_C_COMPILER="${CC_HOST}" \
    -DCMAKE_CXX_COMPILER="${CXX_HOST}" \
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
fi

cmake --build "${BUILD_DIR}" ${VERBOSE:+--verbose}

ctest --test-dir "${BUILD_DIR}" --output-on-failure --no-tests=error \
  --output-junit "${BUILD_DIR}/test-results.xml"

# Coverage of the library's own code : src/, and backends/ and drivers/ where a library has them
mkdir -p "${BUILD_DIR}/coverage"
gcovr --root "${ROOT_DIR}" \
  --filter "${ROOT_DIR}/src/" \
  --filter "${ROOT_DIR}/backends/" \
  --filter "${ROOT_DIR}/drivers/" \
  --gcov-executable "${GCOV_HOST}" \
  --html-details "${BUILD_DIR}/coverage/index.html" \
  --html-title "$(basename "${ROOT_DIR}") coverage report" \
  --cobertura "${BUILD_DIR}/coverage/cobertura.xml" \
  --fail-under-line 90 \
  --print-summary \
  --txt - \
  "${BUILD_DIR}"
