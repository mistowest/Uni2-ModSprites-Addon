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
- `variation_install` copies to `<UNI2-IM>/Packs/ModSprites/<Character>/<Variation>/`, requires `confirm=true`,
  backs up an existing variation before replacing, and never touches game `data/`.
- The hybrid add-on (`UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}`,
  UNI2-IM add-on API v7 + Lua UI API) scans `UNI2-IM/Packs/ModSprites/`, writes `catalog.json`/`status.json`,
  validates packages and generates one selectable counted palette per valid package at
  `UNI2-IM/Palettes/<Character>/<Variation>.pal` (1176 bytes; row from `palette.pal` when present, otherwise the
  `.cg` embedded palette with index 0 normalized to stock and alpha opaque). Identical existing palettes are
  adopted; a previously managed palette is refreshed only when its hash still matches `state.json`; unrelated or
  modified `.pal` collisions block that package and preserve the file; stale managed palette records are removed
  hash-verified. The add-on never writes `Mods/data/chrNNN/chrNNN.pal` (legacy managed `.pal` overrides from state
  format 1 are removed hash-verified during migration).
- Sprite activation is bridged from local in-game palette selection, not a selector menu. Inline hooks on
  `PaletteChoice::Apply`, `RememberFor` and `ForgetFor` plus an INI/worn polling fallback capture the local choice;
  when it matches a ready generated palette (by palette filename, variation folder/name/id or label), the
  package's `.cg` is materialised at `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` with managed-file tracking in
  `state.json` format 2. Stock, foreign, empty or cleared selections remove the managed `.cg`; installing a package
  alone never activates it and an empty selection never auto-activates a variation. The legacy `Variation` setting
  is ignored (`variationSelector` remains for tooling/tests).
- Online safety: only the local side (0/1) may activate a `.cg`; unknown/spectating side returns no selection and
  there is no INI fallback online. Hooks on `BuildLocal` and lobby `Publish` suppress generated palettes from
  outgoing palette packets and lobby avatar publications, so generated palettes/sprites stay local and players
  without the add-on or variation see stock palettes/sprites.
- The **Sprite Variations — Status** window in `F1 -> Mod` (window id `uni2_modsprites_status`) is a read-only
  status/diagnostics view of packages, generated palette state/collisions, hook counters, local selection and the
  last apply report, with an **Enabled** toggle, **Refresh packages** and a per-variation **Diagnostics** button.
  It writes `Enabled`, `apply.request`, `rescan.request` and `diagnostics.request`; the native `OnFrame` callback
  polls those requests (~400 ms) and applies changes live, so no game restart is required (reload the character
  if already loaded). Diagnostics exports run on a low-priority background worker thread (one at a time) and
  report completion through the log/toast without blocking the game frame loop. The add-on never patches UNI2-IM
  binaries. In-game behavior, palette hooks, online suppression, the Diagnostics button and non-blocking background
  export are **not verified** in this environment.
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
7. Confirm the add-on files are installed under `UNI2-IM/Addons/Uni2-ModSprites-Addon/` and that the add-on has
   generated `UNI2-IM/Palettes/<Character>/<Variation>.pal` (check `catalog.json`/`status.json`; blocked palette
   collisions are reported). Select that generated palette in the normal in-game palette menu; the add-on applies
   the matching `.cg` live. Reload the character if it was already loaded. Use `F1 -> Mod -> Sprite Variations —
   Status` to inspect package/palette/hook status or trigger a per-variation **Diagnostics** export.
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
- Never overwrite an unrelated `.pal` in `Palettes/<Character>/`; the add-on and assembler block collisions and
  preserve the existing file. Generated palettes carry the `Generated by Uni2-ModSprites-Addon` marker.
- Never claim in-game appearance until a manual test is recorded; see the manual checklist in
  [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md).

## Limitations

- One active `.cg` variation per character: P1 and P2 cannot use different sprite variants of the same
  character simultaneously (last character load wins; expected, unverified in game).
- Selection changes are applied live from local palette choice by hook/polling; adding/removing package folders
  needs **Refresh packages** or a restart to rescan `Packs/ModSprites/`. The `.cg` is read when the character
  loads, so reload the character after switching.
- `.pat` assets are rejected by `tools/assemble_mod.py` and not installed by the add-on; only `.cg` sprite
  overrides and generated selectable `.pal` files are supported.
- Generated palettes are single-row 1176-byte counted containers without effect blocks; `_csel`/`_coloredit`
  palettes and `Mods/data/chrNNN/chrNNN.pal` are untouched.

## Error Handling

- Validation failure: do not install; read the error list and rebuild after fixing the project/edits.
- Install conflict without overwrite/confirm: use `variation_list` to inspect, then decide with the user.
- Restore failure: backups remain under the state directory; inspect them and report.
- Palette collision in the add-on (`paletteBlocked`): resolve the conflicting `.pal` with the user; the add-on
  never overwrites unrelated/modified palettes.
- Unmanaged existing `Mods/data/chrNNN/chrNNN.cg` blocks that package: resolve the conflicting file with the
  user; the add-on never overwrites unmanaged files.

## Validation

- `variation_validate` valid on the package directory; for current packages `manifest_format=2`,
  `sprite_count` matches the edited sprites, and the package contains no `.png` files.
- `variation_list` shows the new variation with valid status after install.
- Add-on log/state check (pending in-game): `UNI2-IM/Addons/Uni2-ModSprites-Addon/catalog.json` (format 2) lists
  the package with `paletteTarget`/`paletteReady`; `status.json` lists generated palettes and hook counters;
  `UNI2-IM/Palettes/<Character>/<Variation>.pal` is 1176 bytes; `state.json` format 2 records managed `.cg` and
  generated palette records.
- Diagnostics request check (unit-tested, not yet verified in-game): the button writes
  `diagnostics.request`; after consumption a background worker exports to
  `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`, the log/toast reports
  start and completion, and the game stays responsive while the export runs.
- In-game checklist (pending): selecting the generated palette loads the variation `.cg` and renders correctly;
  selecting stock/foreign/empty palettes removes the managed override and restores stock sprites; disabling the
  add-on or removing the package removes managed files and restores stock appearance; online peers see stock
  palettes/sprites.

## References

- [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md)
- [PALETTE_INTEGRATION.md](../../../docs/PALETTE_INTEGRATION.md)
- [DIAGNOSTICS_EXPORT.md](../../../docs/DIAGNOSTICS_EXPORT.md)
- [assemble-mod-inbox Skill](../assemble-mod-inbox/SKILL.md)
- [bundle-and-game-transfer Skill](../bundle-and-game-transfer/SKILL.md)
