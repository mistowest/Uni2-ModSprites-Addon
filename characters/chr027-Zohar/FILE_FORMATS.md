# Zohar — file formats

| Format | File | Read | Write | Note |
|---|---|---|---|---|
| `.cg` (BMP Cutter3) | `chr027.cg` | full | pixel bytes of edited images only | 8bpp, `typeId=0`, inline spans, `copyFlag=0`; 899 images |
| `.pal` stock | `chr027.pal` | full (1024-byte rows) | never | 130 rows; row 0 is the default active palette |
| `.pat` | `chr027.pat` | structural/statistics | never | DXT5 true-colour atlas; 726 layer uses |
| `.ha6` | `chr027.ha6` | sequences, frames, durations, references | never | 1000 sequences; Shift-JIS names are not decoded |

Output formats: 8-bit indexed PNG (working sprites) and the manifest format 2 Type B variation package (`manifest.json` + `sprites/chr027.cg` + optional derived `sprites/csel_chr027.cg`/`sprites/ava_chr027.cg` + optional `palette.pal`).
