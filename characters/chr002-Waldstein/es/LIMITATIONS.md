# Waldstein — limitaciones

1. **Validación dentro del juego pendiente**: el pipeline se valida con pruebas automatizadas, no dentro del juego en ejecución. La columna "Validado dentro del juego" de la matriz sigue en "En investigación".
2. **Dimensiones fijas**: ancho/alto no pueden cambiar y no se pueden crear nuevos spans; el arte nuevo debe caber en los spans existentes (vea `limitation-sparse-spans`).
3. **Solo 8bpp typeId 0**: las imágenes con otro `typeId`, `bpp`, `copyFlag` o spans superpuestos/fuera de límites se bloquearían (en este personaje: 0 no soportadas, 0 superpuestos, 0 fuera de límites).
4. **`.ha6`/`.pat` solo lectura**: nunca se escriben; nombres Shift-JIS no decodificados; semántica de `PPTP` desconocida.
5. **Intercambio solo en batalla**: los sprites modificados se muestran solo en batalla mediante un shadow palette owner en memoria, solo para cada lado cuya paleta generada está activa (P1 y P2 pueden usar variaciones distintas de Waldstein; selección, selección de personaje, lobby y vista previa del picker siguen originales, y no se escribe ningún `.cg` en `Mods/`).
6. **Recarga de partida**: cambiar de variación surte efecto cuando se reconstruye el palette owner de la batalla; salga y vuelva a entrar en la partida tras cambiar la selección si ya estaba cargada.
