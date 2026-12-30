# Hilda — file formats

| Format | File | Read | Write | Note |
|---|---|---|---|---|
| `.cg` (BMP Cutter3) | `chr010.cg` | full | pixel bytes of edited images only | 8bpp, `typeId=0`, inline spans, `copyFlag=0`; 772 images |
| `.pal` stock | `chr010.pal` | full (1024-byte rows) | never | 130 rows; row 0 is the default active palette |
| `.pat` | `chr010.pat` | structural/statistics | never | DXT5 true-colour atlas; 2747 layer uses |
| `.ha6` | `chr010.ha6` | sequences, frames, durations, references | never | 1000 sequences; Shift-JIS names are not decoded |

Output formats: 8-bit indexed PNG (working sprites) and the Type B variation package (`manifest.json` + `sprites/chr010.cg` + PNGs + optional `palette.pal`).
