---
name: assemble-mod-inbox
description: Collect validated character packages from inbox/ and assemble the native UNI2-IM Mod with its add-on and Palettes entries.
---

# Assemble the Mod from inbox packages

## Objective

Combine the hybrid UNI2-IM add-on with any number of modified character packages dropped into `inbox/`,
producing a staged `UNI2-IM/Addons/Uni2-ModSprites-Addon/` + `UNI2-IM/Packs/ModSprites/...` folder, generated
selectable `UNI2-IM/Palettes/<Character>/<Variation>.pal` files and optional zip.

## Prerequisites

- Python 3 (and optionally a built `uni2-sprite` binary for authoritative package validation).
- The staged Win32 add-on directory containing `addon.ini`, `menu.lua` and `Uni2ModSpritesAddon.dll` (built
  with the `uni2_modsprites_addon` CMake target or `tools/build_mod.ps1`, then verified with
  `tools/verify_addon.py`).
- Valid Type B packages placed in `inbox/` as folders or zips.

## Knowledge

- `tools/assemble_mod.py` validates each package (manifest format 1 or 2, safety flags, allowed target
  `data/chrNNN/chrNNN.cg` only, relative paths, sizes, SHA-256, sprite metadata against `.cg` bounds; format 2
  rejects PNG files and unknown sprite fields; plus `uni2-sprite package validate` when `--cli` is given), refuses
  invalid input without creating output, compiles valid input to format 2, stages
  `<out>/UNI2-IM/Packs/ModSprites/<Character>/<Variation>/` (`manifest.json`, `sprites/chrNNN.cg`, optional
  `palette.pal`), generates `<out>/UNI2-IM/Palettes/<Character>/<Variation>.pal` (1176-byte counted UNI2-IM
  palette from `palette.pal` or the `.cg` embedded palette; identical existing palettes adopted, unrelated or
  modified `.pal` collisions block the package and are preserved), and copies the staged add-on files into
  `<out>/UNI2-IM/Addons/Uni2-ModSprites-Addon/`.
- It writes `BUILD_INFO.json` with add-on file hashes and package metadata. It ships no UNI2-IM runtime binaries
  and never replaces or patches UNI2-IM files.
- Existing staged folders are skipped unless `--overwrite` is passed; `--overwrite` refreshes only generated
  palettes carrying the add-on marker/name, never unrelated `.pal` files. `--allow-empty` creates a base Mod with
  no packages; `--require-packages` fails if none are found.
