#!/usr/bin/env bash
# Build a validated Type B sprite variation package from a project.
set -euo pipefail
script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=_common.sh
source "${script_dir}/_common.sh"

usage() {
  cat <<'EOF'
Usage: build-variation.sh --project DIR --out OUTPUT_ROOT --id SLUG --name DISPLAY_NAME
                          [--version V] [--author A] [--description D]
                          [--palette FILE.pal] [--force] [--json]

Example:
  ./build-variation.sh --project "$HOME/projects/enkidu" --out "$HOME/packages" \
    --id enkidu-hat --name "Enkidu Hat" --json
EOF
}

if [ "$#" -eq 0 ]; then usage >&2; exit 2; fi
case "$1" in --help|-h) usage; exit 0 ;; esac
uni2_run_cli build "$@"
