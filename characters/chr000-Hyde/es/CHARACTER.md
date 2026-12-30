# Hyde (chr000)

- Carpeta de assets: `data/chr000/` (las copias de auditoría viven fuera del repositorio).
- Nombre interno de la carpeta en el catálogo: `Hyde`.
- Estado automatizado: **Soportado (automatizado)** — extracción, edición, importación, reconstrucción y paquete validados por prueba automatizada (`uni2-sprite-audit`).
- Estado dentro del juego: **En investigación** — no ejecutado dentro del juego en este entorno; vea `VALIDATION_REPORT.md`.

## Archivos originales

| Archivo | Tamaño (bytes) | SHA-256 |
|---|---:|---|
| `chr000.cg` | 44380088 | `ad5e18c6c63c92c2ebe41dd3f47ba60e6e23ea7067207fe9fcbe4629fb821ffc` |
| `chr000.pal` | 133136 | `54ff3bba34334bed173e7227751eae0a1e4e48b990ca3b73c8162ded6c4a1541` |
| `chr000.pat` | 2592641 | `0185486654d147001a8171521ec5fdf1acad9f53147288f5872ecbe448928528` |
| `chr000.ha6` | 467452 | `d6e0633b0a50f9520b70352f57febfd41433b879de202173f5761595d15786a8` |

## Resumen técnico

- Imágenes `.cg`: 679 (679 editables, 0 no soportadas, 0 sin usar).
- Secuencias `.ha6`: 1000; usos de capas `.pat`: 714.
- Filas de `.pal` stock: 130.
- Bytes de píxeles: 43988992; tamaño del `.cg`: 44380088 bytes.
- `inPlaceSafe`: true (spans superpuestos: 0, fuera de límites: 0).

Fuentes: `knowledge/index.json` (hecho `character-chr000`), informe de auditoría generado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