- Package `.cg` files are never copied over the game's `data/` folder or into `UNI2-IM/Mods/` by the build;
  the add-on scans `Packs/ModSprites/`, writes `catalog.json`/`status.json`, generates/refreshes selectable
  palettes under `Palettes/<Character>/`, preloads the selected battle archive on a worker thread, and in
  battle swaps it in memory through a per-side shadow palette owner when its generated palette is selected
  locally in the normal in-game palette menu. Selection, character select, lobby and picker previews stay
  original, and optional package `csel`/`ava` archives are validated but never materialized. The
  `F1 -> Mod` **Sprite Variations — Status** window (`menu.lua`) is a status/diagnostics view plus
  **Enabled**/**Refresh packages** controls. Fact `workflow-mod-assembly`.

## MCP Tools

- `variation_validate` — validate a package before/after staging
- `sprite_list`, `sprite_info` — inspect a project's saved edits when preparing a package
- `variation_build` — create packages from a project
- `knowledge_get_format` — read package format fact

## Procedure

1. Build each variation package from its project (`variation_build` / `uni2-sprite build`) and validate it.
2. Copy the package folder (or a zip containing it) into `inbox/`. Never copy game files directly.
3. Build and verify the hybrid add-on (`uni2_modsprites_addon` target; `python tools/verify_addon.py <dll>`),
   confirming `addon.ini`, `menu.lua` and `Uni2ModSpritesAddon.dll` are staged.
4. Run the assembler locally:
   `python3 tools/assemble_mod.py --addon-dir build-addon/dist/Uni2-ModSprites-Addon --inbox inbox --out dist/Uni2-ModSprites-Addon --cli build/uni2-sprite --zip dist/Uni2-ModSprites-Addon.zip`
   (Windows full Mod: `tools/build_mod.ps1` builds the Win32 add-on, verifies it and calls the assembler).
5. Read the summary: number of packages staged, skipped, warnings (empty output, missing add-on).
6. Verify with `uni2-sprite package list --root dist/Uni2-ModSprites-Addon/UNI2-IM` (older CLI builds scan
   `Palettes/`; check the staged `Packs/ModSprites/` tree and `BUILD_INFO.json` when using the new layout) and
   inspect `BUILD_INFO.json`.
7. To remove a variation, delete its folder from `inbox/`, delete the output folder (or use a fresh `--out`),
   and rebuild.

## Examples

```bash
# Validate + stage a single package directly (no inbox copy)
python3 tools/assemble_mod.py --addon-dir build-addon/dist/Uni2-ModSprites-Addon \
  --variants "/work/packages/Character/Variant" \
  --out dist/Uni2-ModSprites-Addon --cli build/uni2-sprite --zip dist/Uni2-ModSprites-Addon.zip

# Full Windows Mod (Win32 add-on + inbox packages)
powershell -ExecutionPolicy Bypass -File tools\build_mod.ps1 -Uni2SpriteCli build\Release\uni2-sprite.exe
```

## Cautions

- Do not use `--overwrite` blindly; it replaces staged variations and add-on files in the output folder only.
- An output without the add-on files is rejected by the assembler; report any verification failure instead of
  distributing it.
- The Mod is not standalone: users must extract it over an existing UNI2-IM installation in the game folder.
- In-game loading/selection remains unverified until manually tested on Windows with the real game.

## Limitations

- In-game behaviour of the assembled Mod has **not been verified** in this environment (status *Under investigation*).

- The assembler never builds the Windows UNI2-IM project or patches UNI2-IM binaries; the add-on DLL is built
  by the `uni2_modsprites_addon` target (MSVC on Windows via `tools/build_mod.ps1` / the GitHub Actions `Mod`
  job, or MinGW i686 for a verified cross-build).
- A `.pat` asset in a package is rejected by `tools/assemble_mod.py`; only `.cg` sprite targets are accepted.
- Legacy format 1 packages (with edited PNGs) are accepted as input and compiled to format 2; the assembler
  refuses `.png` files under `UNI2-IM/Packs/ModSprites/` and `UNI2-IM/Palettes/`.
- The Mod does not include variation packages from the repository (no game assets); it ships only the hybrid
  add-on and whatever valid packages are in `inbox/` at build time.

## Error Handling

- Invalid package: the assembler prints errors and aborts before creating the output; fix the package.
- Missing or malformed add-on directory: build the `uni2_modsprites_addon` target and pass `--addon-dir`;
  `tools/verify_addon.py` reports export/import problems.
- Existing variation skipped: use a new `--out` or `--overwrite` with consent.

## Validation

- Assembler exits 0 and prints the staged count; `BUILD_INFO.json` lists every package with source and hash,
  generated palette records and the add-on manifest/PE info.
- Every staged `manifest.json` has `"format": 2`; each valid package has one generated `.pal` under
  `<out>/UNI2-IM/Palettes/<Character>/`; no `.png` exists under `<out>/UNI2-IM/Packs/ModSprites/` or
  `<out>/UNI2-IM/Palettes/`.
- Unzip to a scratch folder and confirm
  `UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}`,
  `UNI2-IM/Packs/ModSprites/<Character>/<Variation>/...` and `UNI2-IM/Palettes/<Character>/<Variation>.pal`.
- Manual load check (pending): UNI2-IM log shows the add-on initialized; `F1 -> Mod -> Sprite Variations — Status`
  lists packages/palettes/battle variants from `catalog.json`/`status.json`; selecting the generated palette in
  the normal in-game palette menu activates the variation and a battle shows a preloaded shadow owner without any
  `.cg` appearing under `Mods/`.

## References

- [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md)
- [inbox/README.md](../../../inbox/README.md)
- [tools/assemble_mod.py](../../../tools/assemble_mod.py)
- [tools/build_mod.ps1](../../../tools/build_mod.ps1)
- [tools/verify_addon.py](../../../tools/verify_addon.py)
