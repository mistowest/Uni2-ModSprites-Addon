#!/usr/bin/env bash
# List character folders in a game installation or UNI2-IM root (read-only).
set -euo pipefail
script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=_common.sh
source "${script_dir}/_common.sh"

usage() {
  cat <<'EOF'
Usage: game-list.sh --root GAME_DIR [--hashes] [--json]

Read-only discovery of character folders under a game installation or UNI2-IM root.
Example:
  ./game-list.sh --root "/path/to/UNDER NIGHT IN-BIRTH II Sys Celes" --json
EOF
}

if [ "$#" -eq 0 ]; then usage >&2; exit 2; fi
case "$1" in --help|-h) usage; exit 0 ;; esac
uni2_run_cli game list "$@"
