#!/usr/bin/env bash
# Configure + build + run the unit tests of this library on a board, from repo-templates. See tests/CMakeLists.txt :
# tests/generic/, tests/<family of the board>/ and tests/<board>/.
#
# Usage:
#   ./scripts/test-target.sh <board>          # configure (if needed), build, run on the board
#   ./scripts/test-target.sh <board> build    # only build the test images (no board needed, eg. in CI)
#   ./scripts/test-target.sh clean            # remove the target test build directories
#   GDB_SERVER=host.docker.internal:2331 ./scripts/test-target.sh k4e345
#                                             # use a J-Link GDB server that is already running, eg. on the Windows
#                                             # host of the devcontainer; without it, the runner starts one here
#   BOARDS_DIR=<path> ./scripts/test-target.sh k4e345
#                                             # a local checkout of the boards repository that has the board
#                                             # (boards-silabs, boards-st) instead of fetching it from GitHub
#   VERBOSE=1 ./scripts/test-target.sh k4e345 # verbose ninja output
#
# Output in build-target/<board>/ : per test test_<name>-<board>.log (every run appended) and .junit.xml,
# and all results together in test-results.xml.

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

if [[ "${1:-}" == "clean" ]]; then
  rm -rf "${ROOT_DIR}/build-target"
  exit 0
fi

if [[ -z "${1:-}" ]]; then
  echo "Usage : $0 <board> [build] | clean" >&2
  exit 1
fi

BOARD="$1"
BUILD_DIR="${ROOT_DIR}/build-target/${BOARD}"

cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" \
  -G Ninja \
  -DBOARD="${BOARD}" \
  -DBOARDS_TARGET_GDB_SERVER="${GDB_SERVER:-}" \
  ${BOARDS_DIR:+-DFETCHCONTENT_SOURCE_DIR_BOARDS="${BOARDS_DIR}"} \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON

cmake --build "${BUILD_DIR}" ${VERBOSE:+--verbose}

if [[ "${2:-}" == "build" ]]; then
  exit 0
fi

ctest --test-dir "${BUILD_DIR}" --output-on-failure --no-tests=error \
  --output-junit "${BUILD_DIR}/test-results.xml"
