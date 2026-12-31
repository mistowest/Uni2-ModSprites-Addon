> Documento en español (es). La versión canónica en inglés está en [../DIAGNOSTICS_EXPORT.md](../DIAGNOSTICS_EXPORT.md). Los nombres de archivos, comandos y rutas no cambian.

# Exportación de diagnósticos

`Uni2-ModSprites-Addon` incluye un exportador genérico de diagnósticos orientado a IA para los 28
personajes stock. Lee los datos indexados de los sprites y una fuente de paleta opcional, y escribe
un informe visual y legible por máquina sobre qué índices de paleta usa cada sprite. No existe tabla
ni rama por personaje, no se embebe ningún recurso del juego en el repositorio y los diagnósticos
nunca modifican el proyecto, el paquete, archivos del juego ni datos de gameplay.

## Puntos de entrada

- **CLI**:
  `uni2-sprite diagnostics export (--project DIR | --package DIR) --out DIR [--source working|original] [--palette original|active|embedded|custom] [--palette-file FILE.pal] [--label NAME] [--lang en|pt-BR|es] [--zip] [--force] [--json]`
- **MCP**: `diagnostics_export` en el dominio `bundles` (también disponible mediante el binario
  unificado `uni2-mcp`). Entradas: `output_dir` (obligatoria), exactamente uno de `project_dir` o
  `package_dir`, y opcionales `source`, `palette_mode`, `palette_file`, `label`, `language`,
  `create_zip`, `zip_path`, `overwrite`, `confirm_overwrite`.
- **Menú del add-on**: cada variación válida en la ventana **Sprite Variations — Status** tiene un botón
  **Diagnostics** (etiqueta localizada). El botón escribe `<selector>|<language>` en
  `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics.request`; el handler nativo en `OnFrame` consume el
  archivo e inicia un hilo de trabajo en segundo plano de baja prioridad, así que el bucle de frames del
  juego nunca se bloquea mientras se generan los artefactos. El hilo exporta solo carpeta con
  `paletteMode=original` a
  `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`; `OnFrame` recoge el
  resultado completado en el hilo del juego para registrarlo en el log y mostrar un toast. Una solicitud
  hecha mientras ya hay una exportación en curso se consume y se ignora con un aviso, y el paquete nunca
  se modifica. El clic del menú, la capacidad de respuesta durante la exportación y la recogida de los
  archivos dentro del juego están **en investigación** (la exportación síncrona fue reemplazada por el
  hilo en segundo plano; aún no verificada en el juego en ejecución aquí).

## Fuentes

- **Proyecto** (`--project` / `project_dir`): lee todos los sprites editables. `source=working`
  (predeterminado) usa las ediciones guardadas en los PNG de trabajo; `source=original` lee los
  sprites originales del `.cg`. `working` y `original` son los únicos valores aceptados.
- **Paquete Tipo B** (`--package` / `package_dir`): el paquete se valida primero con las mismas
  reglas de `variation_validate` (manifiesto, hashes, rutas seguras, restricciones de destino,
  paleta). Los sprites provienen del `.cg` reconstruido validado dentro del paquete; `source` se
  acepta, pero un paquete siempre usa su `.cg`.

El destino (`output_dir` y `zip_path`, cuando se indica) debe quedar fuera de la carpeta del proyecto
o paquete de origen y no puede parecer una ruta de datos `data/chrNNN` del juego. La salida es solo
carpeta por defecto; `--zip` / `create_zip=true` además archiva la carpeta de salida en `zip_path` o
`<output_dir>.zip`.

## Modos de paleta

| Modo | Origen de la fila 0 usada en los colores originales del CSV, diagnósticos y máscaras |
|---|---|
| `original` (predeterminado) | Fila 0 stock/original. Para un paquete es la fila 0 de `palette.pal` del paquete cuando existe; si no, la paleta validada/fallback embebido descrito por `palette_description` del resultado |
| `active` | Paleta personalizada del proyecto cuando está adjunta; si no, stock/original; para un paquete, fila 0 de `palette.pal` cuando está declarada; si no, la paleta embebida del `.cg` |
| `embedded` | Paleta embebida en el `.cg` en el offset `0x14`, alfa forzado a 255 |
| `custom` | Archivo `.pal` pasado en `--palette-file` / `palette_file`; la opción se rechaza en cualquier otro modo |

El modo de paleta solo selecciona la fila 0 de referencia mostrada en los artefactos (colores
originales del CSV y etiquetas descriptivas). Nunca cambia la paleta del proyecto, el paquete ni
ningún `.cg`.

## Salidas

`label` usa por defecto el nombre del personaje saneado y prefija los nombres de los artefactos.
`language` selecciona el idioma de `README.txt` (`en` por defecto, `pt-BR` o `es`).

