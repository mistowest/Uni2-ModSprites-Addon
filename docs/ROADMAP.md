# Roadmap and Honest Status

Status labels: **Implemented** (code exists), **Validated** (covered by automated tests / checked as noted),
**Experimental** (implemented but not fully verified), **Planned** (not implemented), **Blocked** (cannot be
executed in this environment).

## Phase 1 — sprite pipeline, editor, CLI and packaging

| Area | Status | Evidence / notes |
|---|---|---|
| `.cg` parse/read/write (8bpp typeId 0 inline spans) | Implemented, Validated | unit + integration tests; 28/28 stock characters audited |
| `.pal` stock/UNI2-IM parse and custom single-palette write | Implemented, Validated | `PalFile.cpp`; round-trip of project palette; byte-preserving unknown-data rewrite not implemented |
| `.pat` / `.ha6` read-only parsers | Implemented, Validated | structural statistics, sequence/frame/layer mapping |
| Project create/extract/import/revert/validate | Implemented, Validated | synthetic tests + 28-character audit |
| Reconstruction round-trip | Implemented, Validated (automated) | no-edit byte-identical, 2-pixel edit → 2 bytes, dimensions/spans enforced |
| Type B variation package build/validate/install | Implemented, Validated (automated) | manifest format 2 (legacy format 1 readable), optional derived `csel`/`ava` assets, manifest hashes/safety flags, validator tests, validated variation packages |
| GTK 3 desktop editor (Linux) | Implemented, Experimental | compiles and links against GTK 3; interactive GUI not exercised in this environment; shared `EditorModel` covered by unit tests |
| Win32/GDI desktop editor | Implemented, Experimental | MSVC/MinGW builds compile; not executed on Windows in this environment (CI builds it) |
| CLI (`uni2-sprite`, `uni2-sprite-audit`) | Implemented, Validated | integration tests + audit run |
| Lua sandbox automation | Implemented, Validated | unit + MCP tests (sandbox escapes rejected, budget enforced) |
| Game-folder import + editable sprite bundles (directory/ZIP/TAR/TGZ) | Implemented, Validated | unit, integration and MCP tests for discovery, export, read-only bundle validation, inspect, transactional import, palette capture and archive safety |
| Bundle palette capture + generated selectable palettes + diagnostics export | Implemented, Validated (automated) | palette pre-pass/`palette_mismatch`/`palette_inconsistent`, generated 1176-byte `Palettes/<Character>/<Variation>.pal` per valid package with collision protection, CLI/MCP/add-on diagnostics export; in-game palette pickup and hooks pending manual verification |
| MCP servers (11 domains, 51 tools) | Implemented, Validated | MCP integration checks in the Linux test run |
| Windows build (MSVC workflow / MinGW cross) | Workflow prepared; MinGW PE32 cross-build links | MinGW binaries not executed; MSVC job runs on GitHub Actions |
| GitHub Actions CI/release (Linux + Windows + AppImage + Mod) | Implemented (workflow) | Not yet executed on GitHub from this environment; tag `v*` publishes release assets |
| AppImage packaging | Implemented (script) | `packaging/build_appimage.sh`; built by CI/release workflow |
| Mod build (`uni2-mod`, `tools/build_mod.ps1`, `inbox/`) | Implemented, Partially validated | local assembly tested with a validated variation package + staged add-on; hybrid add-on built by Windows workflow |
| Hybrid UNI2-IM add-on (`src/addon/`, API v7 + Lua UI) | Implemented, Experimental | `addon_apply_variation`, `addon_catalog_and_none_selector`, `addon_palette_override`, `addon_palette_collisions_and_adoption`, `addon_legacy_state_migration_and_cleanup`, `addon_diagnostics_export`, `variant_csel_ava_assets`, `addon_menu_lua_contract` unit checks, Lua 5.4 syntax check, disposable-layout smoke test, MinGW i686 PE/export verification; worker thread, battle shadow palette owners (per-side P1/P2), palette hooks, online suppression and real host/game load pending manual verification |
| In-game validation (add-on loading, worker responsiveness, palette hooks/wear, shadow palette owner creation and battle rendering, P1/P2 per-side variants, selection/lobby original rendering, online suppression, reload, Diagnostics button) | Pending manual test | checklist in `MOD_BUILDING.md`; no game instance exercised here |

