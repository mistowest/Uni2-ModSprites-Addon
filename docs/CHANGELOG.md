# Changelog

All notable changes to **Uni2-ModSprites-Addon** (author: **MrWest**). Status vocabulary: implemented
(validated by automated tests unless noted), experimental (needs manual/real-game verification), planned.

## 0.3.0 — 2026-12-31 (pre-release)

### Battle-only sprite swap via in-memory shadow palette owners (implemented, in-game verification under investigation)

- The add-on no longer copies variation `.cg` archives into `UNI2-IM/Mods/data/`. Instead, in battle it detours
  the game's palette-owner wrapper at RVA `0xbf1b0` through the UNI2-IM host hook API. When the request owner
  belongs to player slot 0/1 (resolved through the character array at `0xc65280`, stride `0xbc0`, palette table
  `+0x660`, current owner `table+4`, side character `+0x434`, cached per owner and cleared on scene change) and
  that side wears a ready generated palette, the add-on substitutes a **shadow palette owner** created from the
  validated package battle `.cg` in memory with the game's own loader (`0xa90d0`) and initializer (`0xa9aa0`),
  repeating the generated palette row for all 16 descriptor rows and verifying texture fields
  `+0x15048`/`+0x15054` via host `readMemory`. The request owner and a synthetic cache key (`>= 0x80000000`,
  allocated per variant/request and kept across variant refreshes) are substituted only for the duration of the
  original call and restored with `PaletteRequestSave`; non-player owners, unknown/spectating sides and the
  non-local online side call the original untouched. Failures are caught, logged and reported, falling back to
  the original owner.
- Shadow owners are pre-created one per frame during scene 15 (`kSceneRoomBattleStart`, the VS/loading
  transition) and re-armed after each creation, with lazy creation in the hook as fallback. P1 and P2 use separate
  character slots and palette owners, so each side can wear a different variation of the same character.
  Selection, character select, lobby and palette-picker previews always render the original sprites; the
  modification exists only in battle while the generated palette is active for that side. Stock/foreign
  selections keep the original archive.
- `state.json` remains format 2: generated palette records now carry optional battle metadata `battleTarget`,
  `battleSource`, `battleSha256`, `battleSize` and `active`; `files[]` only lists legacy managed `Mods/` overrides
  awaiting hash-verified cleanup. `catalog.json` format 2 marks a variation `active` only when the state record is
  `active` and still matches the generated palette hash with valid battle metadata. `status.json` format 1 gains
  `hooks.battleOwner`, `battle.calls`/`swapped`/`unmatched`, `battle.shadowOwners` and `battle.variants[]`
  (`label`, `characterId`, `characterNumber`, `preloaded`, `bytes`, `shadowOwner`, `error`). `menu.lua` shows the
  `battleOwner` hook, battle counters and per-variant preload/shadow/error state with updated active-battle wording
  in en/pt-BR/es.
- Optional derived character-select/avatar assets: a project created with original `csel`/`ava` templates
  (`--csel`/`--ava`, MCP `csel_path`/`ava_path`, inferred from the game folder layout) builds and validates
  `sprites/csel_chrNNN.cg` (`data/_csel/csel_chrNNN.cg`) and `sprites/ava_chrNNN.cg`
  (`grpdat/Network/new/avater/ava_chrNNN.cg`) by applying matching battle edits by image name and preserving
  unmatched template images. Up to three assets are validated with hashes/sizes/targets/sprite metadata; the
  add-on does not materialize `csel`/`ava` (or any `.cg`) so selection/lobby stay original; legacy format 1 stays
  battle-only. New unit test `variant_csel_ava_assets`.

### Background worker thread and non-blocking add-on runtime (implemented, in-game verification under investigation)

- All add-on file I/O and heavy CPU work moved to a single background worker thread (`WorkerThreadProc`, started
  in `UNI2_AddonInit` at `THREAD_PRIORITY_BELOW_NORMAL`, event-driven with a 250 ms wait, woken by hooks/scene
  changes): `apply.request`/`rescan.request`, INI reads (`Data/Palettes.ini`, `Config/Palettes.ini`,
  `Config/Mod.ini`), offline INI slot-change detection, selection computation, `applyVariations`, battle archive
  preload and SHA-256 verification, and `status.json` writes. `OnFrame` on the game thread only drains queued
  log/toast messages and diagnostics results, publishes a lightweight `LiveSnapshot` (online, in-match, scene,
  local side, per-side character and worn palette) under a lock, clears the owner cache and arms the pre-create
  pass on scene changes, and runs the scene-15 pre-create pass. Host log/toast APIs stay on the game thread via a
  message queue.
