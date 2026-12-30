# Uzuki (chr020)

- Carpeta de assets: `data/chr020/` (las copias de auditoría viven fuera del repositorio).
- Nombre interno de la carpeta en el catálogo: `Uzuki`.
- Estado automatizado: **Soportado (automatizado)** — extracción, edición, importación, reconstrucción y paquete validados por prueba automatizada (`uni2-sprite-audit`).
- Estado dentro del juego: **En investigación** — no ejecutado dentro del juego en este entorno; vea `VALIDATION_REPORT.md`.

## Archivos originales

| Archivo | Tamaño (bytes) | SHA-256 |
|---|---:|---|
| `chr020.cg` | 65167968 | `a0491bf5de496bcab730f8205d5dd48b571298caaced3cd883bc11bdb22c23fc` |
| `chr020.pal` | 133136 | `7899158934110a8b062e23ce82e0a33127d602612d4a90fe0b6d3d900b25a658` |
| `chr020.pat` | 12728339 | `6f4fa2a1d99bf7b286293f40f1115165089738ff2438de1375e87d5553a9b9b5` |
| `chr020.ha6` | 540747 | `92ba65ebc331061fc223759221d6568c06566469bfc0848b18f62cf08e69d02f` |

## Resumen técnico

- Imágenes `.cg`: 807 (807 editables, 0 no soportadas, 0 sin usar).
- Secuencias `.ha6`: 1000; usos de capas `.pat`: 1320.
- Filas de `.pal` stock: 130.
- Bytes de píxeles: 64679936; tamaño del `.cg`: 65167968 bytes.
- `inPlaceSafe`: true (spans superpuestos: 0, fuera de límites: 0).

Fuentes: `knowledge/index.json` (hecho `character-chr020`), informe de auditoría generado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