## Phase 2 — compatibility, AI layer and collaboration

| Area | Status | Notes |
|---|---|---|
| Per-character automated audit (28 chars) | Implemented, Validated | `uni2-sprite-audit`; report outside repo |
| Central compatibility matrix with separate stages | Implemented, Validated | generated in en, pt-BR, es; in-game column honestly `Under investigation` |
| Per-character documentation (`characters/`) | Implemented, Validated | 7 docs per character + pt-BR/es translations |
| Shared knowledge base (`knowledge/index.json`) | Implemented, Validated | 80 facts with classification and sources |
| MCP tools + schemas + docs | Implemented, Validated | `mcp/schemas/`, `docs/MCP_TOOLS_REFERENCE.md` (en/pt-BR/es), `mcp/servers`, `mcp/tools` |
| Skills library (`skills/`) | Implemented, Validated by `validate_skills.py` | 47 Skills: 3 general, 8 workflows, 8 palette, 28 generated character Skills |
| Agent workflows and security docs | Implemented (documentation) | `AI_WORKFLOWS.md`, `AI_SECURITY.md`, `AI_INTEGRATION.md`; executed manually via MCP tests/scripts |
| MCP client configs (`docs/mcp/`) | Implemented | examples for common clients |
| Repository checks, CI, multi-language docs | Implemented | `tools/check_repo.py`, `tools/validate_skills.py`, `docs/pt-BR`, `docs/es`, UI language env |
| Real agent-driven end-to-end runs (external LLM clients) | Not performed here | workflows are documented and the underlying MCP calls are covered by tests/scripts |

## Planned — PAL Color Studio

The full palette studio requested for the next phase is **planned, not implemented** beyond the existing
project-palette primitives (`uni2-sprite palette set/reset/info`, `PalFile` parser/writer, 4 MCP palette tools).
See [PALETTE_STUDIO.md](PALETTE_STUDIO.md) for the specification and current gaps:

- Palette library, `.pal` inspector/editor, color groups, live sprite preview, variations, history/undo-redo.
- CLI `palette list|inspect|create|import|export|compare|validate|preview|build` and 15 palette MCP tools.
- Palette Skills under `skills/palettes/` (seed skills created; they describe the current primitives and planned
  APIs honestly).
- Byte-preserving rewrite of unknown `.pal` sections.
- Palette-character mapping analysis with explicit "indeterminate" results.

## Known limitations / blocked items

- **In-game validation** cannot be completed in the Linux build environment without the running game; requires a
  Windows host with the game and UNI2-IM. Checklist provided.
- **MSVC add-on build** is not runnable here (no Visual Studio); the release/CI workflows build the Win32 add-on on
  Windows, and the MinGW i686 cross-build is verified statically here.
- **Windows binaries** cross-compiled with MinGW are not executed here (no 32-bit Wine); CI runs tests on Windows.
- **`.ha6` Shift-JIS/CP932** names are shown as ASCII previews; `PPTP` semantics (parts 992+) are unknown.
- **Span geometry** is fixed: art cannot exceed image dimensions or stored alignment spans.
- **Battle-only swap**: the add-on renders variations only in battle through an in-memory shadow palette owner;
  selection, character select, lobby and picker previews always show original sprites, and the package
  `csel`/`ava` archives are validated but not used at runtime. A match already in progress keeps the owner it
  was built with; leave and re-enter after changing the selection.
- **`uni2-mathrecorder-addon`** (requested earlier) was not found in this environment; no integration exists.
- **No push/publish** is performed from the development environment; releases are created by GitHub Actions when a
  tag is pushed by the maintainer.
