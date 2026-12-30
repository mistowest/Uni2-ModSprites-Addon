#!/usr/bin/env bash
# Print the resolved tool path and version JSON (useful for troubleshooting).
set -euo pipefail
script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=_common.sh
source "${script_dir}/_common.sh"

cli="$(uni2_find_cli)"
printf 'UNI2 tool: %s\n' "${cli}"
printf 'Script pack: %s\n' "${script_dir}"
if uni2_is_appimage "${cli}"; then
  "${cli}" cli version --json
else
  "${cli}" version --json
fi
