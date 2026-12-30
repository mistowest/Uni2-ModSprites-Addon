#!/usr/bin/env bash
# Run the bundled CLI with arbitrary arguments (pass-through wrapper).
set -euo pipefail
script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=_common.sh
source "${script_dir}/_common.sh"

if [ "$#" -eq 0 ]; then
  uni2_run_cli --help
fi
uni2_run_cli "$@"
