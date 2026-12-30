---
name: build-and-install-variation
description: Build, validate and (with confirmation) install a Type B sprite variation package for the UNI2-IM add-on workflow.
---

# Build and install a variation package

## Objective

Package saved sprite edits as a Type B variation and make it available to the hybrid UNI2-IM add-on safely.

## Prerequisites

- A project with at least one saved edited sprite, verified with `reconstruct_verify`.
- A UNI2-IM installation folder with the `Uni2-ModSprites-Addon` add-on installed (for in-game use).
- Explicit user authorization before any install/overwrite.

## Knowledge

- A Type B package is `manifest.json` (`kind: "uni2-sprite-variant"`, format 2) + `sprites/chrNNN.cg`
  (full rebuilt archive) + optional `palette.pal`; `sprites[]` lists edited sprites as metadata
  `{id, width, height}`. Legacy format 1 packages with edited indexed PNGs remain readable; `tools/assemble_mod.py`
  compiles format 1 or 2 input to format 2. Fact `format-variant-package`.
- `variation_validate` checks schema, allowed targets (`data/chrNNN/chrNNN.cg` only for the add-on workflow), safe
  relative paths, sizes/hashes, archive parse and sprite metadata (`id`/`width`/`height` against `.cg` bounds).
  Format 2 rejects `.png` files, unknown sprite fields and unexpected package files; legacy format 1 also verifies
  the PNG hash/decode/pixel round-trip.
- `variation_install` copies to `<UNI2-IM>/Palettes/<Character>/<Variation>/`, requires `confirm=true`,
  backs up an existing variation before replacing, and never touches game `data/`.
- The hybrid add-on (`UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}`,
  UNI2-IM add-on API v7 + Lua UI API) scans `UNI2-IM/Palettes/`, writes `catalog.json`, and materialises the
  selected package's `.cg` into `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` with managed-file tracking in
  `state.json`. When the manifest declares `palette.pal`, it validates it, synthesizes the 130-row game
  `.pal` and installs it atomically as a pair at `UNI2-IM/Mods/data/chrNNN/chrNNN.pal`; unmanaged `.cg` or
  `.pal` files block both (`skipped=2`). The **Sprite Variations** window in `F1 -> Mod` lists packages per
  character from `catalog.json` with **Use** / **Use none (vanilla)** / **Auto** / **None** / enable/refresh
  controls plus a per-variation **Diagnostics** button; it writes `Enabled`/`Variation` under section
  `Addon.uni2-modsprites-addon` plus `apply.request` / `rescan.request`, and `diagnostics.request` for
  diagnostics exports. The native `OnFrame` callback polls those requests (~400 ms) and applies changes live,
  so no game restart is required (reload the character if already loaded). Diagnostics exports run on a
  low-priority background worker thread (one at a time) and report completion through the log/toast without
  blocking the game frame loop. Empty `Variation` auto-applies only when exactly one valid package exists
  for a character; `none` applies nothing; multiple packages use comma/semicolon/pipe selectors. The add-on
  does not add entries to UNI2-IM's Palettes list and never patches UNI2-IM binaries. In-game behavior,
  `.pal` pickup, the Diagnostics button and non-blocking background export are **not verified** in this
  environment.
- For moving edits between machines before packaging, use `bundle_export`/`bundle_inspect`/`bundle_import`
  (directory, `.zip`, `.tar`, `.tar.gz`/`.tgz`; fact `format-sprite-bundle`). Bundle import validates all
  entries before updating `edits/`; a declared `palette/palette.pal` or a consistent indexed-PNG palette
  capture switches the project to that custom palette (`palette_applied` / `paletteApplied`) so a later
  `variation_build` ships the palette.

## MCP Tools

- `variation_build`, `variation_validate`, `variation_list`
- `variation_install`, `variation_restore_backup`
- `bundle_export`, `bundle_inspect`, `bundle_import`
- `reconstruct_verify`, `project_integrity`
- `sprite_info`, `sprite_compare`

## Procedure

1. Confirm `project_integrity` and `reconstruct_verify` pass. If edits were prepared elsewhere, import them
   with `bundle_import` (inspect first, dry-run, then confirm overwrites if needed) and re-check.
2. `variation_build` with `project_dir`, `output_root`, unique `id` (slug) and display `name`; optional
   `palette_override`; `overwrite=true` only when replacing an existing package with consent.