- `UNI2_AddonInit` performs no heavy synchronous scan/hash; `UNI2_AddonShutdown` stops/joins the worker before
  disabling hooks, drains messages, waits for the diagnostics thread and removes hash-verified legacy managed
  overrides while generated palette files/records are kept. Diagnostics requests are picked up by the worker and
  executed on a separate low-priority thread (one export at a time, joined at shutdown).
- Version bumped to `0.3.0` across CMake, CLI, add-on manifest (`src/addon/addon.ini` description updated),
  packaging scripts, MCP schema index and docs.

### Verification status

- `./scripts/verify.sh` (Linux build, `ctest` incl. add-on/unit/MCP/integration suites, `tools/check_repo.py`,
  `tools/validate_skills.py`) passes; the Win32 add-on cross-builds with MinGW i686 and passes
  `tools/verify_addon.py` (PE32 i386, exports `UNI2_AddonInit`/`UNI2_AddonShutdown`, imports only
  `KERNEL32.dll`/`msvcrt.dll`). Real-game loading, worker responsiveness, hook behaviour, shadow palette owner
  creation/rendering, per-side P1/P2 swap, selection/lobby original rendering, online suppression and Diagnostics
  remain **Under investigation** pending manual verification. The MSVC Windows build is performed by CI.

## 0.2.0 — 2026-12-30 (pre-release)

### Packs/ModSprites layout, generated selectable palettes and local palette-selection hooks (implemented)

- Installed Type B packages now live under `UNI2-IM/Packs/ModSprites/<Character>/<Variation>/` (format 2
  `manifest.json` + `sprites/chrNNN.cg` + optional `palette.pal`); `tools/assemble_mod.py`,
  `variation_install`, the editor install action and MCP outputs use this layout and reject `.png` files under both
  `Packs/ModSprites` and `Palettes`. Top-level `Packs/` folders remain UNI2-IM file-override packs (metadata
  indexing only); the add-on never loads packages directly from `Packs/ModSprites`.
- For every valid package the native add-on generates one selectable counted UNI2-IM palette at
  `UNI2-IM/Palettes/<Character>/<Variation>.pal` (1176 bytes: header `{0x0000ffff,1,0,1}`, one 1024-byte RGBA row,
  `UNI2IMPL` trailer named after the variation folder). The row comes from the package `palette.pal` when present,
  otherwise from the `.cg` embedded palette at `0x14` with index 0 normalized to stock `(0,140,74,255)` and alpha
  forced opaque. Existing identical palettes are adopted; previously managed palettes are refreshed only while
  their hash matches `state.json`; any unrelated or modified `.pal` collision blocks that package and preserves the
  file. Generated palettes are never installed at `Mods/data/chrNNN/chrNNN.pal`; legacy managed `Mods` `.pal`
  overrides from state format 1 are removed hash-verified during migration.
- The add-on state moves to format 2 (`files` managed `.cg` entries plus `palettes` generated palette records) and
  migrates format 1 state. `catalog.json` format 2 records package/palette paths, readiness, generation, blocking
  and problems; `status.json` adds hook status/counters, local selection, active variations, generated palettes,
  palette collisions and the last apply report.
- The Lua menu is now a read-only **Sprite Variations — Status** window (`uni2_modsprites_status`) driven by
  `catalog.json` (format 2) and `status.json`, with an `Enabled` toggle, **Refresh packages**, per-variation
  **Diagnostics**, hook/selection/report/collision displays and en/pt-BR/es strings; it writes `Enabled`,
  `apply.request`, `rescan.request` and `diagnostics.request` (`Character/id|lang`).
- Local in-game palette selection is bridged to the matching variation `.cg`: non-overlapping inline hooks on
  `PaletteChoice::Apply`, `RememberFor` and `ForgetFor` capture per-player selections, with an INI/worn polling
  fallback. Only a ready generated palette selection activates the matching `Mods/data/chrNNN/chrNNN.cg`; stock,
  foreign, empty or cleared selections remove the managed `.cg`. Installing a package alone never activates it;
  the legacy `Variation` setting is ignored (`variationSelector` remains for tooling/tests).
