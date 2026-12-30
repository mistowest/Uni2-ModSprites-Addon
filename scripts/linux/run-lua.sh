#!/usr/bin/env bash
# Run a sandboxed, read-only Lua inspection script against a project.
set -euo pipefail
script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=_common.sh
source "${script_dir}/_common.sh"

usage() {
  cat <<'EOF'
Usage: run-lua.sh --script FILE [--project DIR] [--json]

Scripts get app.* helpers and log/fail, with no os/io/package/debug or filesystem writes.
Example:
  ./run-lua.sh --project "$HOME/projects/enkidu" --script lua/palette-summary.lua --json
EOF
}

if [ "$#" -eq 0 ]; then usage >&2; exit 2; fi
case "$1" in --help|-h) usage; exit 0 ;; esac
uni2_run_cli lua run "$@"
