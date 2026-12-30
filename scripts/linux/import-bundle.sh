#!/usr/bin/env bash
# Validate and import an edited PNG bundle back into a project.
set -euo pipefail
script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=_common.sh
source "${script_dir}/_common.sh"

usage() {
  cat <<'EOF'
Usage: import-bundle.sh --project DIR --bundle PATH [--format F]
                        [--accept-rgba] [--dry-run] [--force] [--json]

Use --dry-run first to validate a bundle without changing the project.
Example:
  ./import-bundle.sh --project "$HOME/projects/enkidu" --bundle "$HOME/bundles/enkidu.zip" --dry-run --json
EOF
}

if [ "$#" -eq 0 ]; then usage >&2; exit 2; fi
case "$1" in --help|-h) usage; exit 0 ;; esac
uni2_run_cli bundle import "$@"