- Online safety: only the local side (0/1) may activate a `.cg` online; unknown/spectating side returns no selection
  and there is no INI fallback online. Hooks on `BuildLocal` and lobby `Publish` suppress generated palettes from
  outgoing palette packets and lobby avatar publications so generated palettes/sprites stay strictly local and
  unmodified clients see stock palettes/sprites. Disabling the add-on removes generated palettes and managed `.cg`
  overrides (hash-verified); shutdown removes managed overrides.
- Documentation (en, pt-BR, es), MCP tool descriptions/schemas/reference, Skills, character validation reports,
  knowledge base, editor install strings and helper scripts were updated to the new layout and workflow. Unit tests
  cover package layout, palette generation/adoption/collision handling, legacy state migration and cleanup, catalog
  and status output, and the `menu.lua` contract. Hook behavior, in-game palette pickup, online suppression and the
  Diagnostics button inside the real game remain under investigation pending manual verification.

### Format 2 Type B variation packages (implemented)

- `uni2-sprite build` / MCP `variation_build` / the editor now emit **manifest format 2**: `manifest.json` +
  `sprites/chrNNN.cg` + optional `palette.pal`, with `sprites[]` as metadata only (`{id, width, height}`). This
  removes the hundreds of PNG previews (`sprites/NNNN.png`, ~600–620 files / ~3.7 MB per variation in
  the installed legacy samples) from `UNI2-IM/Palettes` while keeping sprite edits validated in memory through the
  reconstruction round-trip. Format 2 rejects `.png` files, unknown sprite fields and unexpected package files.
- The C++ validator, the native add-on and the CLI/MCP outputs accept format 2 and remain compatible with legacy
  format 1 packages (validated with the PNG hash/decode/pixel round-trip). Outputs expose
  `manifestFormat`/`manifest_format` and rename package PNG counts to `spriteCount`/`sprite_count` (bundle PNG fields
  are unchanged).
- `tools/assemble_mod.py` validates format 1 or 2 inputs, compiles both to manifest format 2, refuses any `.png`
  under `UNI2-IM/Palettes/` and re-validates the compiled package with the CLI when available. Documentation, MCP
  references, Skills and character validation reports in English, pt-BR and es were updated; stale claims that
  `.pat` asset targets are accepted were corrected (only `data/chrNNN/chrNNN.cg` is allowed).
- The add-on catalog and **Sprite Variations** menu now show each package's `manifestFormat` (for example
  `manifest format 2`), and startup apply logs include the manifest format for installed/current variations so the
  active format can be checked directly in-game and in UNI2-IM logs.

### Standalone Linux and Windows script packs (implemented)

- `tools/assemble_scripts.py` packages `scripts/linux/*.sh` or `scripts/windows/*.ps1` plus the shared read-only Lua
  examples (`scripts/lua/{project-summary,palette-summary,list-edited}.lua`), platform README and LICENSE into
  self-contained archives `Uni2-ModSprites-Addon-<version>-scripts-linux.zip` and `-scripts-windows.zip` (no
  binaries or game files). The wrappers forward arguments to the CLI (locating it via `UNI2_SPRITE`,
  `UNI2_APPIMAGE`, next to the scripts, or `PATH`; Linux wrappers call the AppImage with `cli`) for character import,
  palette info/set/reset, bundle export/import, diagnostics export, variation build/validate/install, package listing
  and `lua run`; `tool-info` prints the resolved tool. CI smoke-tests Bash syntax plus automation against a synthetic
  project and parses/runs the PowerShell wrappers on Windows; the release workflow publishes both zips as assets and
  the release notes list them. README, BUILDING and scripts docs updated in English, `pt-BR` and `es`.

### GTK 3 editor dark mode (implemented)

- The GTK 3 editor adds **View -> Dark mode** (localized in English, `pt-BR` and `es`) and toggles the bundled
  Adwaita light/dark variant at runtime through `GtkSettings` (`gtk-theme-name=Adwaita` +
  `gtk-application-prefer-dark-theme`). `UNI2_UI_THEME=dark|light` forces the initial theme; the AppImage GTK hook
  now defaults to dark when the desktop reports no color-scheme preference, while an explicit `prefer-light`
  preference still selects light. Source builds keep the host GTK theme until the option is toggled. Verified with
  real GTK window captures for source dark/light, AppImage-simulated `Adwaita:dark`/`Adwaita:light` and live menu
  toggling; Win32 controls are unchanged.