| Archivo | Contenido |
|---|---|
| `<label>_Diagnostic.pal` | `.pal` contado válido de UNI2-IM (cabecera de 16 bytes + una fila de 1024 bytes + trailer `UNI2IMPL`, 1176 bytes). Los índices usados reciben colores artificiales vivos distintos, los no usados quedan gris oscuro y el índice 0 es negro. Es una herramienta de diagnóstico, no un esquema de color listo para el juego |
| `<label>_UsedIndices.png` | Mapa 16×16 de los 256 índices; las celdas usadas muestran conteo de píxeles/sprites y color hexadecimal artificial |
| `<label>_DiagnosticSprites.png` | Vista general de 2048px de ancho con todos los sprites recortados a su caja no transparente a 50% (vecino más cercano) con los colores artificiales |
| `masks/index_NNN.png` | Una hoja de máscara 1-bit por índice no cero usado (`001..254`), 4096px de ancho y altura compartida, negro = el píxel no usa el índice, blanco = lo usa; todos los sprites comparten un diseño de recorte |
| `<label>_IndexCounts.csv` | Una fila por índice (256 filas): `index`, `used`, `original_r/g/b/a`, `original_hex`, `pixels`, `sprites_with_index`, `diagnostic_r/g/b`, `diagnostic_hex`; el índice 0 incluye relleno transparente |
| `layout.json` | Diseño exacto de cada sprite en todas las máscaras (`id`, `file`, `x`, `y`, `width`, `height`, `sourceCrop`) |
| `manifest.json` | Hashes y tamaños de archivos, información de la paleta de origen, id/nombre del personaje, conteo de sprites, totales de píxeles opacos/transparentes, índices usados y lista de archivos |
| `README.txt` | Explicación localizada de cada artefacto y sus columnas |

El resultado estructurado del CLI `--json` y del MCP informa `output_dir`, `label`, `language`,
`source_kind`, `source_name`, `character_id`, `character_name`, `palette_mode`, `palette_file`,
`palette_sha256`, `palette_rows`, `palette_used_row`, `palette_description`, rutas relativas de los
artefactos, `manifest_sha256`, `manifest_bytes`, totales de sprites/píxeles, `used_index_count`,
`used_index_list`, `mask_count`, `mask_files`, `mask_sheet_width`, `mask_sheet_height`,
`overview_width`, `overview_height`, `files`, `total_bytes` y campos de zip cuando se solicita.

## Seguridad y reglas de sobrescritura

- Los diagnósticos son de solo lectura respecto al origen: no se modifica ningún `.cg`, `.pat`,
  `.ha6`, archivo de proyecto, archivo de paquete ni dato de gameplay. `writes_performed` (MCP) es
  `true` solo porque la carpeta/zip de salida se crea fuera del origen.
- El exportador rechaza escribir dentro del proyecto/paquete, dentro de `original/` o en una ruta
  que parezca datos `data/chrNNN` del juego.
- Una carpeta de salida no vacía o un zip existente se rechaza salvo que se pasen
  `overwrite=true` y `confirm_overwrite=true` en MCP, o `--force` en la CLI. Trate la sobrescritura
  como destructiva y pregunte al usuario antes.
- Una entrada inválida (ambos o ningún origen, paleta/origen/idioma desconocidos, `palette_file`
  fuera de `custom`, `.pal` inválido, paquete inválido) falla con un error explícito y no escribe
  nada.

## Protocolo de solicitud del add-on

`menu.lua` escribe el texto `<selector>|<language>` (por ejemplo `Vatista/MyVariation|pt-BR`) en
`UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics.request`. El add-on nativo sondea las solicitudes
cada ~400 ms, consume el archivo, resuelve el selector a un paquete válido y llama a la misma
implementación `exportPackageDiagnostics` con `paletteMode=original` en un hilo de trabajo en segundo
plano de baja prioridad (el hilo nunca llama a APIs del host), escribiendo en
`diagnostics/<Character>_<Variation>/` del add-on. El callback nativo `OnFrame` recoge la finalización en
el hilo del juego, registra el resultado o error en el log y muestra un toast; solo se ejecuta una
exportación a la vez y una solicitud recibida durante una exportación en curso se consume y se ignora
con un aviso. El hilo se espera al cerrar el add-on. Las pruebas unitarias cubren la lectura/consumo de
la solicitud, selectores desconocidos, nombres de artefactos e idioma del README; el comportamiento real
del menú dentro del juego y la capacidad de respuesta del bucle del juego **no están verificados** aquí.

## Relacionados

- [BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md) — bundles editables y reglas de validación
- [MOD_BUILDING.md](MOD_BUILDING.md) — menú del add-on y checklist de verificación manual
- [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md) — paletas y comportamiento del override `.pal`
- [MCP_TOOLS_REFERENCE.md](MCP_TOOLS_REFERENCE.md) — esquema completo de `diagnostics_export`
- [Skill export-diagnostics](../../skills/workflows/export-diagnostics/SKILL.md)
