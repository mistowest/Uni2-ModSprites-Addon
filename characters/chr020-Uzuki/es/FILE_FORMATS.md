# Uzuki — formatos de archivo

| Formato | Archivo | Lectura | Escritura | Nota |
|---|---|---|---|---|
| `.cg` (BMP Cutter3) | `chr020.cg` | completa | solo bytes de píxeles de imágenes editadas | 8bpp, `typeId=0`, spans inline, `copyFlag=0`; 807 imágenes |
| `.pal` stock | `chr020.pal` | completa (filas de 1024 bytes) | nunca | 130 filas; la fila 0 es la paleta activa por defecto |
| `.pat` | `chr020.pat` | estructural/estadística | nunca | atlas true-colour DXT5; 1320 usos de capa |
| `.ha6` | `chr020.ha6` | secuencias, cuadros, duraciones, referencias | nunca | 1000 secuencias; nombres Shift-JIS no decodificados |

Formatos de salida: PNG indexado de 8 bits (sprites de trabajo) y paquete de variación Tipo B (`manifest.json` + `sprites/chr020.cg` + PNG + `palette.pal` opcional).
