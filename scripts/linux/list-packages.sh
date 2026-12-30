#!/usr/bin/env bash
# List Type B variation packages installed under a UNI2-IM root (read-only).
set -euo pipefail
script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=_common.sh
source "${script_dir}/_common.sh"

usage() {
  cat <<'EOF'
Usage: list-packages.sh --root UNI2_IM_DIR [--json]

Example:
  ./list-packages.sh --root "/path/to/game/UNI2-IM" --json
EOF
}

if [ "$#" -eq 0 ]; then usage >&2; exit 2; fi
case "$1" in --help|-h) usage; exit 0 ;; esac
uni2_run_cli package list "$@"
