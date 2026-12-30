#!/usr/bin/env bash
# Attach a 1024-byte custom .pal palette to a project (copy stored inside the project).
set -euo pipefail
script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=_common.sh
source "${script_dir}/_common.sh"

usage() {
  cat <<'EOF'
Usage: palette-set.sh --project DIR --pal FILE.pal [--json]

The palette must be a valid 1024-byte custom palette (256 RGBA entries).
Example:
  ./palette-set.sh --project "$HOME/projects/enkidu" --pal "$HOME/palettes/custom.pal" --json
EOF
}

if [ "$#" -eq 0 ]; then usage >&2; exit 2; fi
case "$1" in --help|-h) usage; exit 0 ;; esac
uni2_run_cli palette set "$@"
