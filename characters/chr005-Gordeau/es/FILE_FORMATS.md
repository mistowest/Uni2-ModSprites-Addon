# Gordeau — formatos de archivo

| Formato | Archivo | Lectura | Escritura | Nota |
|---|---|---|---|---|
| `.cg` (BMP Cutter3) | `chr005.cg` | completa | solo bytes de píxeles de imágenes editadas | 8bpp, `typeId=0`, spans inline, `copyFlag=0`; 807 imágenes |
| `.pal` stock | `chr005.pal` | completa (filas de 1024 bytes) | nunca | 130 filas; la fila 0 es la paleta activa por defecto |
| `.pat` | `chr005.pat` | estructural/estadística | nunca | atlas true-colour DXT5; 556 usos de capa |
| `.ha6` | `chr005.ha6` | secuencias, cuadros, duraciones, referencias | nunca | 1000 secuencias; nombres Shift-JIS no decodificados |

Formatos de salida: PNG indexado de 8 bits (sprites de trabajo) y paquete de variación Tipo B con manifiesto formato 2 (`manifest.json` + `sprites/chr005.cg` + `sprites/csel_chr005.cg`/`sprites/ava_chr005.cg` derivados opcionales + `palette.pal` opcional).
