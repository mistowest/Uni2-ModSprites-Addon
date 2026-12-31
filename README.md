# Uni2-ModSprites-Addon

**Author: MrWest** · [Português (pt-BR)](README.pt-BR.md) · [Español](README.es.md)

Desktop sprite editor, headless C++ core, CLI, MCP servers and UNI2-IM Mod tooling for
**UNDER NIGHT IN-BIRTH II Sys:Celes** battle sprites (`chrNNN.cg`), with real pixel editing, lossless
reconstruction and Type B sprite-variation packages for
[UNI2-Improvement-Mod](https://github.com/Zanaylo/UNI2-Improvement-Mod) (UNI2-IM).

The project edits **real indexed pixels inside `.cg` archives**: a hat, costume change or recolour is painted
into the sprite pixels themselves and rebuilt into a `.cg` package.

> **Status:** Phase 1 (formats, projects, reconstruction, editor, CLI, Type B packages), Phase 2
> (28-character audit, knowledge base, MCP servers, Skills, documentation in English/pt-BR/es) and transfer
> workflows (direct game-folder import and editable PNG bundles) are implemented and covered by automated tests. MSVC builds of the Windows tools and Mod are produced by GitHub Actions;
> **in-game validation of sprite/palette variations has not been performed** (status *Under investigation*).
> PAL Color Studio is specified and **planned**, not implemented; only project-palette primitives exist.
> See [docs/ROADMAP.md](docs/ROADMAP.md) for the honest per-area state.

No game files, extracted sprites or proprietary binaries are included in this repository.

## Features

- **Formats** (C++17, no game dependency): `.cg` parser/writer (BMP Cutter3), `.pal` stock/UNI2-IM reader and
  custom container writer, read-only `.pat` and `.ha6` parsers.
- **Projects**: copy originals with SHA-256, extract supported sprites to 8-bit indexed PNG + JSON metadata,
  store edits separately from originals, validate integrity before every write/package step.
- **Editing**: index-preserving indexed PNG workflow; import rejects dimension changes, out-of-span pixels and
  ambiguous RGBA colours; compare original/modified; revert; external-editor round-trip.
- **Reconstruction**: overwrite only edited pixel span bytes in a copy of the original `.cg`, re-parse and
  verify, second-pass round-trip; zero edits means byte-identical output. `.ha6`, `.pat` and gameplay data are
  never modified.
- **Game import & editable bundles**: discover character folders in a local game installation or `UNI2-IM`
  Packs tree (read-only) and import into a new project; export editable PNG bundles (`directory`, `.zip`,
  `.tar`, `.tar.gz`/`.tgz`) with `manifest.json` and hashes, validate every sprite/rule read-only
  (`bundle validate` / `bundle_validate`), inspect them, and re-import edited PNGs transactionally with dry-run
  and overwrite guards. Import captures a declared `palette/palette.pal` or a consistent indexed-PNG palette and
  switches the project palette to it (`palette_applied`); mismatches are rejected as `palette_mismatch` /
  `palette_inconsistent`.
- **Variation packages (Type B)**: manifest format 2 — `manifest.json` (`uni2-sprite-variant`) + rebuilt
  `chrNNN.cg` + optional `palette.pal`, with sprite metadata, safety flags, target allow-list and hashes;
  validated before install/staging under `UNI2-IM/Palettes`. Legacy format 1 packages (with edited PNGs) remain
  readable and `tools/assemble_mod.py` compiles them to format 2.
- **Diagnostics export**: `uni2-sprite diagnostics export` / MCP `diagnostics_export` (and the add-on's
  **Diagnostics** button) write a generic AI-oriented diagnostic bundle for any character: counted diagnostic
  `.pal`, used-index chart, sprite overview, per-index 1-bit masks, index-count CSV, `layout.json`,
  `manifest.json` and a localized README. See [docs/DIAGNOSTICS_EXPORT.md](docs/DIAGNOSTICS_EXPORT.md).
- **Desktop editor**: GTK 3 on Linux, Win32/GDI on Windows; English by default with `UNI2_UI_LANG=en|pt-BR|es`
  (or locale fallback) and GTK `View -> Dark mode` / `UNI2_UI_THEME=dark|light`. Create/open project, sprite list
  with thumbnails, zoom, backgrounds, compare, indexed palette panel, pixel tools, external editor, validate,
  build/install package.
- **CLI**: `uni2-sprite` (project, sprite, palette, package, game, bundle, diagnostics, Lua commands) and
  `uni2-sprite-audit`.
- **MCP servers**: `uni2-mcp` plus eleven domain binaries (`uni2-mcp-{projects,formats,sprites,animations,palettes,
  reconstruction,characters,variations,bundles,scripts,knowledge}`), **51 schema-validated tools** in 11 domains,
  JSON-RPC 2.0 stdio (newline or `Content-Length` framing), audit log, write guards.
- **Lua automation**: sandboxed read-only Lua 5.4 (`app.*`, `log`, `fail`, budgets; no `os`/`io`/`package`/`debug`).
- **UNI2-IM hybrid add-on**: `addon.ini` + `menu.lua` (Lua UI) + `Uni2ModSpritesAddon.dll` (add-on API v7) scan
  `UNI2-IM/Packs/ModSprites/<Character>/<Variation>/`, validate Type B packages (battle archive plus optional
  `csel`/`ava` assets) and generate one selectable `<Variation>.pal` per valid package under
  `UNI2-IM/Palettes/<Character>/` without overwriting unrelated palettes. A single background worker thread owns
  scanning, validation, INI polling, palette writes, catalog/status output and battle archive preload/SHA-256.
  Choosing that generated palette in the normal in-game palette menu activates the variation for that side; in
  battle the add-on swaps the matching `chrNNN.cg` in memory through a **shadow palette owner** (per-side, so P1
  and P2 can wear different variations of the same character) and never writes `.cg` to `UNI2-IM/Mods/`.
  Selection, character select, lobby and picker previews always show the original sprites; stock/foreign
  selections keep the original archive, and generated palettes are suppressed from online palette/lobby sharing.
  The **Sprite Variations — Status** window (`F1 -> Mod`) is a read-only status/diagnostics view of packages,
  palette state/collisions, hook and battle counters, per-variant preload/shadow-owner state, local selection and
  the last apply report; it has an **Enabled** toggle, **Refresh packages** and a per-variation **Diagnostics**
  button (`diagnostics.request`) exported on a low-priority background thread. Requests are applied live without
  restarting the game. Unit/contract/smoke tested and PE-verified; loading inside the real game, palette hooks,
  shadow owner rendering and online suppression are pending manual verification.
- **Mod build**: `tools/assemble_mod.py`, CMake `uni2-mod` target, `tools/build_mod.ps1` and `inbox/` flow:
  drop validated character packages in `inbox/`, build the Mod folder/zip with the hybrid add-on staged under
  `UNI2-IM/Addons/Uni2-ModSprites-Addon/` without touching game `data/`.
- **AI layer**: knowledge base (`knowledge/index.json`, 80 classified facts), per-character documentation
  (`characters/`, 28 characters × 7 docs × en/pt-BR/es), **47 Skills** (`skills/`), MCP client configs
  (`docs/mcp/`), end-to-end workflows.
- **Documentation**: English default with complete `pt-BR` and `es` versions under `docs/pt-BR/` and
  `docs/es/`.

## Download / releases

GitHub Actions (`.github/workflows/release.yml`) builds and attaches on tags `v*` (or manual dispatch):

- **Windows `.exe` bundle** (`Uni2-ModSprites-Addon-<version>-windows-x64.zip`): editor, CLI, audit tool, MCP
  servers and documentation.
- **Linux AppImage** (`Uni2-ModSprites-Addon-<version>-x86_64.AppImage`): GTK 3 editor (dark by default when the
  desktop reports no color-scheme preference, with `View -> Dark mode`), plus CLI, audit tool and MCP servers. The
  dispatcher runs them without extracting: `cli`, `audit`, `mcp`, any `uni2-*` tool, or no argument for the editor.
- **Standalone script packs** (`Uni2-ModSprites-Addon-<version>-scripts-linux.zip` and
  `Uni2-ModSprites-Addon-<version>-scripts-windows.zip`): ready-to-use Bash/PowerShell wrappers for the CLI
  (character import, palettes, bundles, diagnostics, variation packages, Lua sandbox examples) plus read-only Lua
  examples, README and LICENSE. Point them at the AppImage/binary with `UNI2_APPIMAGE`/`UNI2_SPRITE` or place them
  next to it; see [scripts/README.md](scripts/README.md).
- **Mod** (`Uni2-ModSprites-Addon-<version>-mod.zip`): hybrid UNI2-IM add-on
  (`UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}`) plus assembled Type B
  packages; add your own packages through `inbox/` or build locally with `tools/build_mod.ps1`.

Release assets include `SHA256SUMS.txt`. The workflows run on GitHub when the maintainer pushes; nothing is
published from the development environment.

## Quick start (Linux)

```bash
sudo apt-get install build-essential cmake ninja-build pkg-config libgtk-3-dev python3
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure

# CLI
./build/uni2-sprite --help
./build/uni2-sprite project create --name "My Project" \
  --cg /path/to/chr007.cg --pal /path/to/chr007.pal --pat /path/to/chr007.pat \
  --ha6 /path/to/chr007.ha6 --out /tmp/my-project
./build/uni2-sprite extract --project /tmp/my-project
./build/uni2-sprite export --project /tmp/my-project --id 8 --out sprite8.png --indexed
./build/uni2-sprite import --project /tmp/my-project --id 8 --png edited8.png
./build/uni2-sprite validate --project /tmp/my-project

# Game-folder discovery/import and editable bundles
./build/uni2-sprite game list --root /path/to/game --hashes
./build/uni2-sprite game import --root /path/to/game --character chr007 --out /tmp/character-project
./build/uni2-sprite bundle export --project /tmp/character-project --out /tmp/character-bundle.zip --format zip
./build/uni2-sprite bundle inspect --bundle /tmp/character-bundle.zip
./build/uni2-sprite bundle import --project /tmp/character-project --bundle /tmp/character-bundle.zip --dry-run

# Diagnostics export (CLI; also available through MCP diagnostics_export and the add-on menu)
./build/uni2-sprite diagnostics export --project /tmp/character-project --out /tmp/character-diagnostics --lang en

# Desktop editor (UNI2_UI_LANG=pt-BR or es for localized UI)
./build/uni2-sprite-editor

# MCP (newline-delimited JSON-RPC over stdio; see docs/MCP_INSTALLATION.md)
./build/uni2-mcp --list-tools

# Release AppImage dispatcher (default opens the editor; no extraction needed)
./Uni2-ModSprites-Addon-<version>-x86_64.AppImage --help
./Uni2-ModSprites-Addon-<version>-x86_64.AppImage cli --help
./Uni2-ModSprites-Addon-<version>-x86_64.AppImage mcp --list-tools
./Uni2-ModSprites-Addon-<version>-x86_64.AppImage --appimage-extract  # docs/skills under squashfs-root/usr/share/doc/
```

Windows (MSVC) build, MinGW cross-build and the Mod build are documented in [docs/BUILDING.md](docs/BUILDING.md)
and [docs/MOD_BUILDING.md](docs/MOD_BUILDING.md).

## Repository layout

```
src/core/            filesystem, SHA-256, JSON, version
src/formats/         .cg, .pal, .pat, .ha6 parsers and writers
src/image/           indexed/RGBA PNG, checker/background rendering, scaling
src/extraction/      sprite catalog, animation references, statistics
src/reconstruction/  in-place .cg rebuild + validation
src/project/         project layout, extraction, imports, edits, validation
src/integration/     Type B variation packages (build/validate/install/list)
src/bundles/         game-folder import + editable PNG bundle export/inspect/import
src/diagnostics/     generic AI-oriented palette-index diagnostics export
src/editor/          EditorModel, GTK 3 frontend, Win32/GDI frontend, UiText localisation
src/lua/             sandboxed Lua 5.4 automation
src/mcp/             MCP stdio server, registry, 11 tool domains
src/cli/             uni2-sprite and uni2-sprite-audit
src/addon/           hybrid UNI2-IM add-on: menu.lua + native DLL (API v7) + addon.ini manifest
tests/               unit, integration, MCP tests and synthetic fixtures
third_party/         lodepng, Lua 5.4 (licences in THIRD_PARTY_NOTICES.md)
docs/                documentation (en) + docs/pt-BR + docs/es + docs/mcp configs
knowledge/           shared knowledge base (facts with classification and source)
characters/          28 characters × 7 documents (en, pt-BR, es)
skills/              Skills library (general, workflows, characters, palettes)
mcp/                 schemas, server notes and tool notes
tools/               generators, assemblers and repository validators
scripts/             local verify scripts (Linux/macOS and Windows)
packaging/           AppImage script, desktop file, generated icon
inbox/               drop valid Type B packages here for the Mod build
```

## Documentation

| Document | Content |
|---|---|
| [ARCHITECTURE.md](docs/ARCHITECTURE.md) | layers, data flow, module map |
| [TECHNICAL_DECISIONS.md](docs/TECHNICAL_DECISIONS.md) | decisions and rejected alternatives |
| [FORMAT_SUPPORT.md](docs/FORMAT_SUPPORT.md) | `.cg/.pal/.pat/.ha6` support matrix |
| [SPRITE_EXTRACTION.md](docs/SPRITE_EXTRACTION.md) | extraction pipeline |
| [SPRITE_RECONSTRUCTION.md](docs/SPRITE_RECONSTRUCTION.md) | reconstruction and safety rules |
| [PALETTE_INTEGRATION.md](docs/PALETTE_INTEGRATION.md) | palette formats, generated palettes, battle shadow owners and hybrid UNI2-IM add-on integration |
| [PALETTE_STUDIO.md](docs/PALETTE_STUDIO.md) | planned PAL Color Studio and current gaps |
| [EDITOR_GUIDE.md](docs/EDITOR_GUIDE.md) | desktop editor usage |
| [PROJECT_FORMAT.md](docs/PROJECT_FORMAT.md) | project directory format |
| [BUNDLE_TRANSFER.md](docs/BUNDLE_TRANSFER.md) | game-folder discovery/import, editable PNG bundles and read-only bundle validation |
| [DIAGNOSTICS_EXPORT.md](docs/DIAGNOSTICS_EXPORT.md) | generic palette-index diagnostics export (CLI, MCP, add-on menu) |
| [BUILDING.md](docs/BUILDING.md) | Linux/Windows builds, tests, AppImage |
| [MOD_BUILDING.md](docs/MOD_BUILDING.md) | Mod pipeline, `inbox/`, hybrid add-on packaging, release workflow |
| [AI_INTEGRATION.md](docs/AI_INTEGRATION.md) | AI layer overview |
| [MCP_ARCHITECTURE.md](docs/MCP_ARCHITECTURE.md) | MCP server, transport, validation, write guards |
| [MCP_INSTALLATION.md](docs/MCP_INSTALLATION.md) | MCP client setup and client configs |
| [MCP_TOOLS_REFERENCE.md](docs/MCP_TOOLS_REFERENCE.md) | all 51 MCP tools (also pt-BR/es) |
| [SKILLS_GUIDE.md](docs/SKILLS_GUIDE.md) | Skills library |
| [AI_WORKFLOWS.md](docs/AI_WORKFLOWS.md) | end-to-end agent workflows |
| [CHARACTER_COMPATIBILITY.md](docs/CHARACTER_COMPATIBILITY.md) | 28-character matrix (also pt-BR/es) |
| [AI_SECURITY.md](docs/AI_SECURITY.md) | AI/MCP security model |
| [CONTRIBUTING.md](docs/CONTRIBUTING.md) | contribution rules |
| [SECURITY.md](docs/SECURITY.md) | core safety invariants |
| [ROADMAP.md](docs/ROADMAP.md) | honest status per area |
| [CHANGELOG.md](docs/CHANGELOG.md) | version history |
| [docs/mcp/](docs/mcp/) | client configuration examples |
| [docs/pt-BR/](docs/pt-BR/README.md) · [docs/es/](docs/es/README.md) | localized documentation indexes |

## Verification summary

- CTest suites pass locally: 3177 unit checks (including the add-on `addon_apply_variation`,
  `addon_catalog_and_none_selector` and `addon_menu_lua_contract` suites and `bundle_validation`), 235 integration
  checks and 1390 MCP checks — 4802 checks, 0 failures (see [CHANGELOG.md](docs/CHANGELOG.md) for the recorded run).
- `uni2-sprite-audit`: 28/28 stock characters pass project creation, extraction, unchanged import, 2-pixel edit,
  validated reconstruction, dimension-change rejection, revert and Type B package validation.
- `tools/check_repo.py` and `tools/validate_skills.py` run in CI and locally.
- Not yet verified: loading the add-on inside the real UNI2-IM host, execution of Windows binaries in this
  environment, menu selection/rendering/playback inside the running game (including shadow palette owner
  creation), Windows CI run. Tracked in [ROADMAP.md](docs/ROADMAP.md).

## Author and licence

Created by **MrWest**.

Project code is MIT-licensed (see [LICENSE](LICENSE)). Bundled third-party components: lodepng (zlib licence)
and Lua 5.4 (MIT). See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
