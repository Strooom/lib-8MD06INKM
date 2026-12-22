#!/usr/bin/env bash
# Formatting and static analysis of this repository's own code, from repo-templates. Fails on any finding.
#
# Usage :
#   ./scripts/check-code.sh          # check
#   ./scripts/check-code.sh fix      # format the files instead of checking them
#
# Own code : src/, backends/, drivers/, apps/ and tests/ (static analysis : not tests/). Never libs/, vendor/, sdk/,
# or generated code.

set -uo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
cd "${ROOT_DIR}"

source_dirs=()
for dir in src backends drivers apps; do
  [[ -d "${dir}" ]] && source_dirs+=("${dir}")
done
format_dirs=("${source_dirs[@]}")
[[ -d tests ]] && format_dirs+=(tests)

# The files git tracks, and the new ones it would track (not ignored) : build output is never checked, a new file is
# checked before its first `git add`
code_files() {
  [[ $# -gt 0 ]] && git ls-files --cached --others --exclude-standard -- "$@" | grep -E '\.(c|h|cpp|hpp)$'
}
mapfile -t format_files < <(code_files "${format_dirs[@]}")
if [[ ${#format_files[@]} -eq 0 ]]; then
  echo "WARNING : no source files found in src/, backends/, drivers/, apps/ or tests/ : nothing is checked"
fi

if [[ "${1:-}" == "fix" ]]; then
  [[ ${#format_files[@]} -gt 0 ]] && clang-format -i "${format_files[@]}"
  echo "formatted ${#format_files[@]} files"
  exit 0
fi

result=0

echo "=== formatting (clang-format $(clang-format --version | sed -n 's/.*version \([0-9.]*\).*/\1/p')) : ${#format_files[@]} files"
if [[ ${#format_files[@]} -gt 0 ]] && ! clang-format --dry-run -Werror "${format_files[@]}"; then
  echo "Not formatted : run ./scripts/check-code.sh fix, or save the files in the devcontainer"
  result=1
fi

# Every file explicitly, headers included : on its own cppcheck only checks .c / .cpp files, and most libraries are
# header-only
mapfile -t analysis_files < <(code_files "${source_dirs[@]}")
echo "=== static analysis (cppcheck $(cppcheck --version | sed 's/Cppcheck //')) : ${#analysis_files[@]} files"
if [[ ${#analysis_files[@]} -gt 0 ]]; then
  include_args=()
  for dir in "${source_dirs[@]}"; do include_args+=(-I "${dir}"); done
  if ! cppcheck --std=c++17 --language=c++ --enable=warning,performance,portability \
         --error-exitcode=1 --inline-suppr --quiet "${include_args[@]}" "${analysis_files[@]}"; then
    echo "cppcheck found problems. A false positive : '// cppcheck-suppress <id>' on the line before, with the reason."
    result=1
  fi
fi

exit ${result}
