#!/usr/bin/env bash
# Remove the custom project palette and fall back to the stock/embedded palette.
set -euo pipefail
script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=_common.sh
source "${script_dir}/_common.sh"

usage() {
  cat <<'EOF'
Usage: palette-reset.sh --project DIR [--json]

Example:
  ./palette-reset.sh --project "$HOME/projects/enkidu" --json
EOF
}

if [ "$#" -eq 0 ]; then usage >&2; exit 2; fi
case "$1" in --help|-h) usage; exit 0 ;; esac
uni2_run_cli palette reset "$@"
