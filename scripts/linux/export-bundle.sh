#!/usr/bin/env bash
# Export a project (or selected sprites) as an editable bundle directory/archive.
set -euo pipefail
script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=_common.sh
source "${script_dir}/_common.sh"

usage() {
  cat <<'EOF'
Usage: export-bundle.sh --project DIR --out PATH
                        [--format directory|zip|tar|tar.gz|tgz]
                        [--id N] [--modified] [--no-palette] [--force] [--json]

Example:
  ./export-bundle.sh --project "$HOME/projects/enkidu" --out "$HOME/bundles/enkidu.zip" --format zip --json
EOF
}

if [ "$#" -eq 0 ]; then usage >&2; exit 2; fi
case "$1" in --help|-h) usage; exit 0 ;; esac
uni2_run_cli bundle export "$@"
