# Waldstein — limitaciones

1. **Validación dentro del juego pendiente**: el pipeline se valida con pruebas automatizadas, no dentro del juego en ejecución. La columna "Validado dentro del juego" de la matriz sigue en "En investigación".
2. **Dimensiones fijas**: ancho/alto no pueden cambiar y no se pueden crear nuevos spans; el arte nuevo debe caber en los spans existentes (vea `limitation-sparse-spans`).
3. **Solo 8bpp typeId 0**: las imágenes con otro `typeId`, `bpp`, `copyFlag` o spans superpuestos/fuera de límites se bloquearían (en este personaje: 0 no soportadas, 0 superpuestos, 0 fuera de límites).
4. **`.ha6`/`.pat` solo lectura**: nunca se escriben; nombres Shift-JIS no decodificados; semántica de `PPTP` desconocida.
5. **Conflicto P1/P2**: una variación de sprite instala un `chr002.cg` en `Mods/data/chr002/`; si ambos jugadores eligen Waldstein con variaciones de sprite distintas, gana la última selección.
6. **Recarga**: el `.cg` se carga en la selección de personaje; aplicar/quitar una variación surte efecto en la próxima carga del personaje.
