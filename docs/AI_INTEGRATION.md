# AI Integration

Uni2-ModSprites-Addon exposes the same C++ core used by the desktop editor and CLI to AI agents through
headless **MCP (Model Context Protocol)** servers, a shared knowledge base, documented Skills and end-to-end
workflows. Nothing in the AI layer bypasses the safety rules of the core: every tool validates its arguments
and results against JSON schemas, writes only to explicit targets and records an audit log entry.

## Building blocks

| Layer | Location | Purpose |
|---|---|---|
| Core libraries | `src/{core,formats,image,extraction,reconstruction,project,integration,bundles,diagnostics}` | Parse/edit/rebuild sprites, packages, game-import, bundle and diagnostics helpers |
| MCP server | `src/mcp/` → `uni2-mcp` + 11 domain binaries | 51 schema-validated tools over JSON-RPC 2.0 stdio |
| Schemas | `mcp/schemas/` | Generated input/output JSON schemas for every tool |
| Server notes | `mcp/servers/` | One note per server binary and its domain |
| Tool notes | `mcp/tools/` | One note per tool with safety annotations |
| Knowledge base | `knowledge/index.json` | 80 facts with classification and source |
| Character docs | `characters/chrNNN-Name/` | 7 documents per character (en, pt-BR, es) |
| Skills | `skills/` | General, workflow, character and palette Skills |
| Client configs | `docs/mcp/` | Ready-to-edit MCP client configuration examples |
| Audit log | `$UNI2_SPRITE_STATE_DIR/mcp-audit.jsonl` | Redacted tool call history |

## Trust and honesty model

Every knowledge fact carries a classification from the shared vocabulary:

- `Confirmed by code`
- `Confirmed by automated test`
- `Confirmed inside the game`
- `Partially investigated`
- `Hypothesis`
- `Unknown`

No fact is classified `Confirmed inside the game` in the current repository state: the game was not run in the
development environment. The hybrid UNI2-IM add-on integration code paths are `Confirmed by automated test`
(unit/smoke tests including the Lua menu contract and static MinGW PE verification; the Windows CI build workflow
is prepared), while loading the add-on inside the real host/game has not been verified here and the
`limitation-ingame-validation` fact remains `Partially investigated`. The 28 stock characters are
`Confirmed by automated test` for extraction, editing, import, reconstruction, packaging, bundle palette
capture/validation, diagnostics export and Type B package validation.

## What agents can do

- Create and inspect projects, extract sprites, read metadata, animation references and formats; discover
  character folders in a local game installation (`game_list_characters`) and import them into a new project
  (`game_import_character`) without modifying game files.
- Render previews, compare original vs edited, export working PNGs and import indexed PNGs safely.
- Export editable PNG bundles (`directory`, `.zip`, `.tar`, `.tar.gz`/`.tgz`), validate every bundle, manifest,
  palette and sprite rule read-only (`bundle_validate`, reporting all issues, RGBA diagnostics, outside-span
  coordinates and the `.cg` write probe), inspect them and re-import edited PNGs transactionally with manifest
  hash warnings, dry-run preview and overwrite guards. Import captures a declared `palette/palette.pal` or a
  consistent indexed-PNG palette (`palette_applied`) and rejects mismatches (`palette_mismatch` /
  `palette_inconsistent`).
- Export generic palette-index diagnostics for any character from a project or validated package
  (`diagnostics_export`; CLI `uni2-sprite diagnostics export`; add-on **Diagnostics** button): counted diagnostic
  `.pal`, used-index chart, sprite overview, per-index 1-bit masks, CSV, `layout.json`, `manifest.json` and a
  localized README, written outside the source and game data paths.
- Reconstruct `.cg` files in memory, validate integrity and round-trip.
- Build, validate and (with explicit confirmation) install Type B variation packages.
- Run sandboxed read-only Lua automation scripts over project data.
- Query the knowledge base and read character documentation.

## What agents cannot do

- Modify gameplay data, `.ha6`, `.pat`, scripts or stock `.pal` files (read-only formats; package targets are
  allow-listed).
- Run shell commands, network requests or arbitrary code through MCP or the Lua sandbox.
- Overwrite files in the game's `data/` folder or in `original/`; create game-import projects inside the game
  root, `data/chrNNN` or `UNI2-IM`.
- Replace existing bundle outputs or saved project edits without explicit overwrite plus confirmation flags.
- Install packages without `confirm=true`.
- Claim in-game verification that has not been performed.

## Related documentation

- [MCP_ARCHITECTURE.md](MCP_ARCHITECTURE.md) — server, transport, validation, write guards
- [MCP_INSTALLATION.md](MCP_INSTALLATION.md) — client configuration
- [MCP_TOOLS_REFERENCE.md](MCP_TOOLS_REFERENCE.md) — all 51 tools
- [BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md) — game-folder discovery, import, editable sprite bundles, palette capture and read-only validation
- [DIAGNOSTICS_EXPORT.md](DIAGNOSTICS_EXPORT.md) — generic palette-index diagnostics export (CLI, MCP, add-on menu)
- [SKILLS_GUIDE.md](SKILLS_GUIDE.md) — using and authoring Skills
- [AI_WORKFLOWS.md](AI_WORKFLOWS.md) — end-to-end procedures
- [AI_SECURITY.md](AI_SECURITY.md) — threat model and guardrails
- [SECURITY.md](SECURITY.md) — core safety invariants
