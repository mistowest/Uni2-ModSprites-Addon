#!/usr/bin/env bash
# Validate and install a Type B package into UNI2-IM/Packs/ModSprites (existing UNI2-IM root).
set -euo pipefail
script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=_common.sh
source "${script_dir}/_common.sh"

usage() {
  cat <<'EOF'
Usage: install-variation.sh --package DIR --root UNI2_IM_DIR [--force] [--json]

Copies only into UNI2-IM/Packs/ModSprites/<Character>/<Variation>/ and validates the package first.
Example:
  ./install-variation.sh --package "$HOME/packages/chr017/enkidu-hat" \
    --root "/path/to/game/UNI2-IM" --json
EOF
}

if [ "$#" -eq 0 ]; then usage >&2; exit 2; fi
case "$1" in --help|-h) usage; exit 0 ;; esac
uni2_run_cli package install "$@"
