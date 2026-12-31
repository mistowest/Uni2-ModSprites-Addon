# Waldstein — limitations

1. **In-game validation pending**: the pipeline is validated by automated tests, not inside the running game. The matrix column "Validated inside the game" remains "Under investigation".
2. **Fixed dimensions**: width/height cannot change and new spans cannot be created; new art must fit the existing spans (see `limitation-sparse-spans`).
3. **8bpp typeId 0 only**: images with another `typeId`, `bpp`, `copyFlag` or overlapping/out-of-bounds spans would be blocked (this character: 0 unsupported, 0 overlapping, 0 out of bounds).
4. **`.ha6`/`.pat` read-only**: never written; Shift-JIS names are not decoded; `PPTP` semantics unknown.
5. **Battle-only swap**: the modified sprites are shown only in battle through an in-memory shadow palette owner, only for each side whose generated palette is active (P1 and P2 can wear different variations of Waldstein; selection, character select, lobby and picker previews stay original, and no `.cg` is written to `Mods/`).
6. **Match reload**: switching a variation takes effect when the battle palette owner is rebuilt; leave and re-enter the match after changing the selection if it was already loaded.
