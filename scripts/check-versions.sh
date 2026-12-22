#!/usr/bin/env bash
# Is this repository on the latest devcontainer image and the latest repo template? From repo-templates.
# Only reports. Exit code 0 : up to date, 2 : something newer exists (a warning in CI), 1 : could not check.
#
# Usage : ./scripts/check-versions.sh

set -uo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
REPOS="https://github.com/Strooom"
result=0

# latest_release <repository url> : the highest vX.Y tag, or nothing
latest_release() {
  git ls-remote --tags --refs "$1" 2>/dev/null | sed -n 's#.*refs/tags/\(v[0-9]*\.[0-9]*\)$#\1#p' | sort -V | tail -1
}

# compare <what> <used> <latest>
compare() {
  local what="$1" used="$2" latest="$3"
  if [[ -z "${latest}" ]]; then
    echo "?  ${what} : in use ${used:-unknown}, could not read the latest release"
    [[ ${result} -eq 0 ]] && result=1
  elif [[ -z "${used}" ]]; then
    echo "!  ${what} : unknown which version is in use, latest is ${latest}"
    result=2
  elif [[ "$(printf '%s\n%s\n' "${used}" "${latest}" | sort -V | tail -1)" != "${used}" ]]; then
    echo "!  ${what} : ${used} in use, ${latest} is available"
    result=2
  else
    echo "ok ${what} : ${used}"
  fi
}

used_image="$(sed -n 's/.*tools-devcontainer:\(v[0-9.]*\)".*/\1/p' "${ROOT_DIR}/.devcontainer/devcontainer.json" | head -1)"
compare "devcontainer image" "${used_image}" "$(latest_release "${REPOS}/tools-devcontainer.git")"

# The template version is recorded in the SBOM by apply-template.sh, eg. "library v1.0" (or "library v1.0-2-g1234abc" between releases)
used_template="$(python3 -c '
import json, sys
try:
    sbom = json.load(open(sys.argv[1], encoding="utf-8"))
    for item in sbom.get("metadata", {}).get("properties", []):
        if item.get("name") == "strooom:template":
            print(item.get("value", ""))
except OSError:
    pass
' "${ROOT_DIR}/sbom/sbom.json" | sed -n 's/^[a-z]* \(v[0-9]*\.[0-9]*\).*/\1/p')"
compare "repo template" "${used_template}" "$(latest_release "${REPOS}/tools-firmware-development-template.git")"

exit ${result}
