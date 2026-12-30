#!/usr/bin/env bash
# Validate a Type B variation package (read-only).
set -euo pipefail
script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=_common.sh
source "${script_dir}/_common.sh"

usage() {
  cat <<'EOF'
Usage: validate-package.sh --package DIR [--json]

Example:
  ./validate-package.sh --package "$HOME/packages/chr017/enkidu-hat" --json
EOF
}

if [ "$#" -eq 0 ]; then usage >&2; exit 2; fi
case "$1" in --help|-h) usage; exit 0 ;; esac
uni2_run_cli package validate "$@"
