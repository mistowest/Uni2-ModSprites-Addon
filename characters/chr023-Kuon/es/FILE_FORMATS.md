# Kuon — formatos de archivo

| Formato | Archivo | Lectura | Escritura | Nota |
|---|---|---|---|---|
| `.cg` (BMP Cutter3) | `chr023.cg` | completa | solo bytes de píxeles de imágenes editadas | 8bpp, `typeId=0`, spans inline, `copyFlag=0`; 670 imágenes |
| `.pal` stock | `chr023.pal` | completa (filas de 1024 bytes) | nunca | 130 filas; la fila 0 es la paleta activa por defecto |
| `.pat` | `chr023.pat` | estructural/estadística | nunca | atlas true-colour DXT5; 2858 usos de capa |
| `.ha6` | `chr023.ha6` | secuencias, cuadros, duraciones, referencias | nunca | 1000 secuencias; nombres Shift-JIS no decodificados |

Formatos de salida: PNG indexado de 8 bits (sprites de trabajo) y paquete de variación Tipo B con manifiesto formato 2 (`manifest.json` + `sprites/chr023.cg` + `sprites/csel_chr023.cg`/`sprites/ava_chr023.cg` derivados opcionales + `palette.pal` opcional).
