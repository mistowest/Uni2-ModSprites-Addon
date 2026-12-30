# Londrekia — paletas

- `.pal` stock: 133136 bytes, 130 filas de 256 colores RGBA (1024 bytes por fila) después de una cabecera de 16 bytes.
- Paleta activa por defecto del proyecto: fila 0 de la `.pal` stock (respaldo: paleta incrustada del `.cg` con alpha opaco).
- El `.cg` contiene ocho paletas incrustadas de 1024 bytes en `0x14`; la primera se lee como referencia.
- La transparencia es siempre el índice 0, nunca el byte alpha de la paleta.
- Paleta personalizada: `uni2-sprite palette set --project DIR --pal FILE.pal` (`.pal` personalizada de UNI2-IM) o MCP `palette_write_custom` + `palette_set_project`.
- Un paquete de variación puede incluir `palette.pal` (opcional). El add-on nativo lo valida, sintetiza la `.pal` de juego de 130 filas y la instala de forma atómica con el `.cg` en `Mods/data/chrNNN/chrNNN.pal`; archivos `.cg`/`.pal` no gestionados bloquean el par. La captura de la `.pal` dentro del juego aún no se ha verificado aquí.

La autoría detallada de paletas pertenece a PAL Color Studio; vea `docs/PALETTE_STUDIO.md`.
