# Building

Uni2-ModSprites-Addon is a C++17/CMake project. The core, CLI, audit tool and MCP servers build everywhere
CMake, a C++17 compiler and Python 3 (optional, for `uni2-mod`) are available. The desktop editor has two
frontends: GTK 3 on Linux and Win32/GDI on Windows.

## Requirements

| Component | Linux | Windows |
|---|---|---|
| Compiler | GCC or Clang with C++17 | MSVC 2019+ (x86/x64) or MinGW i686 |
| Build system | CMake ≥ 3.16, Ninja or Make | CMake ≥ 3.16, Visual Studio generator |
| Editor UI | `gtk+-3.0` development files (`libgtk-3-dev`, pkg-config) | Win32 libraries (gdi32, comctl32, comdlg32, ole32, shell32, uuid) |
| Optional | Python 3 (mod assembly, scripts), `tests/integration` tools | Python 3 |
| Tests | CTest (built automatically when not cross-compiling) | CTest |
| AppImage | `packaging/build_appimage.sh`, curl, linuxdeploy, appimagetool | — |
| Mod build | Win32 add-on cross-build (MinGW i686) + assembly (`tools/assemble_mod.py`) | Visual Studio C++ x86 tools, Python 3, CMake |

Third-party sources are vendored: `lodepng` and Lua 5.4. Lua can be disabled with `-DUNI2_SPRITE_ENABLE_LUA=OFF`.

## Linux

```bash
sudo apt-get install build-essential cmake ninja-build pkg-config libgtk-3-dev python3
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/uni2-sprite --help
./build/uni2-sprite-editor
```

If GTK 3 is missing, CMake prints a warning and skips `uni2-sprite-editor` while still building the CLI, audit
tool, MCP servers and libraries. Without Lua, automation commands/tools report the feature as unavailable.

### Tests

`ctest` runs three test suites:

1. `unit` — formats, image round-trip, project/import rules, Lua, editor model and the hybrid add-on logic
   (`addon_apply_variation`, `addon_catalog_and_none_selector`, `addon_menu_lua_contract`: package selection,
   catalog, managed overrides, unmanaged-file protection and Lua menu behavior).
2. `integration` — end-to-end project, reconstruction and package tests on synthetic fixtures.
3. `mcp` — JSON-RPC tool server (schemas, framing, tools, audit log, sandbox, error handling).

Tests use synthetic fixtures in `tests/fixtures/synthetic/` (regenerate with
`python3 tests/fixtures/make_fixtures.py tests/fixtures/synthetic`). No game files are needed.

### AppImage

`packaging/build_appimage.sh [BUILD_DIR] [OUTPUT_DIR]` bundles the GTK 3 editor plus `uni2-sprite`,
`uni2-sprite-audit`, `uni2-mcp` and domain servers into a single AppImage. The script downloads linuxdeploy, the
linuxdeploy GTK plugin and appimagetool into a cache directory on first use; the release/CI workflows run it on
Ubuntu 22.04. See `packaging/uni2-modsprites-addon.desktop`, the `packaging/AppRun` dispatcher and the generated
icon.

The AppImage opens the editor with no arguments and can also run the bundled CLI, audit tool and MCP servers
directly (the dispatcher loads the bundled environment without extracting):

```bash
./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage              # GTK 3 editor
./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage cli --help   # uni2-sprite
./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage audit --help # uni2-sprite-audit
./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage mcp --list-tools
./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage uni2-mcp-variations --list-tools
./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage --help       # dispatcher usage

# Full AppDir (also exposes usr/share/doc/uni2-modsprites-addon/{docs,skills,knowledge,characters})
./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage --appimage-extract
```

The AppImage defaults the GTK editor to dark mode when the desktop reports no color-scheme preference; use
`View -> Dark mode` or `UNI2_UI_THEME=dark|light` to change it (see [EDITOR_GUIDE.md](EDITOR_GUIDE.md)).

### Script packs (Linux and Windows)

The release workflow also publishes standalone script-only archives:
`Uni2-ModSprites-Addon-<version>-scripts-linux.zip` and `Uni2-ModSprites-Addon-<version>-scripts-windows.zip`.
They contain `scripts/linux/*.sh` or `scripts/windows/*.ps1`, the shared read-only Lua examples from `scripts/lua/`,
the platform README and `LICENSE`; no binaries or game files. The wrappers forward arguments to `uni2-sprite` /
`uni2-sprite.exe` (Linux wrappers also call the AppImage with `cli`) and locate the tool through `UNI2_SPRITE`,
`UNI2_APPIMAGE`, the script directory/parent, or `PATH`. Example tasks: character import, palette info/set/reset,
bundle export/import, diagnostics export, variation build/validate/install, package listing and `lua run` with the
bundled examples. See [scripts/README.md](../scripts/README.md) plus `scripts/linux/README.md` and
`scripts/windows/README.md`.