### AppImage dispatcher for bundled CLI, audit and MCP tools (implemented)

- `packaging/AppRun` (installed by `packaging/build_appimage.sh`) keeps the no-argument default of launching the GTK
  editor and adds direct tool dispatch without extraction: `cli` -> `uni2-sprite`, `audit` ->
  `uni2-sprite-audit`, `mcp` -> `uni2-mcp`, any `uni2-*` binary by name, and `--help` for usage. The build smoke-tests
  `--help`, `cli version` and `mcp --list-tools` on the staged AppDir before packaging. Documentation, Skills and the
  knowledge base remain bundled under `usr/share/doc/uni2-modsprites-addon/`; `--appimage-extract` still exposes the
  full AppDir, and MCP clients can point directly at the AppImage with `args: ["mcp"]`.

### Non-blocking add-on diagnostics export (implemented, in-game verification under investigation)

- Pressing **Diagnostics** in the **Sprite Variations** window no longer blocks the game frame loop. The native
  `OnFrame` callback consumes `diagnostics.request` with the new `takeDiagnosticsRequest` helper (unit-tested for
  selector trimming, default language and request deletion) and starts a low-priority Win32 worker thread
  (`CreateThread` + `THREAD_PRIORITY_BELOW_NORMAL`) that runs `exportVariationDiagnostics` without calling host
  APIs. Completion and error information is published under a critical section and drained by `OnFrame` on the
  game thread, which logs the result and shows the start/completion/failure toast. Only one export runs at a time
  (a request received while busy is consumed and ignored with a warning), and `UNI2_AddonShutdown` waits for and
  closes the worker before unloading the DLL. `Uni2ModSpritesAddon.dll` was rebuilt and installed live; in-game
  responsiveness remains under manual verification.
- The generic palette diagnostics entry above shares this non-blocking add-on path; its CLI/MCP behaviour is
  unchanged.

### Palette-aware bundles and add-on palette overrides (implemented, in-game palette pickup under investigation)

- Bundle palette capture/validation/import: a declared `palette/palette.pal` is authoritative; without it,
  consistent differences at used indices between indexed PNG PLTE tables and a stock project palette are
  captured (index 0 and unused indices ignored); conflicting or non-stock differences are rejected as
  `palette_inconsistent` / `palette_mismatch`. RGBA maps exactly against the target palette (declared, captured or
  project). Import applies the target palette at the end (`paletteApplied` / MCP `palette_applied`), normalizes
  edited PNGs to it, rolls back edits and palette on failure, keeps dry-run in-memory, and counts palette-only
  changes in `writes_performed`; `bundle_validate` runs the same pre-pass read-only and reports every issue.
- Add-on `.pal` override: `manifest.palette` is validated (path exactly `palette.pal`, size, SHA-256, `.pal`
  parse); a selected package's palette is synthesized into a 130-row counted `.pal` (16-byte header
  `{0x0000ffff,1,0,130}` + 130 identical rows with alpha 255, 133136 bytes) and installed atomically as a pair
  with `.cg` at `UNI2-IM/Mods/data/chrNNN/chrNNN.pal` (battle palette only; `_csel`/`_coloredit` untouched).
  Managed `.cg`/`.pal` targets are tracked in `state.json`, catalog entries expose `palette` / `paletteTarget`,
  candidates with conflicting targets are skipped, an unmanaged `.cg` or `.pal` blocks the pair (`skipped == 2`),
  and managed palette removal logs `removed managed palette`. This fixes the green-outfit symptom where a custom
  PNG PLTE was rendered through the stock `.pal`. Unit test `addon_palette_override`.
- Type B variation packages carry the project palette (`variation_build` `palette_override`), and docs/skills
  describe palette authoring, validation and installation.

### Generic AI-oriented palette diagnostics export (implemented, add-on menu click under investigation)

- Added `src/diagnostics/`, a data-driven diagnostics exporter that works for all 28 characters without
  per-character tables: CLI `uni2-sprite diagnostics export (--project DIR | --package DIR) --out DIR [--source
  working|original] [--palette original|active|embedded|custom] [--palette-file FILE.pal] [--label NAME] [--lang
  en|pt-BR|es] [--zip] [--force] [--json]` and MCP `diagnostics_export` (`bundles` domain now 7 tools; 51 tools
  in 11 domains).
