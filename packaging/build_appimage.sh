#!/usr/bin/env bash
# Builds the Linux AppImage of Uni2-ModSprites-Addon (GTK 3 desktop editor plus
# the CLI, audit tool and unified MCP server).
#
# Requirements: a Release build directory with uni2-sprite-editor, uni2-sprite,
# uni2-sprite-audit and uni2-mcp, plus curl, file, patchelf, desktop-file-utils
# and GTK 3 runtime libraries. linuxdeploy, the linuxdeploy GTK plugin and
# appimagetool are downloaded into a cache directory when not already present.
#
# Usage: packaging/build_appimage.sh [BUILD_DIR] [OUTPUT_DIR]
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "${script_dir}/.." && pwd)"
build_dir="${1:-${repo_root}/build}"
out_dir="${2:-${repo_root}/dist}"
version="$(sed -n 's/.*constexpr const char\* kVersion = "\(.*\)";/\1/p' "${repo_root}/src/core/include/sprite/Version.h")"
version="${version:-0.2.0}"

tools_dir="${UNI2_APPIMAGE_TOOLS:-${XDG_CACHE_HOME:-${HOME}/.cache}/uni2-modsprites-addon-appimage}"
mkdir -p "${tools_dir}" "${out_dir}"

for exe in uni2-sprite-editor uni2-sprite uni2-sprite-audit uni2-mcp; do
  if [ ! -x "${build_dir}/${exe}" ]; then
    echo "error: missing executable ${build_dir}/${exe}; build the project with -DCMAKE_BUILD_TYPE=Release first" >&2
    exit 1
  fi
done

download() {
  local dest="$1" url="$2"
  if [ ! -s "${dest}" ]; then
    echo "downloading $(basename "${dest}")"
    curl -fsSL --retry 3 -o "${dest}" "${url}"
  fi
  chmod +x "${dest}" 2>/dev/null || true
}

linuxdeploy="${LINUXDEPLOY:-${tools_dir}/linuxdeploy-x86_64.AppImage}"
appimagetool="${APPIMAGETOOL:-${tools_dir}/appimagetool-x86_64.AppImage}"
gtk_plugin="${tools_dir}/linuxdeploy-plugin-gtk.sh"

download "${linuxdeploy}" "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage"
if [ ! -s "${gtk_plugin}" ]; then
  curl -fsSL --retry 3 -o "${gtk_plugin}" \
    "https://raw.githubusercontent.com/linuxdeploy/linuxdeploy-plugin-gtk/master/linuxdeploy-plugin-gtk.sh"
  chmod +x "${gtk_plugin}"
fi
if [ ! -s "${appimagetool}" ]; then
  curl -fsSL --retry 3 -o "${appimagetool}" \
    "https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage" \
    || curl -fsSL --retry 3 -o "${appimagetool}" \
      "https://github.com/AppImage/AppImageKit/releases/download/continuous/appimagetool-x86_64.AppImage"
  chmod +x "${appimagetool}"
fi

export APPIMAGE_EXTRACT_AND_RUN=1
export DEPLOY_GTK_VERSION=3
export LDAI_OUTPUT=""
export PATH="${tools_dir}:${PATH}"

work_dir="${out_dir}/appimage-work"
rm -rf "${work_dir}"
mkdir -p "${work_dir}"
appdir="${work_dir}/AppDir"

args=(
  --appdir "${appdir}"
  --plugin gtk
  -d "${repo_root}/packaging/uni2-modsprites-addon.desktop"
  -i "${repo_root}/packaging/uni2-modsprites-addon.png"
  -e "${build_dir}/uni2-sprite-editor"
  -e "${build_dir}/uni2-sprite"
  -e "${build_dir}/uni2-sprite-audit"
  -e "${build_dir}/uni2-mcp"
)
for domain in projects formats sprites animations palettes reconstruction characters variations bundles scripts knowledge; do
  if [ -x "${build_dir}/uni2-mcp-${domain}" ]; then
    args+=(-e "${build_dir}/uni2-mcp-${domain}")
  fi
done

"${linuxdeploy}" "${args[@]}"

# linuxdeploy's GTK hook falls back to the light Adwaita variant when the
# desktop reports no color-scheme preference (common on Cinnamon/XFCE). Default
# to dark in that case; an explicit light preference still selects Adwaita:light.
gtk_hook="${appdir}/apprun-hooks/linuxdeploy-plugin-gtk.sh"
if [ ! -f "${gtk_hook}" ]; then
  echo "error: linuxdeploy did not generate ${gtk_hook}" >&2
  exit 1
fi
sed -i '/^[[:space:]]*\*)/s/GTK_THEME_VARIANT="light"/GTK_THEME_VARIANT="dark"/' "${gtk_hook}"
if ! grep -q '^[[:space:]]*\*)[[:space:]]*GTK_THEME_VARIANT="dark"' "${gtk_hook}"; then
  echo "error: could not set the AppImage default GTK theme variant to dark" >&2
  exit 1
fi

# Provide a dispatcher entry point: no arguments opens the editor, while
# `cli`, `audit`, `mcp` and `uni2-*` run the bundled tools without extraction.
cp "${repo_root}/packaging/AppRun" "${appdir}/AppRun"
chmod +x "${appdir}/AppRun"
"${appdir}/AppRun" --help >/dev/null
"${appdir}/AppRun" cli version >/dev/null
"${appdir}/AppRun" mcp --list-tools >/dev/null

# Include project documentation and licences in the bundle for offline reading.
doc_dir="${appdir}/usr/share/doc/uni2-modsprites-addon"
mkdir -p "${doc_dir}"
for file in README.md README.pt-BR.md README.es.md LICENSE THIRD_PARTY_NOTICES.md; do
  [ -f "${repo_root}/${file}" ] && cp "${repo_root}/${file}" "${doc_dir}/"
done
[ -d "${repo_root}/docs" ] && cp -r "${repo_root}/docs" "${doc_dir}/docs"
[ -d "${repo_root}/knowledge" ] && cp -r "${repo_root}/knowledge" "${doc_dir}/knowledge"
[ -d "${repo_root}/characters" ] && cp -r "${repo_root}/characters" "${doc_dir}/characters"
[ -d "${repo_root}/skills" ] && cp -r "${repo_root}/skills" "${doc_dir}/skills"

output="${out_dir}/Uni2-ModSprites-Addon-${version}-x86_64.AppImage"
rm -f "${output}"
ARCH=x86_64 "${appimagetool}" --no-appstream "${appdir}" "${output}"
echo "AppImage: ${output}"
sha256sum "${output}" || true
