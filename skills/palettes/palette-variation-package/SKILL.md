---
name: palette-variation-package
description: Include an optional palette.pal inside a Type B sprite variation package and understand how the UNI2-IM add-on installs the synthesized game .pal with the .cg.
---

# Palette in a variation package

## Objective

Ship a specific palette alongside rebuilt sprite art so the selected sprites render with the
intended colours instead of the stock `chrNNN.pal`, and understand exactly how the hybrid
UNI2-IM add-on materialises the palette override.

## Prerequisites

- A project with at least one saved sprite edit and validated reconstruction.
- A custom `.pal` (see `custom-palette-project`) or a decision to use the stock palette row 0
  (no `palette_override`, no `palette.pal` in the package).
- Explicit user authorization before installing or overwriting packages.

## Knowledge

- Root cause of colour mismatches: `.cg` images store palette **indices**, and the game resolves
  those indices through `data/chrNNN/chrNNN.pal`, not through the `.cg` embedded palette and not
  through the PNG PLTE table. A PNG can show red clothes while the game shows green if the
  package only replaces the `.cg` and the stock `.pal` maps those indices to green.
- Type B packages use manifest format 2 (legacy format 1 remains readable) and may contain
  `palette.pal` optionally. `variation_build` writes it when `palette_override` is supplied or the
  project has a custom palette; the manifest records `palette: {path: "palette.pal", size, sha256, name}`
  (or `null`). `variation_validate` checks the file exists, matches the manifest size/hash and parses
  with the `.pal` parser.
- The native add-on (`Uni2ModSpritesAddon.dll` + `menu.lua`) materialises the selected package as
  an atomic pair:
  - `sprites/chrNNN.cg` → `UNI2-IM/Mods/data/chrNNN/chrNNN.cg`;
  - when the manifest declares `palette.pal` → synthesized 130-row game palette
    `UNI2-IM/Mods/data/chrNNN/chrNNN.pal` (16-byte header `{0x0000ffff,1,0,130}` plus 130
    identical rows of the package palette with alpha forced to 255) so every stock palette row the
    game selects resolves to the custom colours.
- The add-on only targets `Mods/data/chrNNN/chrNNN.pal`; it never touches `_csel/chrNNN.pal`,
  `_coloredit/chrNNN.pal`, stock game files, `.ha6`, `.pat` or gameplay data, and it does not add
  entries to UNI2-IM's in-game **Palettes** list. UNI2-IM's existing `Mods/data` file override
  layer serves the synthesized `.pal`.
- Pre-existing unmanaged `Mods/data/chrNNN/chrNNN.cg` **or** `.pal` blocks the whole pair
  (`skipped=2`) rather than mixing a managed file with an unmanaged one. Disabling the add-on or
  removing the package deletes only managed files whose hashes still match `state.json`.
- The menu's **Diagnostics** button writes `diagnostics.request`; the native handler starts a
  low-priority background worker thread that exports folder-only diagnostics for the variation to
  `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/` using the original
  palette mode, so the game frame loop is not blocked while the export runs (one export at a time).
  In-game loading, colour rendering, `.pal` pickup, the Diagnostics button and non-blocking
  background export are **not verified** inside the running game here (status *Under
  investigation*). See the manual checklist in [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md).

## MCP Tools

- `palette_write_custom`, `palette_project_info`
- `variation_build`, `variation_validate`, `variation_list`
- `format_inspect_palette`
- `reconstruct_verify`
- `diagnostics_export`

## Procedure

1. Decide whether the variation needs a palette change. If the edited PNGs only use indices whose
   stock `chrNNN.pal` row already matches the intended colours (or the `.pal` is intentionally
   stock), omit `palette_override`; no `.pal` override will be installed.
2. If needed, create or obtain a custom `.pal` and inspect it with `format_inspect_palette`.
   Verify the indices used by your sprites (see diagnostics) map to the expected RGB values.
3. `variation_build` with `palette_override` pointing to the custom `.pal` plus the saved sprite
   edits (or rely on the project custom palette). `palette_override` is also accepted by the CLI
   build command.