- Writes `<label>_Diagnostic.pal` (1176-byte counted palette), `<label>_IndexCounts.csv`,
  `<label>_UsedIndices.png`, `<label>_DiagnosticSprites.png`, per-index `masks/index_NNN.png`, `layout.json`,
  `manifest.json`, localized `README.txt` and optional zip, with palette modes `original`, `active`, `embedded`
  and `custom`, structured result fields, read-only source and overwrite guards. Add-on **Diagnostics** button
  writes `diagnostics.request` (`<selector>|<language>`); the native callback consumes the request and runs the
  folder-only export to `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/` with the
  original palette on a background worker thread (see the non-blocking entry below). Add-on
  `diagnostics.request` parsing/export is unit-tested (`addon_diagnostics_export`) and the menu button is covered
  by `addon_menu_lua_contract`.
- Added workflow Skill `export-diagnostics` (47 Skills, 8 workflows), knowledge fact (80 facts),
  `docs/DIAGNOSTICS_EXPORT.md` (+ pt-BR/es) and diagnostics tests/schemas; `docs/MCP_TOOLS_REFERENCE.md` and
  repository checks updated (51 MCP tools, 80 facts, 47 Skills).

### Read-only per-sprite bundle validation (implemented)

- Added `uni2-sprite bundle validate --project DIR --bundle PATH [--format F] [--accept-rgba] [--json]` and MCP
  `bundle_validate` (`bundles` domain now 7 tools): read-only (`writesPerformed` / `writes_performed = false`)
  validation against the project `.cg` that reports every issue in one pass instead of stopping at the first
  failure, sharing `validateBundle` with the import path.
- Checks container archive rules; `manifest.json` (`format`, `kind`, character id, non-empty sprite list; file
  size/hash mismatches are warnings); optional `palette/palette.pal` declaration, presence and parse; and every
  manifest sprite (editable id, `sprites/%04d.png` name, dimensions against project and manifest, 8-bit
  palette-indexed PNG or exact RGBA opt-in, alpha/unmatched/ambiguous colour diagnostics with samples, pixels
  inside stored alignment spans, `.cg` write probe on a copy, original pixel comparison for `changed_pixels`).
- Issues carry `code`, `severity` (`error`/`warning`), `scope`, `spriteId` (`-1` for bundle-level), `file` and
  `message`; structural failures return early only for `archive_invalid`, `manifest_missing` and
  `manifest_invalid`. Per-sprite records expose every measurement even when another check failed, and `valid` is
  true only when `errorCount == 0`. Importable RGBA limits and strict bundle entries are unchanged.
- Added the `validate-bundle` workflow Skill (47 Skills, 8 workflows) documenting every rule, issue code,
  per-sprite CLI/MCP field and fix, plus `bundle_validation` unit/integration/MCP tests and documentation
  (+ pt-BR/es). MCP tools grew to 51 in 11 domains and the knowledge base to 80 facts.

### Game import and editable sprite bundles (implemented)

- Read-only game-folder discovery (`game list` / MCP `game_list_characters`) for `<root>/chrNNN`,
  `<root>/data/chrNNN`, `UNI2-IM/Packs/*/data/chrNNN` and direct `UNI2-IM`/`Packs`/`data` roots; only folders
  containing `.cg` are listed and optional `.pal`/`.pat`/`.ha6` availability is reported.
- Direct project import from the game (`game import` / MCP `game_import_character`) with optional palette
  override, extraction by default, and refusal to create projects inside the game root, `data/chrNNN` or
  `UNI2-IM`.
- Editable sprite bundles (`bundle export|validate|inspect|import`, MCP
  `bundle_export|bundle_validate|bundle_inspect|bundle_import`): directory, `.zip`, `.tar` and `.tar.gz`/`.tgz`
  containers with `manifest.json`, indexed PNGs and optional `palette/palette.pal`. Bounded in-memory readers
  reject traversal/absolute paths, duplicates, symlinks, encryption, unsupported compression, ZIP64, bad CRCs and
  malformed/multi-member gzip; import validates every entry and probes PNGs through the `.cg` writer before
  transactionally editing `edits/` (with rollback), supports dry-run, manifest hash warnings, RGBA opt-in,
  overwrite/confirmation guards and initially kept the project palette unchanged (palette capture/apply is described in the newer section above).
