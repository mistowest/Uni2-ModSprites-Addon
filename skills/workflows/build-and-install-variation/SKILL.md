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
  (full rebuilt battle archive) + optional derived `sprites/csel_chrNNN.cg`/`sprites/ava_chrNNN.cg` +
  optional `palette.pal`; `sprites[]` lists edited sprites as metadata `{id, width, height}`. Derived
  `csel`/`ava` archives are produced when the project has optional original templates (`--csel`/`--ava`) and
  apply matching edits while preserving unmatched template images. Legacy format 1 packages with edited
  indexed PNGs remain readable (battle-only); `tools/assemble_mod.py` compiles format 1 or 2 input to
  format 2. Fact `format-variant-package`.
- `variation_validate` checks schema, allowed targets (battle `data/chrNNN/chrNNN.cg` required first, then
  optional `data/_csel/csel_chrNNN.cg` and `grpdat/Network/new/avater/ava_chrNNN.cg`, at most one per kind),
  safe relative paths, sizes/hashes, archive parse and sprite metadata (`id`/`width`/`height` against `.cg`
  bounds). Format 2 rejects `.png` files, unknown sprite fields and unexpected package files; legacy format 1
  also verifies the PNG hash/decode/pixel round-trip.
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
- Sprite activation follows the local in-game palette selection, not a selector menu. Inline hooks on
  `PaletteChoice::Apply`, `RememberFor` and `ForgetFor` plus an INI/worn polling fallback capture the local choice.
  The add-on's background worker owns scanning, validation, INI polling, palette writes, output JSON files, and
  preload plus SHA-256 verification of the selected battle archive; `OnFrame` only publishes a lightweight live
  snapshot, drains queued messages/results and manages the scene-15 pre-create pass. When a ready generated
  palette matches (by palette filename, variation folder/name/id or label), the battle archive is rendered in
  battle through an in-memory shadow palette owner resolved per player side (character array `0xc65280`, stride
  `0xbc0`, palette table `+0x660`, current owner `table+4`, side character `+0x434`): the detour at `0xbf1b0`
  swaps in the shadow owner (loader `0xa90d0`, initializer `0xa9aa0`, 16 rows of the generated palette row,
  texture fields `+0x15048`/`+0x15054` validated) and a synthetic cache key `>= 0x80000000`, then restores the
  request. Shadow owners are created one per frame in scene 15 (`kSceneRoomBattleStart`, `precreateDirty`) before
  the battle hook fallback. P1 and P2 resolve per side, so a mirror match can wear different variations.
  `state.json` format 2 records generated palette targets with battle metadata (`battleTarget`, `battleSource`,
  `battleSha256`, `battleSize`, `active`); no `.cg` is ever written to `UNI2-IM/Mods/`. Stock, foreign, empty or
  cleared selections keep the original archive; installing a package alone never activates it and an empty
  selection never auto-activates a variation. The legacy `Variation` setting is ignored (`variationSelector`
  remains for tooling/tests). Failures in shadow owner creation fall back to the original owner and are reported.
- Online safety: only the local side (0/1) may activate a variation; unknown/spectating side activates nothing
  and there is no INI fallback online. Hooks on `BuildLocal` and lobby `Publish` suppress generated palettes from
  outgoing palette packets and lobby avatar publications, and non-local owners are left untouched, so generated
  palettes/sprites stay local and players without the add-on or variation see stock palettes/sprites. Package
  `csel`/`ava` assets are validated but never materialized, so selection, character select, lobby and picker
  previews always show original sprites.
- The **Sprite Variations — Status** window in `F1 -> Mod` (window id `uni2_modsprites_status`) is a read-only
  status/diagnostics view of packages, generated palette state/collisions, hook counters (including
  `hooks.battleOwner`), battle counters/shadow owners/per-variant preload state (`battle.calls/swapped/unmatched`,
  `battle.shadowOwners`, `battle.variants[]`), local selection and the last apply report, with an **Enabled**
  toggle, **Refresh packages** and a per-variation **Diagnostics** button. It writes `Enabled`, `apply.request`,
  `rescan.request` and `diagnostics.request`; the worker handles requests and publishes `LiveSnapshot` so changes
  apply live without restarting the game (leave and re-enter the match if the battle palette owner was already
  loaded). Diagnostics exports run on a separate low-priority diagnostics thread (one at a time) and report
  completion through the log/toast drained by `OnFrame` without blocking the game frame loop. The add-on never
  patches UNI2-IM binaries. In-game behavior, worker responsiveness, palette hooks, shadow owner rendering,
  per-side swap, online suppression, the Diagnostics button and non-blocking background export are **not
  verified** in this environment.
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
   collisions are reported). Select that generated palette in the normal in-game palette menu; the add-on activates
   the matching battle variation in memory for that side and never writes `.cg` under `Mods/`. Leave and re-enter
   the match if it was already loaded. Use `F1 -> Mod -> Sprite Variations — Status` to inspect
   package/palette/hook/battle status or trigger a per-variation **Diagnostics** export.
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
- Never copy package files into the game's `data/` folder or `UNI2-IM/Mods/` manually; the add-on activates
  variations in battle through in-memory shadow palette owners and must stay the only write path.
