# Uni2-ModSprites-Addon scripts (Windows)

Small PowerShell wrappers around `uni2-sprite.exe` for common project, palette, bundle, diagnostics,
variation-package and Lua-inspection tasks. They only forward arguments to the official CLI (and never modify
game files); add `--json` for machine-readable output. They work with Windows PowerShell 5.1 and PowerShell 7.

## Requirements

- Windows x64 with PowerShell 5.1+.
- `uni2-sprite.exe` from the Windows release archive (or a source build).

The wrappers locate the tool in this order:

1. `UNI2_SPRITE=C:\path\to\uni2-sprite.exe` (environment variable).
2. `uni2-sprite.exe` next to these scripts, in the parent directory, or in the current directory.
3. `uni2-sprite.exe` on `PATH`.

If you extract the script pack next to the uncompressed `windows-x64` archive contents, the wrappers find
`uni2-sprite.exe` automatically. Otherwise set the environment variable once per session:

```powershell
$env:UNI2_SPRITE = "C:\path\to\uni2-sprite.exe"
powershell -ExecutionPolicy Bypass -File .\tool-info.ps1
```

## Scripts

| Script | CLI command | Purpose |
|---|---|---|
| `uni2-sprite.ps1` | any | Pass-through wrapper for raw CLI arguments |
| `tool-info.ps1` | `version --json` | Show the resolved tool path and version |
| `game-list.ps1` | `game list` | Discover character folders (read-only) |
| `import-character.ps1` | `game import` | Import a stock character into a project (read-only on the game) |
| `palette-info.ps1` | `palette info` | Show the active project palette |
| `palette-set.ps1` | `palette set` | Attach a 1024-byte custom `.pal` to a project |
| `palette-reset.ps1` | `palette reset` | Return to the stock/embedded palette |
| `export-bundle.ps1` | `bundle export` | Export editable PNG bundles (`directory`, `zip`, `tar`, `tar.gz`) |
| `import-bundle.ps1` | `bundle import` | Validate/re-import edited PNGs (`--dry-run` supported) |
| `export-diagnostics.ps1` | `diagnostics export` | Export the AI-oriented palette-index diagnostics package |
| `build-variation.ps1` | `build` | Build a validated Type B variation package |
| `validate-package.ps1` | `package validate` | Validate a Type B package (read-only) |
| `install-variation.ps1` | `package install` | Install a package under `UNI2-IM/Packs/ModSprites/<Character>/<Variation>/` |
| `list-packages.ps1` | `package list` | List installed packages under a UNI2-IM root |
| `run-lua.ps1` | `lua run` | Run a sandboxed, read-only Lua inspection script |

Every wrapper accepts `--help` for its full usage line and forwards all other arguments to the CLI.

## Examples

```powershell
# Import Enkidu from the game folder into a project
.\import-character.ps1 --root "C:\Program Files (x86)\Steam\steamapps\common\UNDER NIGHT IN-BIRTH II Sys Celes" `
  --character chr017 --out "$HOME\projects\enkidu" --json

# Palettes
.\palette-info.ps1 --project "$HOME\projects\enkidu" --json
.\palette-set.ps1 --project "$HOME\projects\enkidu" --pal "$HOME\palettes\custom.pal" --json
.\palette-reset.ps1 --project "$HOME\projects\enkidu" --json

# Bundles and diagnostics
.\export-bundle.ps1 --project "$HOME\projects\enkidu" --out "$HOME\bundles\enkidu.zip" --format zip
.\import-bundle.ps1 --project "$HOME\projects\enkidu" --bundle "$HOME\bundles\enkidu.zip" --dry-run
.\export-diagnostics.ps1 --project "$HOME\projects\enkidu" `
  --out "$HOME\Downloads\Enkidu_Diagnostics" --lang pt-BR --zip --json

# Variation package and install
.\build-variation.ps1 --project "$HOME\projects\enkidu" --out "$HOME\packages" `
  --id enkidu-hat --name "Enkidu Hat" --json
.\validate-package.ps1 --package "$HOME\packages\chr017\enkidu-hat" --json
.\install-variation.ps1 --package "$HOME\packages\chr017\enkidu-hat" `
  --root "C:\path\to\game\UNI2-IM" --json

# Lua sandbox examples (read-only)
.\run-lua.ps1 --project "$HOME\projects\enkidu" --script lua\project-summary.lua
.\run-lua.ps1 --project "$HOME\projects\enkidu" --script lua\palette-summary.lua
.\run-lua.ps1 --project "$HOME\projects\enkidu" --script lua\list-edited.lua

# Raw CLI pass-through
.\uni2-sprite.ps1 package list --root "C:\path\to\game\UNI2-IM" --json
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
