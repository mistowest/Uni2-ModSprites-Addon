# Technical Decisions

## TD-01: Real sprite pixel editing
**Decision.** All edits change palette indices in real `.cg` sprites and are rebuilt into a valid `.cg` package.
**Why.** Editing the indexed bitmap keeps animations, hit timing and transparency unchanged and works with the
existing UNI2-IM Palettes flow, because every frame reads the same `.cg` structure and palette indices as the
original sprite.
**Consequence.** Art must fit existing image dimensions and stored alignment spans; new pixels outside spans are
rejected.

## TD-02: Indexed 8-bit PNG as the working format
**Decision.** Extracted sprites are 8-bit indexed PNGs with palette indices preserved. RGBA PNG is a preview/export
format; RGBA import is accepted only when every colour maps unambiguously to an active-palette index.
**Why.** `.cg` pixels are palette indices; RGB quantisation would silently change other pixels sharing a palette entry.
**Consequence.** Tools that edit the working PNG must preserve the palette table; the pipeline verifies indices on
import.

## TD-03: In-place reconstruction only
**Decision.** Reconstruction overwrites only the pixel-span bytes of edited images in a copy of the original `.cg`.
No new images, no dimension changes, no table rewriting.
**Why.** The original file can be validated byte-for-byte: with zero edits the output equals the input; with edits only
the changed pixel bytes differ (audited: 2-pixel edit → 2 changed bytes in every stock character).
**Consequence.** All stock characters are `inPlaceSafe`; any file with overlapping/out-of-bounds spans, `copyFlag != 0`
or other encodings is catalogued and never written.

## TD-04: Work only with 8bpp `typeId == 0` inline-span images
**Decision.** Gate editing on `bpp == 8`, `typeId == 0`, `copyFlag == 0`, inline spans inside the file without
overlaps. Everything else is reported as unsupported.
**Why.** Other encodings were not observed in stock character files (0 unsupported across 28 characters) and would need
a format specification to write safely.

## TD-05: Sparse spans are a hard mask
**Decision.** Pixels outside the alignment rectangles of an image are implicitly transparent (index 0) and cannot be
written. `CgFile::writeImage` rejects any non-zero pixel outside spans; `Project::importSpriteImage` validates with
`writeImage` before recording an edit.
**Why.** Those pixels have no storage in the `.cg`; silently dropping them would corrupt edits and break round-trip
guarantees.
**Consequence.** Art must fit the stored alignment rectangles of each reviewed pose; edits that would paint
outside them are rejected.

## TD-06: GTK 3 and Win32/GDI as desktop frontends
**Decision.** Linux uses GTK 3 (pkg-config `gtk+-3.0`); Windows uses Win32/GDI with `WIN32` subsystem. Both sit on the
shared `EditorModel`.
**Why.** Qt 6 Widgets development headers were not available in the environment; GTK 3 was present and Win32 needs no
external dependency. The UI must work on both target families.
**Consequence.** Frontends are platform-specific files (`GtkEditor.cpp`, `Win32Editor.cpp`) with no feature parity
claims beyond what each implements.

## TD-07: Variation package (Type B) layout
**Decision.** `<outputRoot>/<CharacterFolder>/<VariantName>/` containing `manifest.json`, `sprites/chrNNN.cg` and
optional `palette.pal`. Manifest format 2, kind `uni2-sprite-variant`, with SHA-256/size for every asset, edited
sprites as metadata only (`{id, width, height}`), palette info and safety flags. Format 1 packages (with edited
`sprites/NNNN.png` previews) remain readable for legacy validation and migration.
**Why.** The folder can be dropped directly under `UNI2-IM/Palettes/<Character>/` and listed next to `.pal` files; it
keeps the full rebuilt `.cg` plus a human-reviewable manifest without duplicating sprite previews (hundreds of PNGs
per variation) inside `UNI2-IM/Palettes/`, where UNI2-IM does not need them. `tools/assemble_mod.py` compiles
format 1 or 2 input into format 2 so existing packages can be migrated.
**Consequence.** `.cg` is ~30–143 MB per package; that is the cost of a self-contained installable variant.
Format 2 packages remove the per-variation PNG payload (up to ~3.7 MB / 600–620 PNGs in the inspected legacy samples) and
keep validation strict: format 2 rejects `.png` files and unknown sprite fields, while legacy format 1 retains the
PNG hash/decode/pixel round-trip.

