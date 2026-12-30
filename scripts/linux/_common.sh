#!/usr/bin/env bash
# Shared helpers for the Uni2-ModSprites-Addon Linux script pack.
# shellcheck shell=bash

_uni2_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

uni2_find_cli() {
  local candidate
  if [ -n "${UNI2_SPRITE:-}" ]; then
    if [ -x "${UNI2_SPRITE}" ]; then
      printf '%s\n' "${UNI2_SPRITE}"
      return 0
    fi
    candidate="$(command -v "${UNI2_SPRITE}" 2>/dev/null || true)"
    if [ -n "${candidate}" ]; then
      printf '%s\n' "${candidate}"
      return 0
    fi
    printf 'error: UNI2_SPRITE does not point to an executable: %s\n' "${UNI2_SPRITE}" >&2
    return 1
  fi
  if [ -x "${_uni2_script_dir}/uni2-sprite" ]; then
    printf '%s\n' "${_uni2_script_dir}/uni2-sprite"
    return 0
  fi
  if [ -n "${UNI2_APPIMAGE:-}" ]; then
    if [ -x "${UNI2_APPIMAGE}" ]; then
      printf '%s\n' "${UNI2_APPIMAGE}"
      return 0
    fi
    printf 'error: UNI2_APPIMAGE does not point to an executable: %s\n' "${UNI2_APPIMAGE}" >&2
    return 1
  fi
  local candidates=()
  shopt -s nullglob
  candidates=(
    "${_uni2_script_dir}"/Uni2-ModSprites-Addon-*-x86_64.AppImage
    "${_uni2_script_dir}"/../Uni2-ModSprites-Addon-*-x86_64.AppImage
  )
  shopt -u nullglob
  if [ "${#candidates[@]}" -gt 0 ]; then
    printf '%s\n' "${candidates[0]}"
    return 0
  fi
  if command -v uni2-sprite >/dev/null 2>&1; then
    command -v uni2-sprite
    return 0
  fi
  cat >&2 <<'EOF'
error: could not locate uni2-sprite or the AppImage.
Set UNI2_SPRITE=/path/to/uni2-sprite or UNI2_APPIMAGE=/path/to/Uni2-ModSprites-Addon-<version>-x86_64.AppImage,
place the AppImage next to these scripts, or add uni2-sprite to PATH.
EOF
  return 1
}

uni2_is_appimage() {
  case "$(basename "$1")" in
    *.AppImage|*.appimage) return 0 ;;
    *) return 1 ;;
  esac
}

uni2_run_cli() {
  local cli
  cli="$(uni2_find_cli)" || exit 1
  if uni2_is_appimage "${cli}"; then
    exec "${cli}" cli "$@"
  fi
  exec "${cli}" "$@"
}
