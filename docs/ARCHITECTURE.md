# Architecture

## Goals

1. Edit real sprite pixels of UNI2 `.cg` archives and rebuild valid `.cg` files without touching gameplay data.
2. Share one C++ core between the desktop editor, the CLI, the audit tool and the MCP servers.
3. Keep every operation inspectable, reversible and safe by default (originals are copied and hashed; writes go to
   project folders or explicitly confirmed package folders).
4. Expose the same capabilities to AI agents through structured MCP tools and a shared knowledge base.

## Layers

```
        +----------------+   +----------------+   +----------------+   +----------------+
        | GTK 3 editor   |   | Win32/GDI      |   | uni2-sprite    |   | uni2-mcp       |
        | (Linux)        |   | editor         |   | CLI + audit    |   | (+ 11 domains) |
        +-------+--------+   +-------+--------+   +-------+--------+   +-------+--------+
                |                    |                    |                    |
                +--------------------+---------+----------+--------------------+
                                                     v
                                          EditorModel / Project
                                                     |
          +------------------+--------------+--------+--------+------------------+
          v                  v              v                 v                  v
   sprite_formats     sprite_extraction  sprite_image   sprite_reconstruction  sprite_lua
   (.cg .pal .pat .ha6) (catalog, .ha6)   (PNG, preview)  (in-place rebuild)     (sandbox)
                                                     |
                                          sprite_integration (VariantPackage)
                                                     |
                                          sprite_bundles (bundles, game import)
                                                     |
                                          sprite_core (Fs, Sha256, Json)
```

Directories:

| Directory | Responsibility | Notes |
|---|---|---|
| `src/core` | filesystem helpers, SHA-256, JSON reader/writer, version | no UI/platform dependency |
| `src/formats` | `CgFile`, `PalFile`, `PatFile`, `Ha6File` | `.cg` writer validates before any write |
| `src/image` | lodepng wrappers: 8-bit indexed PNG, strict RGBA PNG, preview composition, nearest-neighbour scale, side-by-side | |
| `src/extraction` | builds the sprite/animation catalog and per-character statistics | links `.cg` sprites with `.ha6` sequences and `.pat` layers |
| `src/reconstruction` | `Reconstructor`: rebuild a `.cg` from edits, validate, verify round-trip | |
| `src/project` | project creation/open/save, extraction, import, revert, palette attachment, validation | central domain API |
| `src/integration` | Type B variation package build/validate/install/list | manifest + hashes + safety flags; battle `data/chrNNN/chrNNN.cg` plus optional derived `data/_csel/csel_chrNNN.cg` and `grpdat/Network/new/avater/ava_chrNNN.cg` assets |
| `src/addon` | Hybrid UNI2-IM API v7 add-on: `addon.ini`, Lua UI `menu.lua`, native `Uni2ModSpritesAddon.dll` | scans `UNI2-IM/Packs/ModSprites/`, writes `catalog.json`/`status.json`, validates packages, generates selectable `Palettes/<Character>/<Variation>.pal` files, preloads battle archives on a worker thread, swaps the matching battle `.cg` in memory per side through a shadow palette owner only while its generated palette is active in battle, and suppresses online palette/lobby sharing; never writes `.cg` to `Mods/` |
| `src/bundles` | Editable PNG bundle export/inspect/import (`directory`, `.zip`, `.tar`, `.tar.gz`/`.tgz`), read-only game-folder discovery/project import and palette capture/validation | safe archive parsing with entry/size limits, manifest hashes, transactional edits |
| `src/diagnostics` | Generic AI-oriented palette-index diagnostics export for any character (project or validated package) | counted diagnostic `.pal`, charts, per-index 1-bit masks, CSV, layout/manifest/README |
| `src/editor` | `EditorModel` (UI-independent editing state) and two frontends | GTK 3 (Linux), Win32/GDI (Windows) |
| `src/lua` | optional Lua 5.4 sandbox exposing read-only project views | `UNI2_SPRITE_ENABLE_LUA` |
| `src/mcp` | JSON-RPC 2.0 stdio server, schema validation, tool registry, 51 tools in 11 domains, audit log | each domain can run as its own executable |
| `src/cli` | `uni2-sprite` and `uni2-sprite-audit` | exit codes 0/1/2 |

## Data flow: edit and rebuild

