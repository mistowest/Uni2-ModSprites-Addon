# Londrekia — mapeo sprite ↔ animación

- Origen: `chr018.ha6`, leído en modo solo lectura por el núcleo compartido (`src/formats/src/Ha6File.cpp`, `src/extraction/src/Catalog.cpp`).
- Secuencias: 1000; cada secuencia tiene `id`, `name`, `frameCount`, `totalDuration`, `cgLayerCount`, `patLayerCount` y una lista de ids de sprites en `extracted/catalog.json` (sección `sequences`).
- Cada `extracted/metadata/NNNN.json` lista las secuencias que usan el sprite (`animations`) y usos detallados (`uses`).
- Referencias de capa `.pat`: 2909 (no editables).
- Nombres de secuencia: los bytes Shift-JIS se muestran solo como vista previa ASCII (`?` para no ASCII); el significado de `PPTP` (partes 992+) no está determinado.
- `.ha6` nunca se modifica; las variaciones de sprite no cambian el mapeo de animaciones.

Consulta: MCP `animation_list`, `animation_info`, `animation_sprites`, `animation_check`; CLI `uni2-sprite list/inspect`.