## TD-08: UNI2-IM integration via a hybrid add-on (API v7 + Lua UI)
**Decision.** Ship `addon.ini` + `menu.lua` + `Uni2ModSpritesAddon.dll` as a hybrid add-on under
`UNI2-IM/Addons/Uni2-ModSprites-Addon/`, targeting the public UNI2-IM add-on API v7 (`UNI2_AddonInit` /
`UNI2_AddonShutdown`) and Lua UI API. No UNI2-IM source tree, binary patch or hook is used.
**Why.** The requirement is a functional add-on with an in-game selector, not a modified UNI2-IM build or
hand-edited settings. The native API gives the host's `modRootDir`, logging, toasts, settings (`Addon.<Id>`) and
frame callback; the Lua API renders the **Sprite Variations** window in the `F1 -> Mod` launcher cards using
`catalog.json` and `state.json` written by the DLL. Keeping validation and `.cg` materialisation in native code
preserves the testable core and avoids exposing file writes to the script.
**Consequence.** At startup the native add-on scans `UNI2-IM/Palettes/<Character>/<Variation>/`, validates Type B
manifests and SHA-256 hashes, writes `catalog.json` (including invalid candidates and their problem), and copies
each selected `sprites/chrNNN.cg` to `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` where UNI2-IM's file watcher picks it up.
Selection uses settings `Enabled` and `Variation` (empty auto-applies when exactly one valid package exists for a
character; `none` applies nothing; otherwise comma/semicolon/pipe-separated selectors). The menu writes those
settings and `apply.request` / `rescan.request`; the native `OnFrame` callback polls them (~400 ms) so changes apply
live without restarting the game. It consumes `diagnostics.request` and dispatches the export to a low-priority
background worker thread, draining the completion back on the game thread for logging/toasts so image encoding
never blocks the frame loop. When a selected package declares
`palette.pal`, the add-on validates its declaration (path, size, SHA-256, parse) and synthesizes a 130-row
game-counted palette (133136 bytes) installed atomically together with the `.cg` as
`UNI2-IM/Mods/data/chrNNN/chrNNN.pal` (only the battle palette; `_csel` and `_coloredit` palettes are never
touched). Managed `.cg` and `.pal` targets are tracked in `state.json`; disabling/deselecting removes only
previously managed, unchanged overrides, and a pre-existing unmanaged `.cg` or `.pal` blocks the pair without
overwriting anything. The add-on does not add entries to UNI2-IM's in-game Palettes list. Because
`Entry = menu.lua` is loaded before the DLL, the Lua script is covered by a host-stub contract test, `luac -p` and
repository checks. Unit/smoke tests and static MinGW PE verification pass; loading inside the real host/game is
pending.

## TD-09: MCP implemented in C++ over stdio, no shell tool
**Decision.** MCP servers are C++ binaries using the same core and a JSON-RPC 2.0 stdio transport supporting both
newline-delimited JSON and `Content-Length` framing, with schema validation on input and output and an audit log.
**Why.** Keeps one implementation (no duplicated parsers), works headless on Linux and Windows, avoids arbitrary shell
access, and allows domain-specific binaries for least-privilege clients.
**Consequence.** 51 tools in 11 domains; schemas are dumped with `uni2-mcp --dump-schemas`; write tools validate
targets and require explicit confirmation flags for installs/overwrites.

## TD-10: Lua automation is optional and read-only
**Decision.** Embed Lua 5.4 with a sandbox exposing `log`, `fail`, `app.project`, `app.sprites`, `app.edited`,
`app.palette`, `app.sprite_stats`; remove `os`, `io`, `package`, `debug`, `require`, `load`, `dofile`, etc.; enforce
memory and instruction limits.
**Why.** Scripts are for inspection/reporting, not for writing game or project files. Core writes stay in typed C++
APIs with validation.

## TD-11: MCP audit log and state directory
**Decision.** State lives in `$UNI2_SPRITE_STATE_DIR`, else `~/.local/state/uni2-sprite-editor` (Linux) or
`%LOCALAPPDATA%/uni2-sprite-editor` (Windows). Audit log defaults to `$UNI2_MCP_AUDIT_LOG` or
`<stateDir>/mcp-audit.jsonl`; `--no-audit` / `--audit-log ""` disables it. `script_text` is redacted (length + SHA-256).
**Why.** Installed variants must be backed up outside the game tree; a predictable audit trail is useful for agent
safety. Redaction avoids copying script bodies into logs.

## TD-12: One core, headless JSON CLI and consistent exit codes
**Decision.** CLI commands support `--json` and return 0 on success, 1 on command/validation failure, 2 on usage error.
Audit runs per character into a disposable project and writes nothing to the source asset folder.
**Why.** AI agents and CI need deterministic, machine-readable results with the same semantics as MCP tools.

