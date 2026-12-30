> Documento en español (es). La versión canónica en inglés está en [../SPRITE_EXTRACTION.md](../SPRITE_EXTRACTION.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Extracción de sprites

## Entradas

Archivos originales de personaje dentro de una carpeta de datos del juego, p. ej. `data/chr007/chr007.{cg,pal,pat,ha6}`. Este repositorio no distribuye ningún archivo del juego. Las carpetas de personajes se descubren con `character_discover` (carpetas llamadas `chrNNN` que contienen `chrNNN.cg`), o se suministran explícitamente a la CLI/editor.

## Pipeline

1. `project create` copia el `.cg` suministrado (obligatorio) y `.pal`, `.pat`, `.ha6` (opcionales) en `<project>/original/` y registra tamaños + SHA-256 en `project.json`. La extracción se ejecuta inmediatamente salvo `--no-extract`.
2. **CgFile::parse** valida toda la tabla antes que nada: cabecera, tabla de imágenes, registros de alineación, desplazamientos/longitudes de spans. Estadísticas: páginas, recuento de alineaciones, recuento de imágenes, imágenes sin usar/no soportadas, bytes de píxeles, spans superpuestos/fuera de límites, `inPlaceSafe`.
3. **PatFile::parse** (si existe) y **Ha6File::parse** (si existe) recopilan información de capas/secuencias/fotogramas.
4. **Catalog** enlaza sprites con secuencias de `.ha6` y capas de `.pat` y escribe `extracted/catalog.json`:
   - `character`, `source` (tamaños/hashes), estadísticas de `cg`/`pat`/`ha6`
   - `sprites`: id, name, file, dimensions, indicador editable, indicador unused, issue, recuento de referencias
   - `sequences`: id, name (vista previa ASCII), frameCount, totalDuration, cgLayerCount, patLayerCount, ids de sprites
5. Para cada imagen soportada:
   - `CgFile::readImage` produce el mapa de bits 8bpp del tamaño de los límites (índices de paleta, 0 = transparente). Los píxeles fuera de los spans dentro de los límites permanecen en 0.
   - El mapa de bits se codifica como PNG indexado de 8 bits (`extracted/sprites/NNNN.png`) con la paleta activa de vista previa, sin cuantización ni conversión RGBA. El índice 0 se marca como transparente.
   - `extracted/metadata/NNNN.json` almacena dimensiones, límites, tipo, bpp, uso (`animations`, `uses`).
6. Las imágenes no soportadas nunca se escriben como sprites; permanecen listadas en el catálogo con `editable: false` y una descripción de `issue`. Los personajes de stock no tienen ninguna.

## Paleta activa usada para las vistas previas

El renderizado de la vista previa resuelve la paleta activa en este orden:

1. Paleta personalizada asociada al proyecto (`palette/palette.pal`, 1024 bytes), si no
2. Fila 0 del `.pal` de stock copiado al proyecto, si no
3. La paleta incrustada en el `.cg` (alfa forzado a opaco).

El índice 0 es siempre transparente independientemente del alfa de la paleta.

## Determinismo e integridad

- La extracción es determinista para las mismas entradas.
- `extract --force` reextrae; sin `--force` los archivos existentes se conservan y se informan como `already_present`.
- La integridad del proyecto (`validate` / `project_integrity`) vuelve a calcular los hashes de `original/` contra `project.json` e informa archivos faltantes/modificados.

## Estadísticas de personajes grandes (auditoría, build instalada)

Cada personaje de stock tiene 1000 secuencias `.ha6` y 130 filas `.pal`; los recuentos de imágenes `.cg` van de 603 (Mika) a 1598 (Izumi), los tamaños de archivo de ~31.5 MB (Linne) a ~143.2 MB (Waldstein). Consulte [CHARACTER_COMPATIBILITY.md](CHARACTER_COMPATIBILITY.md).

## Herramientas

- CLI: `uni2-sprite extract --project DIR [--id N] [--force] [--json]`, `uni2-sprite inspect cg FILE [--json]`.
- MCP: `project_extract`, `format_inspect_cg`, `format_inspect_cg_image`, `format_inspect_palette`, `format_inspect_pat`, `format_inspect_ha6`, `animation_list`, `animation_info`, `animation_sprites`, `sprite_list`, `sprite_info`.
