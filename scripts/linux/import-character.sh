#!/usr/bin/env bash
# Import one stock character from a game folder into a new project (read-only on game files).
set -euo pipefail
script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=_common.sh
source "${script_dir}/_common.sh"

usage() {
  cat <<'EOF'
Usage: import-character.sh --root GAME_DIR --character chrNNN --out DIR
                           [--source SEL] [--name NAME] [--palette FILE.pal] [--no-extract] [--json]

Example:
  ./import-character.sh --root "/path/to/UNDER NIGHT IN-BIRTH II Sys Celes" \
    --character chr017 --out "$HOME/projects/enkidu" --json
EOF
}

if [ "$#" -eq 0 ]; then usage >&2; exit 2; fi
case "$1" in --help|-h) usage; exit 0 ;; esac
uni2_run_cli game import "$@"
