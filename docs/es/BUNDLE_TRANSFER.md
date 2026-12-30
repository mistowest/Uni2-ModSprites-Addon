> Documento en español (es). La versión canónica en inglés está en [../BUNDLE_TRANSFER.md](../BUNDLE_TRANSFER.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Transferencia por Bundles e Importación del Juego

`Uni2-ModSprites-Addon` puede importar archivos de personaje directamente desde una instalación local de UNI2 y
transportar sprites editables entre máquinas como un **bundle** en directorio o archivo. Los bundles contienen
solo PNG indexados, metadatos y paleta opcional; nunca contienen `.cg`, `.ha6`, `.pat` u otros binarios del juego.

## Importar un personaje directamente desde la carpeta del juego

`uni2-sprite game list --root <GAME_DIR>` / MCP `game_list_characters` realiza descubrimiento de solo lectura en:

- `<root>/chrNNN` y `<root>/data/chrNNN` (`data`)
- `<root>/UNI2-IM/Packs/*/data/chrNNN` (`pack:<name>`)

Se acepta un `<root>` que apunte a la carpeta del juego, la carpeta `UNI2-IM`, `Packs/`, una carpeta `data/` o una
carpeta directa `chrNNN`. Solo se informan carpetas que contienen `chrNNN.cg`; los archivos
opcionales `.pal`, `.pat` y `.ha6` aparecen con indicadores de disponibilidad y pueden faltar.

`uni2-sprite game import --root <GAME_DIR> --character chrNNN --out <PROJECT_DIR>` / MCP
`game_import_character` crea un proyecto normal copiando los archivos del candidato seleccionado (sin modificar la
carpeta del juego), aplica opcionalmente `--palette FILE.pal` / `palette_path` y extrae sprites salvo que se pase
`--no-extract` / `extract=false`.

- `--source` / `source` selecciona un candidato por etiqueta (`data`, `pack:<name>`, `custom`),
  por la ruta relativa de la lista o por la ruta absoluta de la carpeta. Sin él se prefiere el candidato `data`;
  si no existe, el primero en orden.
- La carpeta del proyecto debe ser nueva/vacía y estar fuera de la raíz del juego, de cualquier `data/chrNNN` y
  de `UNI2-IM/`. Las herramientas rechazan ubicaciones de proyecto dentro de esas rutas.
- El informe de importación registra la fuente seleccionada, disponibilidad de archivos, tamaño/hash del `.cg`
  (cuando se piden hashes en el listado), conteos de sprites y de extracción; los datos del juego nunca se escriben.

## Bundles de sprites editables

`uni2-sprite bundle export` / MCP `bundle_export` escribe todos los sprites editables, `--id` / `sprite_ids`
seleccionados o solo sprites modificados (`--modified` / `only_modified=true`) como:

```
manifest.json
sprites/0000.png      PNG indexado de 8 bits por sprite exportado (id con 4 dígitos)
sprites/0001.png
palette/palette.pal   paleta personalizada opcional del proyecto (desactivar con --no-palette / include_palette=false)
```

El formato del contenedor se elige con `--format` / `format` o se infiere de la ruta de salida:

| Formato | Valor CLI | Ruta típica | Notas |
|---|---|---|---|
| Directorio | `directory` (alias `dir`, `folder`) | `<dir>` | Se guarda como archivos separados |
| Archivo ZIP | `zip` | `<file>.zip` | Entradas guardadas o deflate crudo, directorio central estándar |
| Archivo TAR | `tar` | `<file>.tar` | Cabeceras ustar, solo archivos regulares |
| TAR con gzip | `tar.gz` (alias `tgz`, `gzip`) | `<file>.tar.gz`, `<file>.tgz` | gzip de miembro único envolviendo un TAR |

La exportación de bundle rechaza rutas dentro de la carpeta del juego o de `original/` del proyecto. Archivos
existentes y directorios no vacíos requieren `--force` / `overwrite=true` (el MCP también requiere
`confirm_overwrite=true`). Un directorio no vacío sin `manifest.json` nunca se sobrescribe, incluso con force.
Exportar un subconjunto sin sprites es un error.

### Manifiesto

`manifest.json` es JSON UTF-8 con formato `1` y kind `uni2-sprite-bundle`:

```json
{
  "format": 1,
  "kind": "uni2-sprite-bundle",
  "generator": "Uni2-ModSprites-Addon 0.1.0",
  "character": { "id": "chr000", "name": "Hyde", "folder": "Hyde" },
  "project": "My Project",
  "source": { "cgSha256": "<original .cg sha256>" },
  "palette": { "custom": false, "name": "", "file": "" },
  "sprites": [
    {
      "id": 0,
      "name": "000_idle_a.bmp",
      "width": 8,
      "height": 8,
      "modified": true,
      "file": "sprites/0000.png",
      "size": 887,
      "sha256": "<png sha256>"
    }
  ],
  "safety": {
    "gameplayDataModified": false,
    "ha6Modified": false,
    "patModified": false,
    "containsGameArchives": false
  }
}
```

El manifiesto solo contiene identidad del personaje, hashes/tamaños/dimensiones de los PNG y metadatos de la
paleta. Nunca lista payloads `.cg`, `.ha6` o `.pat`.

### Inspeccionar y reimportar un bundle

`uni2-sprite bundle inspect --bundle <PATH> [--format F]` / MCP `bundle_inspect` es de solo lectura. Valida el
contenedor, manifiesto, rutas, estructura de PNG y paleta opcional, e informa formato, entradas de sprite,
hashes del resumen de entradas, si la paleta está incluida, avisos y `modified_since_export` cuando el SHA-256
actual de un sprite difiere de `manifest.json` (por ejemplo tras editar el PNG externamente).

`uni2-sprite bundle import --project <DIR> --bundle <PATH>` / MCP `bundle_import` reimporta PNG editados en un
proyecto existente con el mismo character id:

1. Todas las entradas del archivo se analizan y limitan en memoria primero: rutas relativas seguras, sin
   duplicados, sin entradas cifradas, sin enlaces simbólicos, sin compresión no soportada, sin ZIP64, CRCs
   válidos, gzip de miembro único sin datos extra, solo archivos declarados por el manifiesto y paleta opcional
   válida.
2. El character id del manifiesto debe coincidir con el del proyecto; cada sprite listado debe ser editable en el
   proyecto y tener dimensiones iguales. Cada PNG se decodifica (indexado de 8 bits por defecto; RGBA solo se
   acepta con `--accept-rgba` / `accept_rgba=true` y mapeo exacto sin pérdidas a la paleta) y se prueba con el
   escritor `.cg` antes de registrar cualquier edición.
3. Pre-pasada de paleta antes del mapeo de píxeles: un `palette/palette.pal` declarado es autoritativo. Sin
   paleta declarada, los valores PLTE de los PNG indexados en los índices usados se comparan con la paleta del
   proyecto; cuando la paleta del proyecto es stock, las diferencias consistentes se capturan como paleta destino,
   mientras que las discrepancias entre sprites (o cualquier diferencia si el proyecto ya tiene paleta
   personalizada) se rechazan como `palette_inconsistent` / `palette_mismatch`. El índice `0` y los índices no
   usados se ignoran.
4. Cada PNG se decodifica (indexado de 8 bits por defecto; RGBA solo se acepta con `--accept-rgba` /
   `accept_rgba=true` y mapeo exacto sin pérdidas a la paleta destino, declarada o capturada) y se prueba con el
   escritor `.cg` antes de registrar cualquier edición. Los PNG indexados cuyas entradas PLTE usadas discrepan de
   una paleta declarada se rechazan como `palette_mismatch`.
5. Los PNG cambiados se convierten en ediciones guardadas; los PNG iguales al original revierten una edición
   guardada existente; los PNG iguales al sprite actual quedan sin cambios. Los PNG no listados en el bundle
   permanecen intactos.
6. Si la importación reemplazaría o eliminaría una edición guardada existente, el comando se rechaza salvo que se
   suministren `--force` (CLI) o `allow_overwrite=true` y `confirm_overwrite=true` (MCP). `--dry-run` /
   `dry_run=true` valida e informa los conteos planeados sin escribir (la captura de paleta es solo en memoria).
7. Las escrituras usan respaldo/rollback: un fallo al escribir una edición, eliminar una edición, actualizar
   `edits/edits.json` o aplicar la paleta restaura los archivos y la paleta anteriores. Una paleta destino
   declarada o capturada diferente de la paleta del proyecto se aplica al final (`paletteApplied` / MCP
   `palette_applied`; los PNG editados normalizados llevan la paleta destino).
8. Las discrepancias de hash del manifiesto producen avisos en `bundle_inspect`; no rechazan un PNG válido. Un
   `palette/palette.pal` incluido se valida, se informa (`palette_included` / `palette_present`) y se usa como
   paleta destino.

### Límites de seguridad

- Los bundles de archivo y directorio están limitados a 10.000 entradas, 128 MiB por entrada, 512 MiB de tamaño
  total descomprimido y 256 MiB de archivo; el JSON del manifiesto está limitado a 8 MiB.
- Los lectores TAR/Directorio rechazan rutas absolutas, `..`, barras invertidas, prefijos de unidad, enlaces
  simbólicos y archivos especiales; los lectores permiten solo los archivos declarados por el manifiesto
  (`manifest.json`, `sprites/NNNN.png`, `palette/palette.pal`).
- La importación de bundle nunca escribe datos del juego, `.ha6` o `.pat`, nunca crea proyectos y nunca altera
  originales.

## Validar un bundle antes de importarlo

`uni2-sprite bundle validate --project <DIR> --bundle <PATH> [--format F] [--accept-rgba] [--json]` / MCP
`bundle_validate` (`project_dir`, `bundle_path` y `format`/`accept_rgba` opcionales) comprueba un bundle contra un
proyecto existente **en modo solo lectura** e informa **todos** los problemas en lugar de detenerse en el primero.
`writesPerformed` / `writes_performed` siempre es `false`: nunca edita el proyecto, el bundle, `original/` ni
archivos del juego.

El validador aplica las mismas reglas que `bundle import`; un bundle con `valid=true` (`errorCount=0`) y sin
sprites inválidos es aceptado por la importación (los avisos no bloquean la importación). Reglas y códigos de
problema:

| Ámbito | Requisito | Código(s) de problema |
|---|---|---|
| Contenedor | Directorio o archivo `.zip`/`.tar`/`.tar.gz`/`.tgz` legible dentro de los límites de seguridad; solo `manifest.json` en la raíz, `sprites/NNNN.png` declarados y `palette/palette.pal` opcional declarado; sin duplicados, traversal, rutas absolutas, symlinks, cifrado, compresión no soportada, ZIP64, CRCs inválidos ni gzip multimembro/con datos extra | `archive_invalid`, `duplicate_entry`, `unexpected_entry` |
| Manifiesto | JSON UTF-8 de hasta 8 MiB, `format` = `1`, `kind` = `uni2-sprite-bundle`; `character.id` canónico en minúsculas `chrNNN` igual al del proyecto; array `sprites` no vacío | `manifest_missing`, `manifest_invalid`, `character_mismatch`, `no_sprites` |
| Paleta | `palette.file` vacío o exactamente `palette/palette.pal`; `palette.custom=true` exige archivo; un archivo declarado debe existir y analizarse como `.pal`; un `palette/palette.pal` no declarado se rechaza. Un archivo declarado es autoritativo; si no, las diferencias consistentes de PLTE en índices usados se capturan cuando la paleta del proyecto es stock | `palette_declaration`, `palette_missing`, `palette_invalid`, `palette_unexpected` |
| Consistencia de paleta | Los valores PLTE de los PNG indexados en los índices usados `1..255` deben coincidir con la paleta declarada, o concordar entre sí y (en proyectos stock) ser capturables; el índice `0` y los índices no usados se ignoran | `palette_mismatch`, `palette_inconsistent` |
| Entrada de sprite | Id entero no negativo único de un sprite editable del proyecto; `file` exactamente `sprites/%04d.png` para ese id; `width`/`height` positivos del manifiesto iguales a los del sprite del proyecto y a la cabecera PNG | `sprite_id_out_of_range`, `sprite_not_editable`, `dimensions_project_mismatch`, `dimensions_manifest_mismatch`, `missing_file` |
| Píxeles del PNG | PNG válido y decodificable; **indexado con paleta de 8 bits** (tipo de color 3, profundidad 8 bits) salvo que se use `--accept-rgba` / `accept_rgba=true`; solo se importan *índices* de paleta | `png_invalid`, `png_decode_failed`, `not_indexed` |
| Solo RGBA | Alfa `0` es el índice transparente `0`; alfa `1..254` se rechaza; RGB con alfa opaco `255` debe coincidir con **exactamente un** índice entre `1..255` de la paleta destino (declarada o capturada; si no, la del proyecto; el índice 0 es transparencia y nunca se compara). Los diagnósticos (recuentos de colores/píxeles distintos y muestras de RGB / coordenadas) siempre se calculan para PNG no indexados; el mapeo exacto solo se acepta con `accept_rgba` | `rgba_semi_transparent`, `rgba_unmatched_colours`, `rgba_ambiguous_colours` |
| Spans de alineación | Todo píxel distinto de cero debe quedar dentro de un rectángulo de alineación almacenado de esa imagen en el `.cg` del proyecto; los píxeles fuera de los spans son implícitamente transparentes (índice 0). Las dimensiones y los spans no pueden cambiar | `outside_alignment_span` |
| Prueba `.cg` y original | Los píxeles decodificados se escriben en una **copia** del `.cg` del proyecto con `CgFile::writeImage` (`representable=true` si tiene éxito); los píxeles originales solo se leen para calcular `changed_pixels` (0 significa que el sprite es igual al original y la importación revertiría una edición) | `write_probe_failed`, `original_read_failed` |
| Tamaño/hash del manifiesto | El tamaño en bytes y el SHA-256 del archivo se comparan con el manifiesto y se informan solo como **avisos**; la importación ignora el `size` del manifiesto y acepta PNG editados externamente | `manifest_size_mismatch`, `manifest_hash_mismatch` |

Cada problema tiene `code`, `severity` (`error` o `warning`), `scope` (`bundle`, `manifest`, `palette` o
`sprite`), `spriteId`/`sprite_id` (`-1` para problemas de nivel de bundle), `file` y `message`. Los fallos
estructurales se detienen pronto con un único problema (`archive_invalid`; si no, `manifest_missing`; si no,
`manifest_invalid`); todas las demás reglas de bundle y sprite se comprueban y todos los problemas se recopilan.
`valid` es verdadero solo cuando `errorCount == 0`; el `valid` de un sprite es verdadero cuando no tiene problema
de severidad error, y los recuentos del bundle cubren problemas de bundle y por sprite.

El resultado contiene un registro por sprite del manifiesto con todas las mediciones, incluso si otra comprobación
falló: `id`, `name`, `file`, `present`, `projectSpriteFound`, `manifestWidth`/`manifestHeight`,
`actualWidth`/`actualHeight`, `projectWidth`/`projectHeight`, `colorType`, `bitDepth`, `indexed`,
`mappedFromRgba`, `sizeMatches`, `hashMatches`, `pixelCount`, `changedPixels`, `outsideSpanNonZero`,
`semiTransparentPixels`, `unmatchedColors`, `unmatchedPixels`, `ambiguousColors`, `ambiguousPixels`,
`representable`, `valid` e `issues[]` (MCP usa `snake_case`, por ejemplo `project_sprite_found`,
`outside_span_nonzero`, `mapped_from_rgba`). Los campos de nivel de bundle son `valid`,
`characterId`/`character_id`, `projectCharacterId`/`project_character_id`, `acceptRgba`/`accept_rgba`,
`errorCount`/`error_count`, `warningCount`/`warning_count`, `spriteCount`/`sprite_count`,
`validSpriteCount`/`valid_sprite_count`, `invalidSpriteCount`/`invalid_sprite_count`, `issues[]` y
`writesPerformed`/`writes_performed` (`false`).

La CLI devuelve `0` cuando es válido y `1` cuando es inválido (o en errores operativos como ruta ausente,
proyecto ilegible o formato desconocido, que devuelven `{ "ok": false, "error": ... }`); en la salida JSON `ok`
refleja `valid`. MCP devuelve un resultado normal con `ok=true` y `valid=false` para un bundle inválido (los
errores operativos devuelven `isError: true`). La referencia completa de reglas por sprite y códigos de problema
está en la Skill `validate-bundle` (`skills/workflows/validate-bundle/SKILL.md`).

## Resumen CLI y MCP

| Acción | CLI | MCP |
|---|---|---|
| Listar personajes de una carpeta del juego | `uni2-sprite game list --root DIR [--hashes]` | `game_list_characters` |
| Crear proyecto desde archivos del juego | `uni2-sprite game import --root DIR --character chrNNN --out PROJECT` | `game_import_character` |
| Exportar bundle editable | `uni2-sprite bundle export --project PROJECT --out PATH [--format F] [--id N ...] [--modified] [--no-palette] [--force]` | `bundle_export` |
| Validar bundle en modo solo lectura | `uni2-sprite bundle validate --project PROJECT --bundle PATH [--format F] [--accept-rgba] [--json]` | `bundle_validate` |
| Inspeccionar bundle | `uni2-sprite bundle inspect --bundle PATH [--format F]` | `bundle_inspect` |
| Importar bundle en un proyecto | `uni2-sprite bundle import --project PROJECT --bundle PATH [--format F] [--accept-rgba] [--dry-run] [--force]` | `bundle_import` |

## Ejemplos

```bash
# Descubrir e importar directamente desde una instalación del juego (archivos del juego son de solo lectura)
uni2-sprite game list --root "/games/UNI2" --hashes
uni2-sprite game import --root "/games/UNI2" --character chr000 --out /work/character

# Exportar, editar en otro equipo, validar, inspeccionar y reimportar
uni2-sprite bundle export --project /work/character --out /work/character-bundle.zip --format zip
uni2-sprite bundle validate --project /work/character --bundle /work/character-bundle.zip --format zip
uni2-sprite bundle validate --project /work/character --bundle /work/character-bundle.zip --json
uni2-sprite bundle inspect --bundle /work/character-bundle.zip
uni2-sprite bundle import --project /work/character --bundle /work/character-bundle.zip --dry-run
uni2-sprite bundle import --project /work/character --bundle /work/character-bundle.zip

# Inspeccionar diagnósticos RGBA antes de decidir si el mapeo RGBA exacto es aceptable
uni2-sprite bundle validate --project /work/character --bundle /work/rgba-bundle.zip --accept-rgba --json
```

```json
{"name": "bundle_export", "arguments": {"project_dir": "/work/character",
  "output_path": "/work/character-bundle.tar.gz"}}
```

```json
{"name": "bundle_validate", "arguments": {"project_dir": "/work/character",
  "bundle_path": "/work/character-bundle.tar.gz", "format": "tar.gz"}}
```

```json
{"name": "bundle_import", "arguments": {"project_dir": "/work/character",
  "bundle_path": "/work/character-bundle.tar.gz", "dry_run": true}}
```

## Limitaciones

- Los bundles cargan solo sprites editables 8bpp typeId 0 como PNG indexados; las dimensiones y los spans de
  alineación almacenados siguen sin poder cambiar. Los PNG no indexados se rechazan salvo que se permita
  explícitamente el mapeo RGBA exacto.
- Los archivos ZIP no son ZIP64, cifrados ni multidisco; TAR usa entradas ustar de archivo regular sin
  hardlinks/symlinks; gzip debe ser de miembro único sin bytes extra.
- La importación de bundle puede cambiar la paleta del proyecto una sola vez (archivo declarado o diferencias
  PLTE consistentes capturadas en proyecto stock); las paletas conflictivas entre sprites se rechazan en lugar de
  importarse parcialmente. Solo se importan índices, así que un PNG recoloreado externamente sigue dependiendo de
  su PLTE/paleta destino. Las paletas exportadas son opcionales (`--no-palette` / `include_palette=false`).
- `bundle validate` / `bundle_validate` es de solo lectura y valida contra el `.cg` de un proyecto; informa
  mediciones por sprite y todos los problemas, pero no renderiza ni carga sprites en el juego. Un informe válido
  no es validación dentro del juego (**En investigación**; vea [MOD_BUILDING.md](MOD_BUILDING.md) y la Skill
  `validate-bundle`).
- El descubrimiento recorre el layout de carpetas documentado; no descomprime archivos de juego arbitrarios. Los
  sprites importados siguen sujetos a la misma limitación de validación en el juego que el resto del pipeline
  (renderizado en el juego está **En investigación**; vea [MOD_BUILDING.md](MOD_BUILDING.md)).
