# Enkidu — formatos de archivo

| Formato | Archivo | Lectura | Escritura | Nota |
|---|---|---|---|---|
| `.cg` (BMP Cutter3) | `chr017.cg` | completa | solo bytes de píxeles de imágenes editadas | 8bpp, `typeId=0`, spans inline, `copyFlag=0`; 723 imágenes |
| `.pal` stock | `chr017.pal` | completa (filas de 1024 bytes) | nunca | 130 filas; la fila 0 es la paleta activa por defecto |
| `.pat` | `chr017.pat` | estructural/estadística | nunca | atlas true-colour DXT5; 857 usos de capa |
| `.ha6` | `chr017.ha6` | secuencias, cuadros, duraciones, referencias | nunca | 1000 secuencias; nombres Shift-JIS no decodificados |

Formatos de salida: PNG indexado de 8 bits (sprites de trabajo) y paquete de variación Tipo B con manifiesto formato 2 (`manifest.json` + `sprites/chr017.cg` + `sprites/csel_chr017.cg`/`sprites/ava_chr017.cg` derivados opcionales + `palette.pal` opcional).