- Never overwrite an unrelated `.pal` in `Palettes/<Character>/`; the add-on and assembler block collisions and
  preserve the existing file. Generated palettes carry the `Generated by Uni2-ModSprites-Addon` marker.
- Never claim in-game appearance until a manual test is recorded; see the manual checklist in
  [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md).

## Limitations

- The modified sprites are shown only in battle, through an in-memory shadow palette owner, and only for each
  side whose generated palette is active (P1 and P2 can wear different variations of the same character);
  selection, character select, lobby and picker previews always stay original.
- Selection changes are applied live from local palette choice by hook/polling with a background worker; adding
  or removing package folders needs **Refresh packages** or a restart to rescan `Packs/ModSprites/`. Shadow
  owners are pre-created one per frame during scene 15; switching a variation after it was already loaded takes
  effect when the battle palette owner is rebuilt (leave and re-enter the match). In-game behaviour is **not
  verified** in this environment (status *Under investigation*).
- `.pat` assets are rejected by `tools/assemble_mod.py` and not installed by the add-on; only battle-owned `.cg`
  sprite assets (battle, optional derived `csel`/`ava`) and generated selectable `.pal` files are supported.
- Generated palettes are single-row 1176-byte counted containers without effect blocks; `_csel`/`_coloredit`
  palettes are untouched, package `csel`/`ava` archives are validated but never materialized, and no `.cg`/`.pal`
  is ever written to `UNI2-IM/Mods/`.

## Error Handling

- Validation failure: do not install; read the error list and rebuild after fixing the project/edits.
- Install conflict without overwrite/confirm: use `variation_list` to inspect, then decide with the user.
- Restore failure: backups remain under the state directory; inspect them and report.
- Palette collision in the add-on (`paletteBlocked`): resolve the conflicting `.pal` with the user; the add-on
  never overwrites unrelated/modified palettes.
- Shadow palette owner/preload failure: the add-on falls back to the original owner and records the error in
  `status.json` (`battle.variants[].error`); check the battle archive hash/size and the game compatibility notes
  instead of copying files into `Mods/`. Unrelated existing `Mods/` files are never tampered with.

## Validation

- `variation_validate` valid on the package directory; for current packages `manifest_format=2`,
  `sprite_count` matches the edited sprites, and the package contains no `.png` files.
- `variation_list` shows the new variation with valid status after install.
- Add-on log/state check (pending in-game): `UNI2-IM/Addons/Uni2-ModSprites-Addon/catalog.json` (format 2) lists
  the package with `paletteTarget`/`paletteReady`; `status.json` lists generated palettes, hook counters and
  `battle.calls/swapped/unmatched`, `battle.shadowOwners`, `battle.variants[]`; `UNI2-IM/Palettes/<Character>/<Variation>.pal`
  is 1176 bytes; `state.json` format 2 records generated palette targets with battle metadata and no active `.cg`
  target under `Mods/`.
- Diagnostics request check (unit-tested, not yet verified in-game): the button writes
  `diagnostics.request`; after the add-on worker consumes it a separate background diagnostics thread exports to
  `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`, the log/toast reports
  start and completion, and the game stays responsive while the export runs.
- In-game checklist (pending): selecting the generated palette activates the variation for that side and it
  renders correctly in battle through the shadow owner; selection/character select/lobby previews stay original;
  selecting stock/foreign/empty palettes shows stock sprites; P1 and P2 can wear different variations of the same
  character; disabling the add-on or removing the package removes generated palettes owned by the add-on and
  restores stock appearance; no `.cg` appears under `Mods/`; online peers see stock palettes/sprites.

## References

- [MOD_BUILDING.md](../../../docs/MOD_BUILDING.md)
- [PALETTE_INTEGRATION.md](../../../docs/PALETTE_INTEGRATION.md)
- [DIAGNOSTICS_EXPORT.md](../../../docs/DIAGNOSTICS_EXPORT.md)
- [assemble-mod-inbox Skill](../assemble-mod-inbox/SKILL.md)
- [bundle-and-game-transfer Skill](../bundle-and-game-transfer/SKILL.md)
