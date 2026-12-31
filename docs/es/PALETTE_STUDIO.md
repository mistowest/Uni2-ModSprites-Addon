> Documento en español (es). La versión canónica en inglés está en [../PALETTE_STUDIO.md](../PALETTE_STUDIO.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# PAL Color Studio

> **Estado: planificado (no implementado) más allá de las primitivas actuales de paleta de proyecto.** Este
> documento especifica el módulo previsto y registra exactamente lo que existe hoy para que el estado siga siendo
> honesto.

## Lo que existe hoy (primitivas validadas)

- Analizador/escritor `PalFile` (`src/formats/src/PalFile.cpp`): `.pal` stock (cabecera de 16 bytes + 130 filas × 1024 bytes,
  orden BGRA) y contenedores de paleta personalizada de UNI2-IM (1024 bytes sin procesar, `UIPL`
  heredado, contenedor con conteo y bloque/tráiler de efectos `UI2E` opcional), además de la serialización de un
  contenedor de paleta única personalizada (cabecera con conteo de 16 bytes + fila RGBA de 1024 bytes + tráiler
  `UNI2IMPL` de 136 bytes con nombre/creador/descripción).
- Flujo de paleta de proyecto: `uni2-sprite palette set|reset|info`; MCP `palette_project_info`,
  `palette_set_project`, `palette_clear_project`, `palette_write_custom`; menú del editor **Choose .pal** /
  **Reset**.
- Orden de resolución de paleta: `palette/palette.pal` personalizada del proyecto → fila 0 del `.pal` stock →
  paleta incrustada en `.cg` (alfa forzado opaco). El índice 0 siempre es transparente (el alfa de la paleta nunca
  es la transparencia del sprite).
- `palette.pal` opcional dentro de paquetes de variación Tipo B para flujos de proyecto/paleta y para el add-on de
  UNI2-IM (DLL nativa + ventana de estado/diagnósticos `menu.lua`). Para cada paquete válido en
  `Packs/ModSprites/<Character>/<Variation>/`, el add-on genera una paleta contada seleccionable de UNI2-IM de 1176
  bytes en `Palettes/<Character>/<Variation>.pal` a partir de la `palette.pal` (preferida) o de la paleta incrustada
  del `.cg` (índice 0 normalizado a stock, alfa forzado opaco); las colisiones con `.pal` no relacionadas o
  modificadas bloquean ese paquete y se preservan. Seleccionar la paleta generada en el menú normal de paletas del
  juego activa la variación coincidente para ese lado; en batalla el add-on intercambia el `chrNNN.cg` del paquete
  en memoria mediante un propietario de paleta en la sombra (no se escribe ningún `.cg` en `Mods/`), mientras que las
  selecciones stock/ajenas/vacías conservan el archivo original y las vistas previas de selección/lobby permanecen
  originales. Las paletas generadas se suprimen del intercambio online de paleta/lobby. La ventana de estado también
  ofrece una exportación **Diagnostics** por variación válida (consulte [DIAGNOSTICS_EXPORT.md](DIAGNOSTICS_EXPORT.md)).

## Brechas conocidas (aún no implementadas)

1. **Ida y vuelta exacta de bytes de datos desconocidos**: reescribir contenedores `.pal` personalizados actualmente regenera el contenedor a partir de campos analizados; las secciones desconocidas/datos finales dentro de archivos personalizados existentes no se conservan byte a byte. El plan es retener fragmentos sin procesar y reescribir solo la fila de paleta de 1024 bytes.
2. **Sin biblioteca de paletas, editor de color, vista previa en vivo, muestras agrupadas, variaciones ni historial de deshacer/rehacer** en la interfaz de escritorio. El editor solo tiene el panel de paleta de proyecto y el selector/reset de `.pal`.
3. **Sin CLI completa de paletas**: solo existen `palette set|reset|info` (no `list|inspect|create|import|export|compare|validate|preview|build`).
4. **Sin dominio MCP ampliado de paletas**: solo existen las 4 herramientas de paleta de proyecto (el conjunto planificado es de ~15 herramientas).
5. **Skills de paletas** existen como 8 Skills semilla en `skills/palettes/`; describen explícitamente las primitivas actuales y las API planificadas del estudio.
6. **Sin análisis de mapeo paleta ↔ personaje** (requiere investigación del corpus real de `.pal`; los resultados deben marcarse como indeterminados cuando no se demuestren).

## Arquitectura planificada

### Área de UI

Secciones de nivel superior del editor: **Sprinter Editor** (espacio de trabajo actual de sprites), **PAL Color Studio**, **Character Browser**, **Projects**, **Tools**. Está previsto que PAL Color Studio contenga:

- Biblioteca de paletas (`.pal` stock, `.pal` personalizadas, paletas de proyecto, paletas incrustadas en `.cg`) con metadatos.
- Editor de tabla de colores indexada de 256 ranuras con campos hex/RGB(A), navegación por teclado, grupos de selección múltiple.
- Vistas previas de exportación/importación PNG (tiras de paleta), búsqueda de colores y detección de duplicados.
- Vista previa en vivo sobre el sprite actual con alternancia de paleta original y transparencia de tablero.
- Variaciones (guardar como nuevo `.pal`, comparar, renombrar metadatos), historial/deshacer-rehacer y validación explícita.
- Modo de preservación en ida y vuelta para datos desconocidos de `.pal`.

### Núcleo

- `PaletteDocument` que conserva los bytes originales del archivo más la estructura analizada; `write()` parchea solo la carga útil conocida de la paleta y preserva fragmentos/tráilers desconocidos byte a byte.
- Validadores para filas stock, contenedores de paleta personalizada, referencias de bloques de efectos y tamaños declarados.
- Ayudantes de análisis de paletas con resultados explícitos `indeterminate` cuando no se puede probar el mapeo.

### CLI (planificada)

`uni2-sprite palette list|inspect|create|import|export|compare|validate|preview|build` más comandos de proyecto, todos con `--json` y reglas de salida seguras.

### MCP (planificado)

Dominio `palettes` ampliado (~15 herramientas): inspeccionar/listar/crear/definir/renombrar ranuras de color, importar/exportar, comparar, validar, renderizar vista previa, construir paquete de variación solo de paleta (`palette.pal` sin `.cg`), instalar/resetear, copia de seguridad/restaurar, todo con esquemas de entrada/salida y registro de auditoría.

### Seguridad

- Nunca modificar archivos `.pal` stock en la carpeta del juego.
- Preservar datos desconocidos al editar contenedores `.pal` personalizados existentes (una vez que llegue la preservación en ida y vuelta).
- El alfa de la paleta es metadato; la transparencia sigue siendo el índice 0.
- Las variaciones solo de paleta nunca deben alterar `.cg`, `.ha6`, `.pat` ni archivos de gameplay.

## Referencias

- [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md) — formatos e integración con Palettes de UNI2-IM
- [FORMAT_SUPPORT.md](FORMAT_SUPPORT.md) — soporte actual de lectura/escritura de `.pal`
- [ROADMAP.md](ROADMAP.md) — tabla de estado
- `src/formats/include/sprite/PalFile.h`, `src/formats/src/PalFile.cpp`
- `skills/palettes/`