3. `variation_validate` on `<output_root>/<Character>/<Name>`. Fix issues before continuing.
4. `variation_list` on the UNI2-IM root to see existing packages and collision risk.
5. Only after explicit user confirmation, `variation_install` with `package_dir`, `uni2_im_root` and
   `confirm=true`. Record the returned backup path if it overwrote an existing variant.
6. To reverse an overwrite, `variation_restore_backup` with the `backup_dir` returned by the install,
   the same `uni2_im_root` and `confirm=true`.
7. Confirm the add-on files are installed under `UNI2-IM/Addons/Uni2-ModSprites-Addon/`, open
   `F1 -> Mod -> Sprite Variations` (or set `Enabled`/`Variation` under `Addon.uni2-modsprites-addon`) and pick
   the variation; the add-on applies it live and materialises the selected `.cg` (and synthesized `.pal` when
   the package declares one). Reload the character if it was already loaded. Use the per-variation
   **Diagnostics** button if you need an export under the add-on's `diagnostics/` folder.
8. For release distribution, send the package to the Mod inbox instead of installing locally.

## Examples

```json
{"name": "variation_build", "arguments": {"project_dir": "/work/project", "output_root": "/work/packages",
  "id": "variant", "name": "Variant", "author": "MrWest"}}
```

```json
{"name": "variation_install", "arguments": {"package_dir": "/work/packages/Character/Variant",
  "uni2_im_root": "/games/UNI2-IM", "confirm": true}}
```

## Cautions

- `variation_install` is destructive when a variant with the same folder exists; backup is created, but
  confirm the target root first.
- Never copy package files into the game's `data/` folder manually; that bypasses UNI2-IM's override mechanism.
- Never claim in-game appearance until a manual test is recorded; see the manual checklist in
  [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md).

## Limitations

- One active `.cg` variation per character: P1 and P2 cannot use different sprite variants of the same
  character simultaneously (last character load wins; expected, unverified in game).
- Selection changes (`Enabled`/`Variation` via menu or config) are applied live by the native request polling;
  adding/removing package folders needs **Refresh packages** or a restart to rescan `Palettes/`. The `.cg` is
  read when the character loads, so reload the character after switching.
- `.pat` assets are rejected by `tools/assemble_mod.py` and not installed by the add-on; only `.cg`
  sprite overrides and the optional synthesized `chrNNN.pal` palette override are supported.
- The `.pal` override targets `Mods/data/chrNNN/chrNNN.pal` only; character-select and color-edit
  palettes are untouched.

## Error Handling

- Validation failure: do not install; read the error list and rebuild after fixing the project/edits.
- Install conflict without overwrite/confirm: use `variation_list` to inspect, then decide with the user.
- Restore failure: backups remain under the state directory; inspect them and report.
- Add-on warning about multiple packages or an unmanaged existing `Mods/data/chrNNN/chrNNN.cg` /
  `chrNNN.pal`: choose a selector or resolve the conflicting file with the user; the add-on never
  overwrites unmanaged files and skips the `.cg`/`.pal` pair together.

## Validation

- `variation_validate` valid on the package directory; for current packages `manifest_format=2`,
  `sprite_count` matches the edited sprites, and the package contains no `.png` files.
- `variation_list` shows the new variation with valid status after install.
- Add-on log/state check (pending in-game): `UNI2-IM/Addons/Uni2-ModSprites-Addon/catalog.json` lists the
  package (including `palette`/`paletteTarget`); `state.json` records the target hashes;
  `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` matches `sprites/chrNNN.cg` and, for palette packages,
  `Mods/data/chrNNN/chrNNN.pal` is the synthesized 133136-byte 130-row palette.
- Diagnostics request check (unit-tested, not yet verified in-game): the button writes
  `diagnostics.request`; after consumption a background worker exports to
  `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`, the log/toast reports
  start and completion, and the game stays responsive while the export runs.
- In-game checklist (pending): idle/win poses render correctly; disabling the add-on or removing the package
  removes the managed override and restores stock sprites.

## References

- [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md)
- [PALETTE_INTEGRATION.md](../../../docs/PALETTE_INTEGRATION.md)
- [DIAGNOSTICS_EXPORT.md](../../../docs/DIAGNOSTICS_EXPORT.md)
- [assemble-mod-inbox Skill](../assemble-mod-inbox/SKILL.md)
- [bundle-and-game-transfer Skill](../bundle-and-game-transfer/SKILL.md)
