# Merkava — file formats

| Format | File | Read | Write | Note |
|---|---|---|---|---|
| `.cg` (BMP Cutter3) | `chr006.cg` | full | pixel bytes of edited images only | 8bpp, `typeId=0`, inline spans, `copyFlag=0`; 807 images |
| `.pal` stock | `chr006.pal` | full (1024-byte rows) | never | 130 rows; row 0 is the default active palette |
| `.pat` | `chr006.pat` | structural/statistics | never | DXT5 true-colour atlas; 660 layer uses |
| `.ha6` | `chr006.ha6` | sequences, frames, durations, references | never | 1000 sequences; Shift-JIS names are not decoded |

Output formats: 8-bit indexed PNG (working sprites) and the manifest format 2 Type B variation package (`manifest.json` + `sprites/chr006.cg` + optional derived `sprites/csel_chr006.cg`/`sprites/ava_chr006.cg` + optional `palette.pal`).
