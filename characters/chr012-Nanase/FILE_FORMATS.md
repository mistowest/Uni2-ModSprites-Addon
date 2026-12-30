# Nanase — file formats

| Format | File | Read | Write | Note |
|---|---|---|---|---|
| `.cg` (BMP Cutter3) | `chr012.cg` | full | pixel bytes of edited images only | 8bpp, `typeId=0`, inline spans, `copyFlag=0`; 636 images |
| `.pal` stock | `chr012.pal` | full (1024-byte rows) | never | 130 rows; row 0 is the default active palette |
| `.pat` | `chr012.pat` | structural/statistics | never | DXT5 true-colour atlas; 797 layer uses |
| `.ha6` | `chr012.ha6` | sequences, frames, durations, references | never | 1000 sequences; Shift-JIS names are not decoded |

Output formats: 8-bit indexed PNG (working sprites) and the Type B variation package (`manifest.json` + `sprites/chr012.cg` + PNGs + optional `palette.pal`).
