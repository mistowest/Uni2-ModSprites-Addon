# Ogre (chr025)

- Carpeta de assets: `data/chr025/` (las copias de auditoría viven fuera del repositorio).
- Nombre interno de la carpeta en el catálogo: `Ogre`.
- Estado automatizado: **Soportado (automatizado)** — extracción, edición, importación, reconstrucción y paquete validados por prueba automatizada (`uni2-sprite-audit`).
- Estado dentro del juego: **En investigación** — no ejecutado dentro del juego en este entorno; vea `VALIDATION_REPORT.md`.

## Archivos originales

| Archivo | Tamaño (bytes) | SHA-256 |
|---|---:|---|
| `chr025.cg` | 66358928 | `727833bc82cba774d4d472e4b0e46e14229bfbd9c18cbd996c98949c4ade58be` |
| `chr025.pal` | 133136 | `58feb2888c826ae2e82f6def71c20b68fdfadf5ae42b006ff55ca9e7565e1c97` |
| `chr025.pat` | 3605528 | `0aa48155688c3c3ba75aa0a72911527b5ee02fc4834bccfad8f548fcc3399967` |
| `chr025.ha6` | 505215 | `5b899c59576f9f3d65805fea0b574a1943a80f5b275bdc189f1a069e5c7a2801` |

## Resumen técnico

- Imágenes `.cg`: 755 (755 editables, 0 no soportadas, 0 sin usar).
- Secuencias `.ha6`: 1000; usos de capas `.pat`: 925.
- Filas de `.pal` stock: 130.
- Bytes de píxeles: 65873920; tamaño del `.cg`: 66358928 bytes.
- `inPlaceSafe`: true (spans superpuestos: 0, fuera de límites: 0).

Fuentes: `knowledge/index.json` (hecho `character-chr025`), informe de auditoría generado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
