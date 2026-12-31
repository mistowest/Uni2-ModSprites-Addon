# scripts/

Scripts for using and verifying Uni2-ModSprites-Addon. None of them touch game files unless a CLI command
explicitly writes to a project or `UNI2-IM/Packs/ModSprites/` target; the Lua examples are read-only.

## Standalone script packs (release assets)

The release workflow publishes two self-contained archives of scripts only, one per platform:

| Release asset | Contents |
|---|---|
| `Uni2-ModSprites-Addon-<version>-scripts-linux.zip` | `scripts/linux/*.sh` + `scripts/lua/*.lua` + README + LICENSE |
| `Uni2-ModSprites-Addon-<version>-scripts-windows.zip` | `scripts/windows/*.ps1` + `scripts/lua/*.lua` + README + LICENSE |

Each pack wraps the official CLI for common tasks (`game-list`, `import-character`, `palette-info`,
`palette-set`, `palette-reset`, `export-bundle`, `import-bundle`, `export-diagnostics`, `build-variation`,
`validate-package`, `install-variation`, `list-packages`, `run-lua`, `tool-info`, plus a raw pass-through
wrapper). On Linux the wrappers can call `uni2-sprite` or the AppImage (`UNI2_SPRITE`, `UNI2_APPIMAGE`, placed
next to the scripts, or on `PATH`); on Windows they call `uni2-sprite.exe` (`UNI2_SPRITE`, next to the scripts,
or on `PATH`). See [linux/README.md](linux/README.md) and [windows/README.md](windows/README.md) for options,
examples and palette workflows.

Build the archives locally with:

```bash
python3 tools/assemble_scripts.py --platform linux --out dist
python3 tools/assemble_scripts.py --platform windows --out dist
```

## Lua examples (`lua/`)

Read-only sandbox scripts usable on both platforms through `uni2-sprite lua run --script ... --project ...` (or
`run-lua.sh` / `run-lua.ps1`):

- `project-summary.lua` — project identity, counts and palette metadata.
- `palette-summary.lua` — palette metadata and used non-transparent index counts across all sprites.
- `list-edited.lua` — saved edited sprites with pixel and unique-colour statistics.

## Development verification

| Script | Purpose |
|---|---|
| `verify.sh` | Configure, build, run CTest and repository/skill validators on Linux/macOS |
| `verify_windows.ps1` | Configure and build with MSVC, run CTest and Python checks on Windows |

### verify.sh

```bash
scripts/verify.sh                 # builds into ./build
BUILD_DIR=build-check scripts/verify.sh
```

Requires CMake, a C++17 compiler and Python 3. If GTK 3 development files are present, the editor target is
built/kept as configured by CMake.

### verify_windows.ps1

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify_windows.ps1
```

Requires Visual Studio (Desktop development with C++) and Python 3. Mirrors the Windows CI job.

## Other tools

- `tools/assemble_scripts.py` — build the standalone Linux/Windows script packs
- `tools/assemble_mod.py`, `tools/build_mod.ps1`, `tools/verify_addon.py` — native add-on verification, Mod assembly and full Windows Mod build
- `tools/generate_knowledge.py`, `tools/generate_docs.py`, `tools/generate_skills.py` — regenerate docs/Skills
- `tools/validate_skills.py`, `tools/check_repo.py` — validators run in CI
- `packaging/build_appimage.sh` — Linux AppImage bundle

## Documentation

- [BUILDING.md](../docs/BUILDING.md) — builds, AppImage, Windows packaging and script packs
- [PALETTE_INTEGRATION.md](../docs/PALETTE_INTEGRATION.md) — palette formats, project palette commands and UNI2-IM integration
- [MCP_INSTALLATION.md](../docs/MCP_INSTALLATION.md) — MCP clients and AppImage dispatch
- [SKILLS_GUIDE.md](../docs/SKILLS_GUIDE.md) — Skills for agents and people
