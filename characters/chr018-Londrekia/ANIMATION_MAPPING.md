# Londrekia — sprite ↔ animation mapping

- Source: `chr018.ha6`, parsed read-only by the shared core (`src/formats/src/Ha6File.cpp`, `src/extraction/src/Catalog.cpp`).
- Sequences: 1000; each sequence has `id`, `name`, `frameCount`, `totalDuration`, `cgLayerCount`, `patLayerCount` and a list of sprite ids in `extracted/catalog.json` (section `sequences`).
- Each `extracted/metadata/NNNN.json` lists the sequences using the sprite (`animations`) and detailed uses (`uses`).
- `.pat` layer references: 2909 (not editable).
- Sequence names: Shift-JIS bytes are exposed only as an ASCII preview (`?` for non-ASCII); the meaning of `PPTP` (parts 992+) is undetermined.
- `.ha6` is never modified; sprite variations do not change the animation mapping.

Query: MCP `animation_list`, `animation_info`, `animation_sprites`, `animation_check`; CLI `uni2-sprite list/inspect`.
