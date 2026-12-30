# Waldstein — estructura de los sprites

- Catálogo: 644 imágenes; 644 editables; 0 no soportadas; 0 sin usar; 643 referenciadas; referencias `.cg` inválidas: 0.
- Bytes de píxeles: 142373888 dentro de un archivo de 143221416 bytes.
- Cada imagen tiene su propio canvas; solo los rectángulos de alineación (spans) almacenan píxeles. Fuera de ellos el píxel es implícitamente transparente (índice 0) y no se puede escribir.
- El índice 0 es transparencia; los demás índices seleccionan colores de la paleta (sin cuantización, sin conversión a RGB).

## Política de edición

- El PNG extraído es indexado de 8 bits con las mismas dimensiones de la imagen.
- Los cambios de dimensión se rechazan al importar.
- Los píxeles no cero fuera de los spans se rechazan antes de registrar nada en `edits/`.
- La reconstrucción reescribe solo los bytes de píxeles de las imágenes editadas dentro de `chr002.cg`.

Vea `FILE_FORMATS.md` y `knowledge/index.json` (`format-cg`, `limitation-sparse-spans`).
