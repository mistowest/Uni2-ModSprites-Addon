# Waldstein — paletas

- `.pal` stock: 133136 bytes, 130 filas de 256 colores RGBA (1024 bytes por fila) después de una cabecera de 16 bytes.
- Paleta activa por defecto del proyecto: fila 0 de la `.pal` stock (respaldo: paleta incrustada del `.cg` con alpha opaco).
- El `.cg` contiene ocho paletas incrustadas de 1024 bytes en `0x14`; la primera se lee como referencia.
- La transparencia es siempre el índice 0, nunca el byte alpha de la paleta.
- Paleta personalizada: `uni2-sprite palette set --project DIR --pal FILE.pal` (`.pal` personalizada de UNI2-IM) o MCP `palette_write_custom` + `palette_set_project`.
- Un paquete de variación puede incluir `palette.pal` (opcional). Para cada paquete válido en `Packs/ModSprites/<Character>/<Variation>/`, el add-on nativo genera una paleta seleccionable de una sola fila de 1176 bytes en `Palettes/<Character>/<Variation>.pal` a partir de `palette.pal` (preferida) o de la paleta incrustada del `.cg` (índice 0 normalizado al stock, alpha opaco); los archivos `.pal` existentes no relacionados nunca se sobrescriben. Seleccionar esa paleta en el juego activa la variación correspondiente para ese lado; en batalla el add-on intercambia el `.cg` del paquete en memoria mediante un shadow palette owner (no se escribe ningún `.cg` en `Mods/`), mientras que las selecciones stock/ajenas y las pantallas fuera de batalla mantienen los sprites originales. La captura de la `.pal` y el renderizado del shadow owner aún no se han verificado aquí.

La autoría detallada de paletas pertenece a PAL Color Studio; vea `docs/PALETTE_STUDIO.md`.
