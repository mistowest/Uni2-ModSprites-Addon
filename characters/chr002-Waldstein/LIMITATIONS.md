# Waldstein — limitations

1. **In-game validation pending**: the pipeline is validated by automated tests, not inside the running game. The matrix column "Validated inside the game" remains "Under investigation".
2. **Fixed dimensions**: width/height cannot change and new spans cannot be created; new art must fit the existing spans (see `limitation-sparse-spans`).
3. **8bpp typeId 0 only**: images with another `typeId`, `bpp`, `copyFlag` or overlapping/out-of-bounds spans would be blocked (this character: 0 unsupported, 0 overlapping, 0 out of bounds).
4. **`.ha6`/`.pat` read-only**: never written; Shift-JIS names are not decoded; `PPTP` semantics unknown.
5. **P1/P2 conflict**: a sprite variation installs one `chr002.cg` in `Mods/data/chr002/`; if both players pick Waldstein with different sprite variants, the last selection wins.
6. **Reload**: the `.cg` is loaded at character selection; applying/removing a variation takes effect on the next character load.
