# Byakuya (chr013)

- Carpeta de assets: `data/chr013/` (las copias de auditoría viven fuera del repositorio).
- Nombre interno de la carpeta en el catálogo: `Byakuya`.
- Estado automatizado: **Soportado (automatizado)** — extracción, edición, importación, reconstrucción y paquete validados por prueba automatizada (`uni2-sprite-audit`).
- Estado dentro del juego: **En investigación** — no ejecutado dentro del juego en este entorno; vea `VALIDATION_REPORT.md`.

## Archivos originales

| Archivo | Tamaño (bytes) | SHA-256 |
|---|---:|---|
| `chr013.cg` | 32503840 | `fbbb5f7f15abbfb2f7812d7517fcb8f7d9f25fbb39cf2049e2e8114ab3f7bf79` |
| `chr013.pal` | 133136 | `ec2e8682a3684fddb3f9f50ff22b326799648b0539de08f7cedba5b8efe43c08` |
| `chr013.pat` | 4867785 | `9cbfeba79ef1b1cd8344b23484c20cd5b1e8f1bb58fc1a4c3758375352af1afc` |
| `chr013.ha6` | 486295 | `4a83b6d9655cfc77b9f907422c1c912c2de994c90fd546d9611681982801bf49` |

## Resumen técnico

- Imágenes `.cg`: 650 (650 editables, 0 no soportadas, 0 sin usar).
- Secuencias `.ha6`: 1000; usos de capas `.pat`: 3009.
- Filas de `.pal` stock: 130.
- Bytes de píxeles: 32222208; tamaño del `.cg`: 32503840 bytes.
- `inPlaceSafe`: true (spans superpuestos: 0, fuera de límites: 0).

Fuentes: `knowledge/index.json` (hecho `character-chr013`), informe de auditoría generado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
