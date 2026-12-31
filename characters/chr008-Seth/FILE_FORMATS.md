# Seth — file formats

| Format | File | Read | Write | Note |
|---|---|---|---|---|
| `.cg` (BMP Cutter3) | `chr008.cg` | full | pixel bytes of edited images only | 8bpp, `typeId=0`, inline spans, `copyFlag=0`; 633 images |
| `.pal` stock | `chr008.pal` | full (1024-byte rows) | never | 130 rows; row 0 is the default active palette |
| `.pat` | `chr008.pat` | structural/statistics | never | DXT5 true-colour atlas; 645 layer uses |
| `.ha6` | `chr008.ha6` | sequences, frames, durations, references | never | 1000 sequences; Shift-JIS names are not decoded |

Output formats: 8-bit indexed PNG (working sprites) and the manifest format 2 Type B variation package (`manifest.json` + `sprites/chr008.cg` + optional derived `sprites/csel_chr008.cg`/`sprites/ava_chr008.cg` + optional `palette.pal`).
