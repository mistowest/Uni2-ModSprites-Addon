# Kaguya — file formats

| Format | File | Read | Write | Note |
|---|---|---|---|---|
| `.cg` (BMP Cutter3) | `chr022.cg` | full | pixel bytes of edited images only | 8bpp, `typeId=0`, inline spans, `copyFlag=0`; 775 images |
| `.pal` stock | `chr022.pal` | full (1024-byte rows) | never | 130 rows; row 0 is the default active palette |
| `.pat` | `chr022.pat` | structural/statistics | never | DXT5 true-colour atlas; 471 layer uses |
| `.ha6` | `chr022.ha6` | sequences, frames, durations, references | never | 1000 sequences; Shift-JIS names are not decoded |

Output formats: 8-bit indexed PNG (working sprites) and the manifest format 2 Type B variation package (`manifest.json` + `sprites/chr022.cg` + optional derived `sprites/csel_chr022.cg`/`sprites/ava_chr022.cg` + optional `palette.pal`).