Build both locally with:

```bash
python3 tools/assemble_scripts.py --platform linux --out dist
python3 tools/assemble_scripts.py --platform windows --out dist
```

CI smoke-tests the Bash wrappers against a synthetic project and the PowerShell wrappers on Windows; the release
workflow uploads the zips with the Windows and Linux artifacts.

## Windows (MSVC, recommended)

```powershell
cmake -S . -B build -A x64 -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
build\Release\uni2-sprite.exe --help
build\Release\uni2-sprite-editor.exe
```

This produces `uni2-sprite-editor.exe` (Win32/GDI GUI, `file name` `uni2-sprite-editor.exe`), `uni2-sprite.exe`,
`uni2-sprite-audit.exe`, `uni2-mcp.exe` and the eleven `uni2-mcp-<domain>.exe` servers. The x64 configure skips the
`uni2_modsprites_addon` target because the UNI2-IM add-on is an x86-only PE32 DLL; build it separately with
`-A Win32` (see [MOD_BUILDING.md](MOD_BUILDING.md)). The GitHub Actions `Release` workflow packs these into
`Uni2-ModSprites-Addon-<version>-windows-x64.zip`.

### Windows cross-build with MinGW i686

For cross-compiling 32-bit PE executables from Linux, `cmake/toolchain-mingw-i686.cmake` is included. Example
with a MinGW i686 toolchain (GCC/G++ plus windres):

```bash
cmake -S . -B build-windows -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw-i686.cmake \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-windows
```

The cross-build produces PE32 console tools and a Win32 GUI editor (`uni2-sprite-editor.exe`) with tests skipped.
Binaries cross-compiled locally have not been executed on Windows; the MSVC CI job is the reference runtime
check. The Win32 path also works with MSVC.

## Building the Mod

See [MOD_BUILDING.md](MOD_BUILDING.md):

- `cmake --build build --target uni2-mod` builds the hybrid add-on when the `uni2_modsprites_addon` target is
  available (32-bit Windows/x86 configure) or uses `-DUNI2_MOD_ADDON_DIR=<staged dir>`, then assembles packages
  from `inbox/` with `tools/assemble_mod.py`.
- `tools/build_mod.ps1` builds the Win32 add-on DLL (`addon.ini`, `menu.lua`, DLL), verifies it with
  `tools/verify_addon.py` and assembles the complete Mod on Windows.
- `.github/workflows/release.yml` builds the Windows `.exe` bundle, Linux AppImage and Mod, and publishes them
  as a GitHub Release on tags `v*`.

## Other build options

| CMake option | Default | Effect |
|---|---|---|
| `UNI2_SPRITE_BUILD_GUI` | `ON` | build the desktop frontend (GTK 3 / Win32) |
| `UNI2_SPRITE_BUILD_TESTS` | `ON` | build CTest targets on native builds |
| `UNI2_SPRITE_ENABLE_LUA` | `ON` | embed sandboxed Lua 5.4 automation |
| `UNI2_MOD_INBOX` | `<repo>/inbox` | inbox folder for `uni2-mod` |
| `UNI2_MOD_OUTPUT` | `<build>/mod/Uni2-ModSprites-Addon` | Mod output folder |
| `UNI2_MOD_VARIANTS` | empty | extra package path for `uni2-mod` |
| `UNI2_MOD_ADDON_DIR` | empty | staged add-on directory (`addon.ini`, `menu.lua`, `Uni2ModSpritesAddon.dll`) for `uni2-mod` |
| `UNI2_MOD_OVERWRITE` | `OFF` | replace existing variations in the Mod output |

Example minimal build (CLI + MCP only):

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DUNI2_SPRITE_BUILD_GUI=OFF -DUNI2_SPRITE_BUILD_TESTS=OFF
cmake --build build
```

## Installed layout

`cmake --install build --prefix <prefix>` installs `uni2-sprite`, `uni2-sprite-audit`, `uni2-mcp`, the domain
servers and (if built) `uni2-sprite-editor` into `<prefix>/bin`.

## Adding the source identity

The project name is **Uni2-ModSprites-Addon** (CMake `project(Uni2-ModSprites-Addon)`, `kProjectName` in
`src/core/include/sprite/Version.h`, generator string in JSON files). Executable names remain `uni2-sprite`,
`uni2-sprite-editor`, `uni2-sprite-audit` and `uni2-mcp*` for command-line compatibility. Author: **MrWest**.
