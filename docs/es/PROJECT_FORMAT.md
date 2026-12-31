> Documento en español (es). La versión canónica en inglés está en [../PROJECT_FORMAT.md](../PROJECT_FORMAT.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Formato de Proyecto

Un proyecto de Uni2-ModSprites-Addon es un directorio autocontenido que contiene archivos originales, salida de extracción, ediciones y una paleta personalizada opcional. Ninguna operación de edición modifica nada fuera de la carpeta del proyecto.

```
<project>/
  project.json
  original/
    chrNNN.cg            required
    chrNNN.pal           optional (stock palette)
    chrNNN.pat           optional (read-only animation/atlas data)
    chrNNN.ha6           optional (read-only animation sequences)
  extracted/
    catalog.json
    sprites/NNNN.png     8-bit indexed PNG, one per supported .cg image
    metadata/NNNN.json   per-sprite metadata and animation uses
  edits/
    edits.json           index of saved edits (optional; created on first save)
    sprites/NNNN.png     edited indexed PNGs (only modified sprites)
  palette/
    palette.pal          optional custom UNI2-IM palette (1024-byte row)
  automation/            optional Lua scripts (never required by the tool)
```

Las rutas son fijas; las herramientas las calculan en relación con la raíz del proyecto, por lo que un proyecto se puede mover o copiar.

## `project.json`

Escrito con formato 1, generador `Uni2-ModSprites-Addon 0.3.0`. Campos importantes:

| Campo | Significado |
|---|---|
| `format` | versión del formato del proyecto (`1`) |
| `generator` | nombre y versión de la herramienta que escribió el archivo |
| `name` | nombre visible para el usuario del proyecto |
| `character.id` / `character.number` / `character.name` / `character.folder` | derivado de los archivos `chrNNN` suministrados y de la tabla de personajes compartida |
| `originals[]` | ruta relativa, tamaño y SHA-256 de cada archivo original copiado |
| `palette` | modo de paleta (`stock` / `custom`), metadatos de la paleta adjunta |
| `source` | rutas/tamaños/hashes originales de los archivos de entrada (informativo) |

Al cargar un proyecto se vuelven a calcular los hashes de los archivos de `original/` y falla si un original falta o fue alterado. `original/` es inmutable desde el punto de vista de la herramienta: la recuperación implica reemplazar el proyecto.

## `extracted/catalog.json`

Contiene:

- `character` (`id`, `name`, `folder`), estadísticas de origen para `.cg`, `.pat`, `.ha6`, `.pal`
- `sprites[]`: `id`, `name`, `file` (`sprites/NNNN.png`), `width`, `height`, `editable`, `unused`, `issue`,
  `referenceCount`, `tags`
- `sequences[]`: `id`, `name` (vista previa ASCII), `frameCount`, `totalDuration`, `cgLayerCount`, `patLayerCount`,
  `spriteIds`

## `extracted/sprites/NNNN.png`

- PNG indexado de 8 bits (tipo de color 3), con el mismo ancho/alto que los límites de la imagen `.cg`.
- El índice de paleta 0 es transparente; los índices 1..255 provienen de la paleta activa del proyecto. La paleta del
  PNG se escribe usando `workingPngPalette(project)`: opacidad forzada para el índice > 0, índice 0 totalmente transparente.
- Los valores de píxel son índices de paleta. La importación conserva los índices y nunca cuantiza.

Los proyectos más antiguos se pueden regenerar con `uni2-sprite extract --project DIR --force`.

## `extracted/metadata/NNNN.json`

Metadatos por sprite: dimensiones, rectángulo de límites, `typeId`, `bpp`, `supported`, `unused`, `writableSpans`
(rectángulos de alineación usados para editar), `animations` (referencias a secuencias) y `uses` (fotogramas/capas/desplazamientos).
Use este archivo, o la herramienta MCP `format_inspect_cg_image`, para planificar el arte dentro de los tramos editables.

## `edits/edits.json` y `edits/sprites/`

- `edits/edits.json` enumera cada sprite editado (id, dimensiones, ruta del PNG, SHA-256, número de píxeles modificados,
  marca de tiempo del modelo) y registra el hash del `.cg` original contra el cual se validó.
- `edits/sprites/NNNN.png` son PNG indexados de 8 bits que superaron la validación de importación (`CgFile::writeImage`
  sobre los bytes originales, dentro de los tramos, mismas dimensiones).
- Revertir un sprite elimina su PNG y su entrada en el índice.
- `reconstructProjectCg` recorre `edits/sprites`, valida cada edición de nuevo y reescribe solo los bytes de los píxeles
  modificados en una copia de `original/chrNNN.cg`.

## `palette/palette.pal`

Presente solo cuando hay una paleta personalizada adjunta (`uni2-sprite palette set`, MCP `palette_write_custom` +
`palette_set_project`). Se almacena como un único contenedor de paleta UNI2-IM (`pal::serializeFile`: cabecera contada de 16 bytes
+ fila RGBA de 1024 bytes + tráiler `UNI2IMPL` de 136 bytes con nombre/creador/descripción). Eliminarla (`palette reset`,
`palette_clear_project`) restaura la fila 0 de stock / las vistas previas de paleta incrustadas. Al construir un paquete, esta paleta
se puede incrustar como `palette.pal` (o suministrar otra diferente con `--palette`).

## Paquete de variación (`manifest.json`)

Construido por `uni2-sprite build` / MCP `variation_build` / el editor, validado por `package validate`:

```
<outputRoot>/<CharacterFolder>/<VariantName>/
  manifest.json
  sprites/chrNNN.cg
  palette.pal            (optional)
```

Los paquetes actuales usan **manifiesto formato 2** (`kind: "uni2-sprite-variant"`): solo se escriben
`manifest.json`, `sprites/chrNNN.cg` y el `palette.pal` opcional. Los paquetes heredados formato 1 (que también
llevan archivos `sprites/NNNN.png` editados) siguen siendo legibles por la validación; `tools/assemble_mod.py`
compila entradas formato 1 o 2 a formato 2.

| Campo | Contenido |
|---|---|
| `format`, `kind`, `generator` | `2`, `uni2-sprite-variant`, `Uni2-ModSprites-Addon 0.3.0` |
| `id`, `name`, `version`, `author`, `description` | identidad de la variación; `id` es un slug `[a-z0-9][a-z0-9._-]{0,63}`; `name` es también el nombre de la carpeta y debe ser un nombre de carpeta seguro de Windows |
| `character` | `{id, name, folder}` |
| `assets[]` | `{target, path, size, sha256}`; el destino debe ser `data/chrNNN/chrNNN.cg` (los destinos `.pat` se rechazan) y la ruta es `sprites/chrNNN.cg` |
| `sprites[]` | entradas solo de metadatos `{id, width, height}` para cada sprite editado; `path`, `size` y `sha256` (o cualquier otro campo) se rechazan en formato 2. El formato heredado 1 usa `{id, path, size, sha256, width, height}` y sus PNG deben coincidir con el hash y hacer round-trip con los píxeles del `.cg` |
| `palette` | `null` o `{path: "palette.pal", size, sha256, name}` |
| `safety` | `{gameplayDataModified:false, ha6Modified:false, scriptFilesModified:false, allowedTargetsOnly:true}` |
| `source` | `{tool, originalCgSha256, rebuiltCgSha256, editedSprites}` |

La validación rechaza el path traversal, las rutas absolutas, los archivos desconocidos/inesperados (incluido cualquier `.png` en formato 2),
los tamaños/hashes no coincidentes, los destinos no seguros (cualquier cosa fuera de `data/<chr>/<chr>.cg`),
`.ha6`/scripts/datos de gameplay y los archivos comprimidos corruptos; el formato 2 también comprueba `id`/`width`/`height`
de cada sprite frente a los slots de imagen del `.cg` analizado. Véanse [SPRITE_RECONSTRUCTION.md](SPRITE_RECONSTRUCTION.md) y
[MOD_BUILDING.md](MOD_BUILDING.md).

## Bundles de sprites editables (exportación/importación)

Un proyecto también se puede exportar como un **bundle** editable (`uni2-sprite bundle export` / MCP `bundle_export`)
sin reconstruir archivos `.cg`. Un bundle es un directorio o archivo (`zip`, `tar`, `tar.gz`/`tgz`) con
`manifest.json`, `sprites/NNNN.png` (PNG indexados de 8 bits) y un `palette/palette.pal` opcional que transporta la
paleta personalizada del proyecto. `bundle import` valida el manifiesto y el character id, ejecuta la pre-pasada de
paleta (`palette/palette.pal` declarado autoritativo; si no, diferencias consistentes de PLTE en índices usados
capturadas cuando la paleta del proyecto es stock), aplica los PNG cambiados en `edits/` de forma transaccional
(revertiendo sprites iguales al original, dejando intactos los sprites no listados), aplica la paleta destino al
final (`paletteApplied` / `palette_applied`; los PNG editados normalizados la llevan) y rechaza dimensiones/spans
no coincidentes o discrepancias de paleta (`palette_mismatch` / `palette_inconsistent`) antes de escribir. Consulte
[BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md) para el esquema del manifiesto, los límites de archivo y las reglas de
sobrescritura.
