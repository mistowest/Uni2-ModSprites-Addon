#!/usr/bin/env bash
# Export the AI-oriented palette-index diagnostics bundle for a project or package.
set -euo pipefail
script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=_common.sh
source "${script_dir}/_common.sh"

usage() {
  cat <<'EOF'
Usage: export-diagnostics.sh (--project DIR | --package DIR) --out DIR
                             [--source working|original]
                             [--palette original|active|embedded|custom]
                             [--palette-file FILE.pal] [--label NAME]
                             [--lang en|pt-BR|es] [--zip] [--force] [--json]

Example:
  ./export-diagnostics.sh --project "$HOME/projects/enkidu" \
    --out "$HOME/Downloads/Enkidu_Diagnostics" --lang pt-BR --zip --json
EOF
}

if [ "$#" -eq 0 ]; then usage >&2; exit 2; fi
case "$1" in --help|-h) usage; exit 0 ;; esac
uni2_run_cli diagnostics export "$@"
