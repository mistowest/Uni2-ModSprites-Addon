# Uni2-ModSprites-Addon scripts (Linux)

Small Bash wrappers around the `uni2-sprite` CLI for common project, palette, bundle, diagnostics,
variation-package and Lua-inspection tasks. They only forward arguments to the official CLI (and never modify
game files); add `--json` for machine-readable output.

## Requirements

- Linux x86_64 with `bash`.
- One of: the `uni2-sprite` binary, or the Linux AppImage (`Uni2-ModSprites-Addon-<version>-x86_64.AppImage`).

The wrappers locate the tool in this order:

1. `UNI2_SPRITE=/path/to/uni2-sprite` (or an AppImage path; `.AppImage` files are called with `cli`).
2. `uni2-sprite` next to these scripts (or in the parent directory).
3. `UNI2_APPIMAGE=/path/to/Uni2-ModSprites-Addon-<version>-x86_64.AppImage`.
4. `Uni2-ModSprites-Addon-*-x86_64.AppImage` next to these scripts (or in the parent directory).
5. `uni2-sprite` on `PATH`.

```bash
# Example: use the release AppImage without extracting it
export UNI2_APPIMAGE="$HOME/Downloads/Uni2-ModSprites-Addon-0.1.0-x86_64.AppImage"
./tool-info.sh
```

If the executable bit was lost while extracting, run `chmod +x *.sh`.

## Scripts

| Script | CLI command | Purpose |
|---|---|---|
| `uni2-sprite.sh` | any | Pass-through wrapper for raw CLI arguments |
| `tool-info.sh` | `version --json` | Show the resolved tool path and version |
| `game-list.sh` | `game list` | Discover character folders (read-only) |
| `import-character.sh` | `game import` | Import a stock character into a project (read-only on the game) |
| `palette-info.sh` | `palette info` | Show the active project palette |
| `palette-set.sh` | `palette set` | Attach a 1024-byte custom `.pal` to a project |
| `palette-reset.sh` | `palette reset` | Return to the stock/embedded palette |
| `export-bundle.sh` | `bundle export` | Export editable PNG bundles (`directory`, `zip`, `tar`, `tar.gz`) |
| `import-bundle.sh` | `bundle import` | Validate/re-import edited PNGs (`--dry-run` supported) |
| `export-diagnostics.sh` | `diagnostics export` | Export the AI-oriented palette-index diagnostics package |
| `build-variation.sh` | `build` | Build a validated Type B variation package |
| `validate-package.sh` | `package validate` | Validate a Type B package (read-only) |
| `install-variation.sh` | `package install` | Install a package under `UNI2-IM/Packs/ModSprites/<Character>/<Variation>/` |
| `list-packages.sh` | `package list` | List installed packages under a UNI2-IM root |
| `run-lua.sh` | `lua run` | Run a sandboxed, read-only Lua inspection script |

Every wrapper accepts `--help` for its full usage line and forwards all other arguments to the CLI.

## Examples

```bash
# Import Enkidu from the game folder into a project
./import-character.sh --root "/path/to/UNDER NIGHT IN-BIRTH II Sys Celes" \
  --character chr017 --out "$HOME/projects/enkidu" --json

# Palettes
./palette-info.sh --project "$HOME/projects/enkidu" --json
./palette-set.sh --project "$HOME/projects/enkidu" --pal "$HOME/palettes/custom.pal" --json
./palette-reset.sh --project "$HOME/projects/enkidu" --json

# Bundles and diagnostics
./export-bundle.sh --project "$HOME/projects/enkidu" --out "$HOME/bundles/enkidu.zip" --format zip
./import-bundle.sh --project "$HOME/projects/enkidu" --bundle "$HOME/bundles/enkidu.zip" --dry-run
./export-diagnostics.sh --project "$HOME/projects/enkidu" \
  --out "$HOME/Downloads/Enkidu_Diagnostics" --lang pt-BR --zip --json

# Variation package and install
./build-variation.sh --project "$HOME/projects/enkidu" --out "$HOME/packages" \
  --id enkidu-hat --name "Enkidu Hat" --json
./validate-package.sh --package "$HOME/packages/chr017/enkidu-hat" --json
./install-variation.sh --package "$HOME/packages/chr017/enkidu-hat" \
  --root "/path/to/game/UNI2-IM" --json

# Lua sandbox examples (read-only)
./run-lua.sh --project "$HOME/projects/enkidu" --script lua/project-summary.lua
./run-lua.sh --project "$HOME/projects/enkidu" --script lua/palette-summary.lua
./run-lua.sh --project "$HOME/projects/enkidu" --script lua/list-edited.lua

# Raw CLI pass-through
./uni2-sprite.sh package list --root "/path/to/game/UNI2-IM" --json
```

## Bundled Lua examples (`lua/`)

- `project-summary.lua` — project identity, sprite/edit counts and active palette metadata.
- `palette-summary.lua` — active palette metadata plus used non-transparent indices and pixel counts across all
  sprites.
- `list-edited.lua` — saved edited sprite IDs with dimensions, opaque/transparent counts and unique colours.

The Lua sandbox exposes read-only helpers (`app.project`, `app.sprites`, `app.edited`, `app.palette`,
`app.sprite_stats`, `log`, `fail`) and has no `os`, `io`, `package`, `debug`, network or file-write access.

## Documentation

Full documentation, palette formats, MCP setup and Skills ship in the release archives and in the project
repository: <https://github.com/mistowest/Uni2-ModSprites-Addon> (see `docs/BUILDING.md`,
`docs/PALETTE_INTEGRATION.md`, `docs/MCP_INSTALLATION.md`, `docs/SKILLS_GUIDE.md`).
