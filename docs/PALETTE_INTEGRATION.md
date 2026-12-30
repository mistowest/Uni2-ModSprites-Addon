# Palette and UNI2-IM Integration

This document covers the palette primitives that exist today and how **Uni2-ModSprites-Addon** integrates sprite
variations with [UNI2-IM (UNI2-Improvement-Mod)](https://github.com/Zanaylo/UNI2-Improvement-Mod). A full palette
editing studio (PAL Color Studio) is a separate planned module; see [ROADMAP.md](ROADMAP.md).

## Palette formats

| File | Layout | Used by |
|---|---|---|
| `chrNNN.pal` (stock) | 16-byte header + 130 rows × 256 colours × 4 bytes (133136 bytes) | game stock palettes; row 0 is the default preview palette |
| 1024-byte `.pal` | 256 RGBA entries (+ metadata block in UNI2-IM palettes) | custom palettes in `UNI2-IM/Palettes/<Character>/`; project palette |
| `.cg` embedded palettes | eight 1024-byte palettes at offset `0x14`, B,G,R,A | fallback preview palette |

Index 0 is always transparent (the alpha byte in stock palettes is not used as sprite transparency).

### Project palette commands

- CLI: `uni2-sprite palette set --project DIR --pal FILE.pal`, `palette reset`, `palette info`.
- MCP: `palette_write_custom` (writes a 1024-byte palette into the project), `palette_set_project` (attach and use
  for previews), `palette_clear_project`, `palette_project_info`.
- Previews rendered through CLI/MCP/editor use the custom palette if attached, else stock row 0, else `.cg` embedded.

## Type B variations and the native add-on

A Type B package (see [FORMAT_SUPPORT.md](FORMAT_SUPPORT.md)) is a folder inside `Palettes/<CharacterFolder>/`:

```
UNI2-IM/Palettes/<CharacterFolder>/<VariationName>/
  manifest.json
  sprites/chrNNN.cg
  palette.pal (optional)
```

Current packages use manifest format 2. Legacy format 1 packages with edited `sprites/NNNN.png`
previews remain readable by validation and can be migrated with `tools/assemble_mod.py`, which writes only
`manifest.json`, the `.cg` and optional `palette.pal` under `Palettes`.

### UNI2-IM add-on (`Uni2-ModSprites-Addon`)

The project ships a hybrid add-on for the UNI2-IM add-on API v7 and Lua UI API, installed at
`UNI2-IM/Addons/Uni2-ModSprites-Addon/`:

- `addon.ini` — manifest with `Id = uni2-modsprites-addon`, `Entry = menu.lua`,
  `Native = Uni2ModSpritesAddon.dll`, and the settings `Enabled` (toggle, default `true`) and `Variation` (text
  selector, default empty) under section `Addon.uni2-modsprites-addon`.
- `menu.lua` — Lua UI companion loaded first. It registers the **Sprite Variations** window in UNI2-IM's
  `F1 -> Mod` launcher cards, lists packages from `catalog.json` per character (with each package's manifest
  format, and invalid candidates with their problem), shows the active marker from `state.json`, and offers **Use** per variation, **Use none (vanilla)** per
  character, global **Auto** / **None**, an **Enable sprite variations** toggle and **Refresh packages**. It writes
  `Enabled` / `Variation` through `uni2.config` and creates `apply.request` / `rescan.request`; a per-variation
  **Diagnostics** button writes `diagnostics.request`. It never validates packages or writes `.cg`/`.pal` files
  itself.
- `Uni2ModSpritesAddon.dll` — exports `UNI2_AddonInit` and `UNI2_AddonShutdown`; no UNI2-IM hooks or game
  patches are used.

At game start (`UNI2_AddonInit`) the native add-on:

1. Reads its settings from the UNI2-IM host (`Addon.uni2-modsprites-addon` / `Enabled`, `Variation`).
2. Scans `UNI2-IM/Palettes/<CharacterFolder>/<VariationFolder>/` with the same Type B validation used by the CLI
   (`uni2-sprite-variant` manifest format 2, or legacy format 1, matching character, safety flags
   `gameplayDataModified=false`, `ha6Modified=false`, `scriptFilesModified=false`, `allowedTargetsOnly=true`,
   asset target `data/chrNNN/chrNNN.cg`, sprite metadata matching `.cg` bounds, safe relative paths, size check,
   SHA-256 verified again before installing; an optional `manifest.palette` must have `path` exactly
   `palette.pal`, a valid size/SHA-256 and parse with the `.pal` parser). Invalid packages are logged and kept in
   `catalog.json` with `valid=false` and their problem.
3. Chooses packages per character:
   - If `Variation` is empty, a character's package is applied automatically only when **exactly one** valid
     package exists for that character; multiple packages without a selector produce a warning and none is
     applied. The explicit value `none` applies no variations.
   - If `Variation` is set, it accepts comma/semicolon/pipe-separated selectors matching
     `<CharacterFolder>/<VariationFolder>`, `<CharacterFolder>/<manifest.id>`, `<CharacterFolder>/<manifest.name>`,
     `<chrNNN>/<...>`, or a unique variation folder / manifest id / manifest name. Matches that are ambiguous are
     ignored with a warning.
4. Writes `UNI2-IM/Addons/Uni2-ModSprites-Addon/catalog.json` (characters, variation folders/labels/ids,
   validity, `manifestFormat`, and `palette` / `paletteTarget`), used by `menu.lua`, and materialises each selected package's
   `sprites/chrNNN.cg` to `UNI2-IM/Mods/data/chrNNN/chrNNN.cg`. When the package declares `palette.pal`, the add-on
   synthesizes a 130-row game-counted palette (16-byte header `{0x0000ffff,1,0,130}` + 130 identical rows with
   alpha 255, 133136 bytes) and installs it atomically together with the `.cg` at
   `UNI2-IM/Mods/data/chrNNN/chrNNN.pal` (atomic temp-file + rename), where UNI2-IM's existing file-override layer
   loads it. Only the battle palette `data/chrNNN/chrNNN.pal` is overridden; `_csel/chrNNN.pal` and
   `_coloredit/chrNNN.pal` are never written. The palette target is derived from the `.cg` target by replacing
   `.cg` with `.pal` and must be a managed target; candidates whose palette target conflicts with another
   candidate's `.cg` or `.pal` target are skipped.
5. Tracks managed files in `UNI2-IM/Addons/Uni2-ModSprites-Addon/state.json` (`target`, `sha256`, `size`,
   `variant`). When the add-on is disabled, a package is unselected/removed, or its manifest changes, the add-on
   removes only `Mods/data/chrNNN/chrNNN.cg` / `.pal` files that it installed itself and whose current SHA-256
   still matches the recorded hash (managed palette removal logs `removed managed palette`). Pre-existing unmanaged
   `.cg` or `.pal` files are never overwritten or removed; an unmanaged `.cg` or `.pal` blocks the whole pair
   (`skipped == 2`) with a warning, and files modified outside the add-on are left untouched with a warning.

While the game runs, the native `OnFrame` callback polls `apply.request`, `rescan.request` and
`diagnostics.request` every ~400 ms and consumes them: `apply` re-reads the settings and re-applies selections
immediately, `rescan` regenerates the catalog and re-applies, and `diagnostics.request` (`<selector>|<language>`)
resolves the selector to a valid package and hands the export to a low-priority background worker thread. The
worker writes a generic diagnostics folder to
`UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/` with `paletteMode=original` and never
calls host APIs; `OnFrame` drains the completion on the game thread, logs the result or error, shows a toast and
the request file is already consumed when the worker starts. Only one export runs at a time (a new request is
consumed and ignored with a warning) and the worker is joined during shutdown, so the game frame loop is never
blocked by the several-second mask/image export. The menu refreshes from `state.json` every ~250 ms so markers
and override counts update without restarting the game.

### Behaviour and limits

- The add-on does **not** add entries to UNI2-IM's in-game **Palettes** list. Variation selection is done in the
  **Sprite Variations** menu or through the add-on's `Enabled` / `Variation` settings. When a selected package
  ships a valid `palette.pal`, the add-on additionally overrides the battle palette
  `Mods/data/chrNNN/chrNNN.pal` (synthesized 130-row game palette installed atomically with the `.cg`); `_csel`
  and `_coloredit` palettes are left untouched, and an unmanaged `.cg` or `.pal` blocks the pair. Each valid
  variation also has a **Diagnostics** button that requests a background diagnostics export under the add-on's
  `diagnostics/` folder without blocking the game.
- Changing `Enabled` or `Variation` from the menu (or by editing settings) is picked up live by the native
  request polling and applied within about a second; restarting the game is not required.
- A `.cg` is loaded by the game when a character is loaded in character select; selection changes apply on the
  next character load, not mid-match, so reload the character if it was already loaded.
- The sprite archive is per character (global), while normal palettes are per player. If P1 and P2 pick the same
  character, both share the installed `.cg`; two different sprite variants of one character cannot be active
  simultaneously.
- Only `Mods/data/chrNNN/chrNNN.cg` and, for packages with a valid `palette.pal`, the synthesized
  `Mods/data/chrNNN/chrNNN.pal` are ever installed by the add-on; `.ha6`, `.pat`, gameplay files and scripts are
  untouched. UNI2-IM binaries are not replaced or modified by this project.
- `UNI2_AddonShutdown` leaves installed managed overrides in `Mods/data` so an add-on reload does not flash stock
  art; they are removed on the next apply or startup when disabled/unselected, or when the package is removed.
- Because `addon.ini` declares `Entry = menu.lua`, the Lua script is loaded before the native DLL; a Lua
  syntax/runtime error would prevent the native part from loading. Unit contract checks, `luac -p` and
  `tools/check_repo.py` guard the script.

### Installation (manual, with backup)

Build the add-on with the `uni2_modsprites_addon` CMake target (Win32) or `tools/build_mod.ps1`, then copy the
staged folder into an existing UNI2-IM installation:

```text
UNI2-IM/Addons/Uni2-ModSprites-Addon/
  addon.ini
  menu.lua
  Uni2ModSpritesAddon.dll
```

Install a package into the same UNI2-IM root with
`uni2-sprite package install --package <dir> --root <UNI2-IM>` or the editor's install dialog (both require an
existing UNI2-IM root, only write `UNI2-IM/Palettes/<Character>/<Variation>/` and never overwrite without
`--force`). Back up `UNI2-IM/` before installing custom content. Start the game, open `F1 -> Mod -> Sprite
Variations` (or set `Enabled` / `Variation` in `UNI2-IM/Config/Mod.ini`) and pick the variation; the add-on
applies it live. The same menu has **Diagnostics** per valid variation; outputs go to the add-on's `diagnostics/`
folder.