1. **Create project** (`Project::create`): copy `chrNNN.cg/.pal/.pat/.ha6` into `original/`, record sizes and SHA-256 in
   `project.json`. Alternatively `game_import` discovers character folders under a game root or `UNI2-IM` tree
   (read-only, only folders containing `.cg`) and creates the same project from the selected candidate.
2. **Extract** (`catalog`): parse `.cg` (images, alignments, pixel spans), `.pat` (statistics), `.ha6` (sequences,
   frames, layer references). Write `extracted/catalog.json`, indexed PNG per supported sprite and metadata JSON.
3. **Edit**: change pixels in the indexed PNG (editor, `sprite_edit_pixels`, or import PNG). On import the core checks
   dimensions, indices and span constraints using `CgFile::writeImage` on an in-memory copy before recording the PNG
   and `edits/edits.json`.
4. **Validate/reconstruct**: `Reconstructor` copies `original/chrNNN.cg`, rewrites only pixel bytes of edited images
   inside their spans, re-parses the result and compares every image and metadata field against the expected bitmap.
   With no edits the result is byte-identical.
5. **Package** (`VariantPackage::build`): write the manifest format 2 package
   `<outputRoot>/<CharacterFolder>/<VariantName>/` with `manifest.json` (asset hashes/sizes, edited sprite
   metadata `{id,width,height}`, optional palette info and safety flags), `sprites/chrNNN.cg` and optional
   `palette.pal`. When the project was created with optional original `csel`/`ava` templates (`--csel`/`--ava`),
   edits whose image names match are also derived into `sprites/csel_chrNNN.cg` (`target
   data/_csel/csel_chrNNN.cg`) and `sprites/ava_chrNNN.cg` (`target grpdat/Network/new/avater/ava_chrNNN.cg`),
   leaving unmatched images from the template intact. `validate` re-checks all hashes, safe paths, targets, `.cg`
   parse and sprite metadata (legacy format 1 also checks PNG hash/decode/pixel round-trip; legacy format 1 is
   battle-only).
6. **Integrate** (optional): install into a UNI2-IM root (`install`) copies the manifest, package assets and
   optional `palette.pal` into `Packs/ModSprites/<Character>/<Variant>/` (`tools/assemble_mod.py` compiles legacy
   format 1 inputs to format 2, refuses PNG files under `Packs/ModSprites` and `Palettes`, and never overwrites
   unrelated `.pal` files). The hybrid add-on (`src/addon/`, `menu.lua` + `Uni2ModSpritesAddon.dll`, add-on API v7
   + Lua UI API) scans valid packages, writes `catalog.json`/`status.json` and generates one selectable
   `Palettes/<Character>/<Variant>.pal` per valid package (from the package `palette.pal`, else from the `.cg`
   embedded palette; 1176-byte UNI2-IM counted palette; collisions preserve unrelated files). Palette selection is
   captured by hooks on `PaletteChoice::Apply`/`RememberFor`/`ForgetFor` plus `ColourSlotMemory::Remember` and an
   INI/worn polling fallback; `BuildLocal`/lobby hooks suppress generated palettes from online sharing. A background
   worker thread owns scanning, validation, INI reads, palette generation, status/catalog writes and battle archive
   preload/SHA-256 checks; `OnFrame` only publishes a lightweight game snapshot, drains queued log/toast messages
   and diagnostics requests, and pre-creates shadow palette owners in scene 15 (`kSceneRoomBattleStart`) before a
   battle. During battle the game's palette-owner function at RVA `0xbf1b0` is detoured: when the requested owner
   belongs to player slot 0/1 and that side wears a ready generated palette, the add-on substitutes a shadow owner
   (built in memory from the package battle `.cg` via the game's own loader `0xa90d0` and initializer `0xa9aa0`,
   never written to disk) and a synthetic cache key (`>= 0x80000000` per variant/request) just for that call,
   restoring the request fields afterwards. Stock/foreign/empty selections, non-player owners and non-local online
   sides keep the original owner. No `.cg` is ever written to `UNI2-IM/Mods/`; `Mods/` only receives hash-verified
   cleanup of legacy managed overrides recorded in `state.json`, where generated palette records now carry
   `battleTarget`/`battleSource`/`battleSha256`/`battleSize`/`active` metadata. Selection, character-select and
   lobby previews always stay on the original sprites; the modification only exists in battle and only for the side
   whose generated palette is active (so P1 and P2 can wear different variations of the same character). The Lua
   menu (`F1 -> Mod -> Sprite Variations — Status`) is a read-only status/diagnostics view that writes `Enabled`,
   `apply.request` / `rescan.request` / `diagnostics.request`; diagnostics exports run on a low-priority background
   worker thread (one at a time, joined at shutdown, completion logged/toasted from `OnFrame`).