4. `variation_validate` on the package; confirm manifest format 2, that the manifest lists
   `palette` with `path: "palette.pal"`, size and SHA-256, and that the file parses.
5. Install only with explicit user confirmation (`variation_install`, `confirm=true`) or stage via
   `inbox/`. Then open `F1 -> Mod -> Sprite Variations`, pick the variation and reload the
   character if it was already loaded.
6. Confirm `state.json` tracks both `.cg` and `.pal` targets, and that
   `Mods/data/chrNNN/chrNNN.pal` has 133136 bytes (header count 130).
7. Optional: use the variation's **Diagnostics** button (or MCP `diagnostics_export` with
   `package_dir`) to inspect index usage and colours.

## Examples

```json
{"name": "variation_build", "arguments": {"project_dir": "/work/project",
  "output_root": "/work/packages", "id": "variant-recolor", "name": "Variant Recolor",
  "palette_override": "/work/out/variant-recolor.pal"}}
```

```json
{"name": "diagnostics_export", "arguments": {"package_dir": "/work/packages/Character/Variant",
  "output_dir": "/work/diagnostics/variant", "palette_mode": "original"}}
```

## Cautions

- A package palette affects every sprite pixel using a changed index; inspect index usage before
  shipping and remember index 0 is always transparent.
- Do not edit stock game `.pal` files; package palettes live inside the variation folder and are
  copied to `Mods/data` only by the add-on.
- Palette alpha is metadata; transparency remains index 0. The synthesized game `.pal` forces
  alpha 255 because the game uses index 0 for transparency.
- A converted/re-exported indexed PNG can look right in an external editor while the game still
  uses the stock `.pal`; either include `palette.pal` in the package or capture the palette on
  bundle import (see `bundle-and-game-transfer`).

## Limitations

- `variation_build` always needs saved sprite edits; palette-only packages are not produced by the
  current CLI or MCP build command.
- Effect blocks and UI2E metadata in an existing custom `.pal` are not preserved byte-exactly when
  the add-on synthesizes the 130-row game `.pal` (the 256-colour row is expanded).
- The `.pal` override covers `data/chrNNN/chrNNN.pal` only; character-select (`_csel`) and
  color-edit (`_coloredit`) palettes are intentionally untouched.
- In-game rendering and pickup of the synthesized `.pal` through UNI2-IM's override layer are
  **not verified** inside the game here (status *Under investigation*); automated tests verify the
  package/hash handling, `.pal` layout and managed-file behavior.

## Error Handling

- Invalid palette path makes `variation_build` fail before creating a package; inspect the `.pal`
  with `format_inspect_palette` first.
- Palette size/hash mismatch or unparsable `palette.pal` fails `variation_validate` (and package
  validation in `assemble_mod.py`); rebuild the package rather than editing hashes.
- Install refusal without `confirm=true` is expected; ask the user.
- If the add-on skips the pair because an unmanaged `Mods/data/chrNNN/chrNNN.cg` or `.pal`
  exists, resolve the conflicting file with the user; the add-on never overwrites unmanaged files.

## Validation

- `variation_validate` reports valid; manifest includes `palette` with matching size/SHA-256.
- `variation_list` reports the installed variation valid.
- After the add-on applies the package: `state.json` records both target paths;
  `Mods/data/chrNNN/chrNNN.pal` is 133136 bytes with header `(65535, 1, 0, 130)` and 130 equal
  rows matching the package palette RGB with alpha 255.
- Manual in-game check (pending): the character renders with the package palette colours, not the
  stock colours, and disabling the variation restores stock appearance after reload.

## References

- [PALETTE_INTEGRATION.md](../../../docs/PALETTE_INTEGRATION.md)
- [DIAGNOSTICS_EXPORT.md](../../../docs/DIAGNOSTICS_EXPORT.md)
- [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md)
- [build-and-install-variation Skill](../../workflows/build-and-install-variation/SKILL.md)
- [bundle-and-game-transfer Skill](../../workflows/bundle-and-game-transfer/SKILL.md)