- Added `src/bundles/` (`sprite_bundles`), CLI `game`/`bundle` commands, MCP `bundles` domain (7 tools; 51 tools
  in 11 domains / 11 domain binaries), unit/integration/MCP tests and `docs/BUNDLE_TRANSFER.md` (+ pt-BR/es).
- Knowledge base grew to 80 facts; Skills library grew to 47 Skills (new `bundle-and-game-transfer` and
  `validate-bundle` workflow Skills plus updated character/general/workflow Skills); docs, schemas, MCP notes and
  repository checks updated (51 tools, 11 domains).

### Hybrid UNI2-IM add-on and Mod pipeline (implemented, runtime experimental)

- Replaced the earlier UNI2-IM source integration with a hybrid add-on in `src/addon/` (`addon.ini` +
  `menu.lua` + `Uni2ModSpritesAddon.dll`, `Id = uni2-modsprites-addon`, `Entry = menu.lua`,
  `Native = Uni2ModSpritesAddon.dll`, UNI2-IM add-on API v7 + Lua UI API). No UNI2-IM patches/hooks are used.
- `Uni2ModSpritesAddon.dll` exports `UNI2_AddonInit`/`UNI2_AddonShutdown`, scans
  `UNI2-IM/Palettes/<Character>/<Variation>/`, validates Type B manifests/hashes, writes `catalog.json` (including
  invalid candidates and their problem) and materialises the selected `sprites/chrNNN.cg` to
  `UNI2-IM/Mods/data/chrNNN/chrNNN.cg`. Settings `Enabled` and `Variation` live under
  `Addon.uni2-modsprites-addon`; empty `Variation` auto-applies when exactly one valid package exists for a
  character, `none` applies nothing, and comma/semicolon/pipe selectors choose among multiple packages. Managed
  overrides are tracked in `state.json`; only previously managed unchanged files are removed, and unmanaged files
  are never overwritten.
- `menu.lua` adds the **Sprite Variations** window to UNI2-IM's `F1 -> Mod` launcher cards: package list per
  character from `catalog.json`, active markers from `state.json`, per-variation **Use**, per-character **Use none
  (vanilla)**, global **Auto** / **None**, enable toggle and **Refresh packages**, localised in English,
  Portuguese and Spanish. It writes `Enabled`/`Variation` through the host config API plus `apply.request` /
  `rescan.request`; the native `OnFrame` callback polls those requests (~400 ms) and switches selections live
  without restarting the game.
- `tools/verify_addon.py` statically verifies the PE32 DLL exports/imports. `tools/assemble_mod.py`, CMake target
  `uni2-mod`, `tools/build_mod.ps1`, `inbox/` and the GitHub Actions CI/release Mod job now stage the add-on under
  `UNI2-IM/Addons/Uni2-ModSprites-Addon/` (including `menu.lua`) plus validated packages under
  `UNI2-IM/Palettes/`; the Mod zip no longer ships UNI2-IM binaries. Variation package validation now accepts only
  `data/chrNNN/chrNNN.cg` targets.
- Game discovery no longer scans `UNI2-IM/Patches`; sources are `data`, `pack:<name>` or `custom`.
- Added unit coverage (`addon_apply_variation`: apply, idempotence, disable/removal, unmanaged protection,
  selector behaviour; `addon_catalog_and_none_selector`: catalog output, invalid candidates, `none` selector and
  menu requests; `addon_menu_lua_contract`: Lua host-stub window/buttons/actions), a disposable-layout smoke test,
  Lua 5.4 syntax check and a MinGW i686 cross-build verified by `tools/verify_addon.py`. Loading inside the real
  UNI2-IM host/game remains pending.
- Recorded Linux test run: 3177 unit checks (including the three add-on suites and `bundle_validation`), 235
  integration checks and 1390 MCP checks (4802 checks, 0 failures).

## 0.1.0 — 2026-12-29 (initial public repository state)

### Identity and repository

- Project, generator strings, desktop titles, MCP server info and documentation identify as
  **Uni2-ModSprites-Addon**; executable names remain `uni2-sprite`, `uni2-sprite-editor`, `uni2-sprite-audit` and
  `uni2-mcp*`.
