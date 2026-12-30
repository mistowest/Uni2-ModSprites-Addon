#!/usr/bin/env bash
# Show the active palette and sprite-count information for a project.
set -euo pipefail
script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=_common.sh
source "${script_dir}/_common.sh"

usage() {
  cat <<'EOF'
Usage: palette-info.sh --project DIR [--json]

Example:
  ./palette-info.sh --project "$HOME/projects/enkidu" --json
EOF
}

if [ "$#" -eq 0 ]; then usage >&2; exit 2; fi
case "$1" in --help|-h) usage; exit 0 ;; esac
uni2_run_cli palette info "$@"
