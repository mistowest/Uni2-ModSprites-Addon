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

## TD-07: Variation package layout and separate generated palettes
**Decision.** Build packages as `<outputRoot>/<CharacterFolder>/<VariantName>/` containing `manifest.json`,
`sprites/chrNNN.cg` and optional `palette.pal` (manifest format 2, kind `uni2-sprite-variant`, SHA-256/size per
asset, edited sprites as metadata `{id, width, height}`, palette info and safety flags; legacy format 1 PNG
previews remain readable). Installed packages live under `UNI2-IM/Packs/ModSprites/<Character>/<Variation>/`, while
each valid variation gets a generated selectable palette at `UNI2-IM/Palettes/<Character>/<Variation>.pal`.
**Why.** Top-level `Packs/` folders are file-override packs indexed by UNI2-IM (`ModPacks::IndexPack` /
`FileIndex::Walk`) and never loaded as sprite data unless the add-on materialises the active `.cg` into `Mods/data`;
indexing is metadata-only. Keeping packages in `Packs/ModSprites` avoids mixing variation folders into the palette
list UNI2-IM reads from `Palettes/`, while a generated 1176-byte counted `.pal` (trailer name = variation folder,
colour row from package `palette.pal` or the `.cg` embedded palette with index 0 normalized) is directly selectable
in the normal in-game palette menu. The assembler never emits PNGs under either root and rejects duplicate
destinations case-insensitively.
**Consequence.** `.cg` is ~30–143 MB per package; that is the cost of a self-contained installable variation. Format
2 removes the per-variation PNG payload (up to ~3.7 MB / 600–620 PNGs in inspected legacy samples) and keeps
validation strict: format 2 rejects `.png` files and unknown sprite fields, while legacy format 1 retains the PNG
hash/decode/pixel round-trip. The add-on never overwrites unrelated `.pal` files: identical bytes are adopted,
previously managed palettes are refreshed only when their hash still matches `state.json`, and any other collision
blocks that package and preserves the file.

## TD-08: UNI2-IM integration via a hybrid add-on (API v7 + Lua UI) and local selection hooks
**Decision.** Ship `addon.ini` + `menu.lua` + `Uni2ModSpritesAddon.dll` as a hybrid add-on under
`UNI2-IM/Addons/Uni2-ModSprites-Addon/`, targeting the public UNI2-IM add-on API v7 (`UNI2_AddonInit` /
`UNI2_AddonShutdown`) and Lua UI API. The Lua window is a read-only status/diagnostics view, not a selector; sprite
activation is bridged from the local in-game palette selection through runtime inline hooks plus polling fallback.
**Why.** The requirement is a functional add-on with in-game palette selection across menus, character select, lobby
and matches, not a modified UNI2-IM build or hand-edited settings. The native API gives the host's `modRootDir`,
logging, toasts, settings (`Addon.<Id>`) and frame callback; the Lua API renders the **Sprite Variations — Status**
window in the `F1 -> Mod` launcher cards using `catalog.json` and `status.json`. Keeping validation, palette
generation and `.cg` materialisation in native code preserves the testable core and avoids exposing file writes to
the script.
**Consequence.** At startup/apply the native add-on scans `UNI2-IM/Packs/ModSprites/<Character>/<Variation>/`,
validates Type B manifests and SHA-256 hashes, writes `catalog.json` (format 2, including invalid candidates and
their problem) and generates/refreshes selectable palettes under `UNI2-IM/Palettes/<Character>/`. Runtime hooks on
`PaletteChoice::Apply`, `RememberFor` and `ForgetFor` (fastcall per-player `PendingApply{valid,chara,file}`; the
`PaletteWindow::Load` path calls `RememberFor`) plus an INI/worn polling fallback capture the local palette choice;
only when it matches a ready generated palette (by file/stem, variation folder/name/id or label) is the matching
`sprites/chrNNN.cg` materialised at `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` for UNI2-IM's override layer. Stock,
foreign, empty or cleared choices remove the managed `.cg`; installing a package alone never activates it, and the
legacy `Variation` setting is ignored (`variationSelector` remains for tooling/tests). Online safety: only the local
side (0/1) may activate a `.cg`; unknown/spectating side returns no selection and there is no INI fallback online;
`BuildLocal` and lobby `Publish` hooks suppress generated palettes from outgoing palette/lobby sharing. State format
2 tracks managed `.cg` files and generated palette records; format 1 state is migrated with hash-verified removal of
legacy managed `Mods` `.cg`/`.pal` overrides. Unmanaged `.cg` files or colliding palettes are never overwritten or
removed. The menu writes `Enabled`, `apply.request`, `rescan.request` and `diagnostics.request`; the native
`OnFrame` callback polls them (~400 ms) so changes apply live, and diagnostics exports run on a low-priority
background worker thread (one at a time, joined at shutdown, completion drained on the game thread). Because
`Entry = menu.lua` is loaded before the DLL, the script is covered by a host-stub contract test, `luac -p` and
repository checks. Unit/contract/smoke tests and static MinGW PE verification pass; hook behaviour, palette pickup,
online suppression and Diagnostics inside the real game remain pending manual verification.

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