### Verification status

| Check | Status |
|---|---|
| Unit test `addon_apply_variation` (Linux) | passed, covering apply, idempotence, disable/removal, unmanaged-file protection and selector behaviour |
| Unit test `addon_catalog_and_none_selector` (Linux) | passed, covering `catalog.json` output, invalid candidates with problems, `none` selector and menu-request handling |
| Unit test `addon_palette_override` (Linux) | passed, covering manifest palette validation, 130-row `.pal` synthesis, atomic `.cg`+`.pal` pair, unmanaged-file blocking, target conflicts and managed palette removal |
| Unit test `addon_diagnostics_export` (Linux) | passed, covering `takeDiagnosticsRequest` parsing (selector trimming, default language, request deletion), unknown selectors, artifact names and localized README export under `diagnostics/` |
| Windows worker-thread wiring (`AddonEntry.cpp`) | cross-compiled; import table checked for `CreateThread`, `SetThreadPriority`, `WaitForSingleObject` and critical-section APIs. Runtime non-blocking behavior inside the game is **Under investigation** |
| Unit test `addon_menu_lua_contract` (Linux, Lua 5.4 host stub) | passed, covering window registration, per-character Use/None controls, Auto/None, refresh, Diagnostics button/request writes and install path/request writes |
| Lua syntax check (`luac -p src/addon/menu.lua`) | passed with Lua 5.4 |
| Smoke test materialising a Type B package into a disposable UNI2-IM layout | passed (installed `Mods/data/chrNNN/chrNNN.cg` and, with a palette, synthesized `.pal`, SHA-256 matched, second run idempotent) |
| MinGW i686 cross-build of `Uni2ModSpritesAddon.dll` + `tools/verify_addon.py` | passed (PE32 i386 DLL, exports `UNI2_AddonInit`, `UNI2_AddonShutdown`, imports only `KERNEL32.dll`/`msvcrt.dll`) |
| MSVC build of the add-on DLL | performed by Windows CI; not performed in the Linux development environment |
| Loading inside the real UNI2-IM host, rendering in a match, palette pickup and menu diagnostics click | not performed here (manual checklist in [MOD_BUILDING.md](MOD_BUILDING.md)); status **Under investigation** |

## Planned PAL Color Studio

The richer palette workflow (palette library, indexed colour editor, live preview on sprites, automatic variations,
history/undo-redo, palette projects, MCP palette tools, Skills) is specified in the remaining module prompt and is not
implemented yet beyond the primitives above. See [ROADMAP.md](ROADMAP.md).