## Data flow: editable bundles

`bundle export` writes `manifest.json` (character identity, sprite ids/names/dimensions, PNG sizes and SHA-256
hashes, optional palette metadata), `sprites/NNNN.png` indexed PNGs and optional `palette/palette.pal` as a
directory, ZIP, ustar TAR or single-member gzip TAR. `bundle inspect` is read-only and validates the container,
manifest and PNG/palette structure, reporting manifest hash mismatches for externally edited PNGs. `bundle import`
validates every entry and probes each PNG through `CgFile::writeImage` before touching `edits/`, compares the
manifest character id with the project, skips unchanged sprites, reverts sprites equal to the original and
transactionally writes changed edits (with rollback on failure). Existing saved edits that would change require
explicit overwrite plus confirm flags. Palette resolution runs before GPU/RGBA mapping: a declared
`palette/palette.pal` is authoritative, otherwise differences at used indices in indexed PNG PLTE tables are captured
when the project is stock and must agree across sprites; a declared or captured palette switches the project
palette (`paletteApplied` / `palette_applied`), while mismatches are rejected (`palette_mismatch`,
`palette_inconsistent`). Diagnostics export reads project/package sprites read-only and writes only outside the
source.

## Data flow: MCP

`uni2-mcp` (or a domain binary) reads newline-delimited JSON or `Content-Length` framed JSON-RPC 2.0 from stdin. A
`ToolRegistry` holds `ToolSpec`s with JSON schemas for input and output. `tools/call` validates arguments against the
input schema, runs the handler (same core functions as the CLI), validates the result against the output schema, and
returns `content` (text summary + JSON when small, plus `image/png` for `sprite_render`) and `structuredContent`. Tool
failures return `isError: true`; protocol errors use standard JSON-RPC error codes (`-32700`, `-32600`, `-32601`,
`-32602`). Calls are appended to a JSONL audit log unless disabled.

## Safety boundaries

- The game folder is never a write target of the core. Writers accept explicit project/output paths; guards reject
  paths under `data/chrNNN` or `original/` for reconstructed `.cg` outputs, and `.ha6`/`.pat` outputs everywhere.
  Game-import projects are refused inside the game root, `data/chrNNN` or `UNI2-IM`; bundle export/import refuse
  game paths and `original/`.
- Bundle archives are parsed into memory with entry/size limits and reject traversal, absolute/drive paths,
  duplicates, symlinks, encryption, unsupported compression, ZIP64, bad CRCs and malformed/multi-member gzip.
- `variation_install` and `variation_restore_backup` require `confirm=true`; installing over existing files requires
  `overwrite=true` and creates a backup under the state directory.
- `.cg` writes are limited to 8bpp `typeId == 0`, inline spans, `copyFlag == 0`, no overlaps/out-of-bounds; otherwise
  the file is reported unsupported and never written.
- The add-on installs in-process hooks only on signature/prologue-verified addresses and only in `dinput8.dll`
  (UNI2-IM) plus the host-created battle palette-owner hook at `0xbf1b0`; hook failures are reported in
  `status.json` and never crash the host. It writes only its own generated `Palettes/<Character>/<Variation>.pal`
  files, `state.json`/`catalog.json`/`status.json`, request files and `diagnostics/`, plus hash-verified removal of
  legacy `Mods/` overrides it recorded earlier; unmanaged files are never overwritten or removed.
- The Lua sandbox is read-only and resource-bounded.

## Extension points

- New image encodings: extend `CgFile` only after documenting guarantees; unsupported images are catalogued.
- New palette workflows (PAL Color Studio) are expected to live in a dedicated core module that shares `PalFile` and
  the project/package layers; see `ROADMAP.md`.
- New MCP tools: add a `ToolSpec` + handler in `src/mcp/src/*Tools.cpp`, add tests in `tests/integration/mcp_tests.cpp`,
  regenerate `mcp/schemas/` and `docs/MCP_TOOLS_REFERENCE.md`.