- English is the default language for code, docs, UI and knowledge. Portuguese (`pt-BR`) and Spanish (`es`)
  documentation added (`README.pt-BR.md`, `README.es.md`, `docs/pt-BR/`, `docs/es/`, localized character docs);
  desktop UI supports `UNI2_UI_LANG` (`en` default, `pt-BR`, `es`).
- Added MIT `LICENSE` (Copyright 2026 MrWest), `THIRD_PARTY_NOTICES.md`, `.gitignore`, `inbox/`.

### Core, formats, editor and CLI (implemented)

- `.cg` BMP Cutter3 parser/writer with span validation; `.pal` stock and UNI2-IM parser + custom writer; read-only
  `.pat`/`.ha6` parsers.
- Project workflow: create, extract (8-bit indexed PNG preserving palette indices + metadata), list, export,
  compare, import (indexed or unambiguously mapped RGBA), revert, validate, palette set/reset/info.
- Reconstruction with in-place pixel writes, re-parse validation, no-edit byte-identical round-trip.
- Type B variation packages (`manifest.json`, rebuilt `.cg`, edited PNGs, optional `palette.pal`), validation,
  install/list under `<UNI2-IM>/Palettes/`.
- GTK 3 (Linux) and Win32/GDI (Windows) desktop frontends sharing `EditorModel` (English default UI, `UNI2_UI_LANG`
  translations).
- `uni2-sprite-audit` headless per-character pipeline audit; 28/28 characters pass.
- Recorded Linux test run: 1304 unit checks, 134 integration checks and 958 MCP checks.

### AI and automation (implemented)

- Headless MCP servers: `uni2-mcp` plus 10 domain binaries, 44 tools in 10 domains, JSON-RPC 2.0 stdio (newline
  and `Content-Length` framing), input/output schema validation, structured results, audit log, write guards.
- Sandboxed read-only Lua 5.4 automation (`app.*`, `log`, `fail`, limits, no `os/io/package/debug/require/load`).
- Shared knowledge base (`knowledge/index.json`, 76 facts with classifications and sources), per-character docs
  in `characters/` (7 documents each; en + pt-BR + es), Skills library (`skills/general`, `skills/workflows`,
  `skills/characters`, `skills/palettes`), MCP client configs (`docs/mcp/`).

### UNI2-IM integration and Mod build (initial; superseded by the native add-on in Unreleased)

- Initial UNI2-IM integration and Mod packaging were introduced; they were later replaced by the native add-on
  described in the Unreleased section, which removes any dependency on a modified UNI2-IM build.
- Mod pipeline: `tools/assemble_mod.py`, CMake target `uni2-mod`, `tools/build_mod.ps1`, `inbox/` validation flow,
  `BUILD_INFO.json` with package hashes, Mod folder/zip output.
- GitHub Actions: `ci.yml` (Linux tests/check/AppImage + Windows MSVC build/tests) and `release.yml` (Linux
  AppImage, Windows `.exe` zip, Mod zip, GitHub Release with `SHA256SUMS.txt` on tags `v*`).

### Documentation (implemented)

- Added `EDITOR_GUIDE`, `PROJECT_FORMAT`, `BUILDING`, `CONTRIBUTING`, `SECURITY`, `ROADMAP`, `CHANGELOG`,
  `AI_INTEGRATION`, `MCP_ARCHITECTURE`, `MCP_INSTALLATION`, `SKILLS_GUIDE`, `AI_WORKFLOWS`, `AI_SECURITY`,
  `MOD_BUILDING`, `PALETTE_STUDIO`, plus pt-BR/es copies.

### Known gaps / experimental

- In-game validation (native add-on loading, `Mods/data` override pickup, rendering, animation playback, reload
  timing, P1/P2 conflict) pending manual test; checklist in `docs/MOD_BUILDING.md`.
- Windows runtime behavior (GUI, dialogs) not exercised in this environment; CI runs Windows tests.
- `.pal` byte-preserving rewrite and full PAL Color Studio are **planned** (only primitives exist).
- `.ha6` Shift-JIS decoding and `PPTP` semantics unknown.
- MCP tool count for palettes remains 4 project-palette tools until PAL Color Studio is implemented.

## Planned next

- PAL Color Studio (core + CLI + MCP + UI + Skills + tests, see `docs/PALETTE_STUDIO.md`).
- Real-game validation pass and documented per-character in-game results.
- Byte-preserving `.pal` round-trip and palette/character mapping analysis.