## TD-13: Synthetic fixtures in the repository
**Decision.** Unit/integration/MCP tests use generated synthetic `.cg/.pal/.pat/.ha6` fixtures under
`tests/fixtures/synthetic`; real character tests are run only against files outside the repository.
**Why.** No proprietary game data may be committed.

## TD-14: Windows cross-build with MinGW i686 (no Wine)
**Decision.** Provide `cmake/toolchain-mingw-i686.cmake` for cross-compiling Windows PE32 binaries, statically linking
`libgcc` and `libstdc++` (`-static-libgcc -static-libstdc++`), with GUI ON and tests OFF.
**Why.** No 32-bit MSVC toolchain or Wine was available; MinGW headers/libs were available and produced working PE32
executables. Runtime execution on Windows is still unverified.

## TD-15: Editable sprite bundles and direct game-folder import
**Decision.** Provide a portable bundle (`directory`, `.zip`, `.tar`, `.tar.gz`/`.tgz`) containing `manifest.json`,
8-bit indexed PNGs and an optional custom palette, plus read-only game-folder discovery/import into a new project.
**Why.** Users need to move editable sprites to another machine/editor and bring them back, or start from an
installed game without manually copying character files; a manifest with hashes and an in-memory validated bundle
keeps the same safety invariants as single-PNG import.
**Consequence.** Archive readers enforce bounded decompression, reject traversal/absolute paths, duplicates,
symlinks, encryption, unsupported compression, ZIP64 and malformed gzip; bundle import validates every entry and
probes each PNG through `CgFile::writeImage` before writing edits transactionally (rollback on failure) and
requires explicit overwrite/confirm flags for existing outputs or edits. A declared `palette/palette.pal` is
authoritative; otherwise consistent differences at used indices in indexed PNG PLTE tables are captured when the
project palette is stock. A declared or captured palette switches the project palette (`paletteApplied` /
`palette_applied`; normalized edited PNGs carry the target palette), while mismatches/inconsistencies are rejected
as `palette_mismatch` / `palette_inconsistent`. Bundles carry no `.cg`, `.ha6` or `.pat` payloads.

## TD-16: Read-only per-sprite bundle validation before import
**Decision.** `uni2-sprite bundle validate` / MCP `bundle_validate` validate a bundle against a project with the
same rules as import, without writing anything (`writesPerformed` / `writes_performed = false`), and report every
bundle, manifest, palette and per-sprite issue with measurements (dimensions, colour type/bit depth, RGBA
diagnostics, outside-span pixel count/coordinates, `changed_pixels` and the `.cg` write-probe result).
**Why.** Users and AI agents need an auditable checklist of the exact PNG/manifest/span rules and every issue in
one pass to fix bundles before import, instead of discovering one failure at a time or bypassing checks.
**Consequence.** Validation shares `validateBundle` and `CgFile::imageCoverage` with the import path; the same
palette pre-pass runs before RGBA mapping (declared palette authoritative, otherwise captured consistent indexed
PLTE differences, with `palette_mismatch` / `palette_inconsistent` issues on sprites). Manifest size/hash
mismatches are warnings only, while RGBA/span/probe errors stay blocking. Validation never modifies the project,
bundle or game files, and in-game rendering remains outside its scope.

## TD-17: Generic palette-index diagnostics export
**Decision.** Provide one data-driven diagnostics exporter (`src/diagnostics/`, CLI `uni2-sprite diagnostics
export`, MCP `diagnostics_export`, add-on **Diagnostics** button) that works for all 28 characters without
per-character tables.
**Why.** Users and AI agents need compact visual and machine-readable evidence of which palette indices each
sprite uses, and of the palette row behind them, to diagnose recolour and palette-override problems without
bespoke scripts.
**Consequence.** The exporter reads a project or validated package read-only, honours palette modes `original`,
`active`, `embedded` and `custom`, writes a counted diagnostic `.pal`, used-index chart, sprite overview,
per-index 1-bit masks, index-count CSV, `layout.json`, `manifest.json` and a localized README outside the source,
and enforces overwrite guards with optional zip output. The add-on consumes `diagnostics.request` and exports
folder-only under its `diagnostics/` directory using the original palette on a low-priority background worker
thread (one export at a time, worker joined at shutdown, completion logged/toasted from `OnFrame`), so pressing
**Diagnostics** does not stall the game frame loop; in-game menu clicking and responsiveness remain pending manual
verification.
