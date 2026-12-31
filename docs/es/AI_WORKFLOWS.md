> Documento en español (es). La versión canónica en inglés está en [../AI_WORKFLOWS.md](../AI_WORKFLOWS.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Flujos de trabajo de IA

Procedimientos de extremo a extremo que un agente puede seguir con las herramientas MCP. Cada uno corresponde a una Skill bajo `skills/` y usa solo herramientas validadas por esquema del núcleo compartido. Los pasos de escritura e instalación requieren la aprobación explícita del usuario.

## Flujo de trabajo 1 — Inspeccionar un personaje antes de editar

**Objetivo:** entender los archivos de un personaje y elegir sprites editables.

1. `knowledge_get_character` con `character_id` `chrNNN` (o leer `characters/chrNNN-Name/`).
2. `character_list` para confirmar IDs y carpetas; `character_inspect` en su propia carpeta de assets devuelve tamaños, SHA-256, recuentos del catálogo y editabilidad.
3. `project_create` con `name`, `cg_path` (además de `pal_path`/`pat_path`/`ha6_path` si no se infieren de los hermanos) y un `project_dir` vacío. Alternativamente, llame a `game_list_characters` sobre una raíz local del juego y a `game_import_character` con `character_id`, un `source` opcional (etiqueta o ruta del candidato) y un `project_dir` vacío fuera de la raíz del juego.
4. `sprite_list` con `editable_only=true` y filtros opcionales; `sprite_info` para límites, editabilidad, archivos y usos de `.ha6`; `format_inspect_cg_image` para la estructura en bruto y los spans.
5. `sprite_render` con la paleta activa para inspeccionar visualmente un candidato.

**Precauciones:** copie solo originales; nunca oriente la salida hacia la carpeta `data/chrNNN` del juego.

## Flujo de trabajo 2 — Editar un sprite y reconstruir

1. `sprite_export_png` (`indexed=true`) a `work/NNNN.png`.
2. Editar píxeles usando solo índices de paleta; el índice 0 es transparente; manténgase dentro de los spans editables informados por `sprite_info` / `format_inspect_cg_image`. Mantenga el PNG indexado de 8 bits.
3. `sprite_import_png` con el mismo `sprite_id`; la herramienta rechaza cambios de dimensiones, píxeles no cero fuera de los spans y colores RGBA ambiguos antes de registrar la edición. Para cambios pequeños `sprite_edit_pixels` acepta `changes: [{"x": .., "y": .., "index": ..}]` directamente.
4. `sprite_compare` / `sprite_render` para revisar.
5. `reconstruct_verify` para el round-trip estable en bytes y `project_integrity` para los hashes originales.
6. `reconstruct_build` a un `output_cg_path` seguro y explícito (nunca `original/`, `data/`, `.ha6` o `.pat`).

## Flujo de trabajo 3 — Construir, validar e instalar un paquete de variación

1. Complete al menos una edición de sprite guardada (las ediciones existentes pueden reimportarse con `bundle_import`; inspeccione primero y use `dry_run=true`).
2. `variation_build` con `output_root`, `id` y `name` de la variación, `palette_override` opcional (`.pal` personalizada) y `overwrite` si se reemplaza. Cuando el proyecto tiene plantillas opcionales `csel`/`ava` (desde `csel_path`/`ava_path` de `project_create` o inferidas del diseño del juego), las ediciones de batalla coincidentes también se derivan en los recursos opcionales `sprites/csel_chrNNN.cg`/`sprites/ava_chrNNN.cg`.
3. `variation_validate` sobre `<output_root>/<CharacterFolder>/<Name>`.
4. Opcionalmente `variation_list` contra `<uni2_im_root>` (devuelve variaciones instaladas y copias de seguridad).
5. Instalar con `variation_install` (`confirm=true` solo después de que el usuario lo autorice; `overwrite=true` reemplaza una carpeta existente tras hacer una copia de seguridad). `variation_restore_backup` necesita `backup_dir`, `uni2_im_root` y `confirm=true`.
6. Para uso en el juego con el add-on, confirme que `UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}` está instalado. El add-on genera una `<Variation>.pal` seleccionable en `UNI2-IM/Palettes/<CharacterFolder>/` para cada paquete válido; elija esa paleta en el menú normal de paletas del juego para activar la variación correspondiente para ese lado. En batalla, el add-on intercambia el `chrNNN.cg` del paquete en memoria mediante un propietario de paleta en sombra; no se escribe ningún `.cg` en `UNI2-IM/Mods/`. Las selecciones stock/ajenas/vacías conservan los sprites originales, las vistas previas de selección/lobby siempre permanecen originales, y cada lado P1/P2 sigue su propia paleta activa. Abra `F1 -> Mod -> Sprite Variations — Status` para la vista de solo lectura de paquetes/paletas/hooks/batalla/colisiones, el toggle `Enabled` y **Refresh packages**; no hace falta reiniciar el juego. Salga y vuelva a entrar en la partida después de cambiar si ya estaba cargada. En el mismo menú, **Diagnostics** exporta una carpeta de diagnósticos para una variación válida.
7. Para distribución local, coloque el paquete (o un zip del mismo) en `inbox/` y ejecute el ensamblado del Mod (objetivo `tools/assemble_mod.py` / `uni2-mod`); consulte [MOD_BUILDING.md](MOD_BUILDING.md).

**Limitación:** la apariencia/selección dentro del juego y el renderizado del propietario de paleta en sombra no se han verificado en el juego en ejecución en este entorno. Use la lista de verificación manual en el juego en [MOD_BUILDING.md](MOD_BUILDING.md).

## Flujo de trabajo 4 — Editar por lotes un personaje

1. Inspeccionar metadatos de todos los sprites editables (`sprite_list` + `sprite_info` para los candidatos).
2. Exportar un bundle (`bundle_export`: directorio, `.zip`, `.tar` o `.tar.gz`/`.tgz`, opcionalmente `sprite_ids` o `only_modified=true`) o sprites individuales (`sprite_export_png`, `indexed=true`) y aplicar ediciones de píxeles deterministas fuera de línea con un script que lee PNG indexados y escribe PNG indexados editados usando solo índices de paleta existentes.
3. Ejecutar `bundle_inspect` para registrar avisos de hash del manifiesto, luego `bundle_import` con `dry_run=true` seguido de la importación real; o importar cada PNG editado con `sprite_import_png`. Se requieren indicadores de overwrite/confirm para reemplazar o eliminar ediciones existentes; los fallos dejan intactas las ediciones anteriores.
4. Validar con `reconstruct_validate` / `reconstruct_verify` y construir un paquete de variación.

## Flujo de trabajo 5 — Análisis Lua en sandbox

1. `script_lua_capabilities` para confirmar el soporte de Lua, la API y los límites.
2. `script_lua_run` con `script_text` o `script_path` es de solo lectura: inspeccionar sprites, resúmenes e indicadores de paleta, registrar resultados. Sin escrituras de archivos.

## Flujo de trabajo 6 — Ensamblar el Mod con nuevos paquetes

1. Reunir paquetes validados en `inbox/` (carpetas o zips).
2. Compile y verifique el add-on híbrido (objetivo `uni2_modsprites_addon`, `tools/verify_addon.py`), después ejecute
   `tools/build_mod.ps1` en Windows o `python3 tools/assemble_mod.py --addon-dir <staged> --inbox inbox --out dist/...
   --cli build/uni2-sprite` en otros sistemas.
3. Revisar el resumen impreso, las advertencias (`no packages`) y `BUILD_INFO.json` (hashes del add-on y diseño de los paquetes).
4. Verificar el staging con `uni2-sprite package list --root <out>/UNI2-IM`.

## Flujo de trabajo 7 — Importar un personaje directamente desde la instalación del juego

Skill: `bundle-and-game-transfer`.

1. `game_list_characters` con `game_root` (y `include_hashes=true` cuando importan los hashes) recorre `<root>/chrNNN`,
   `<root>/data/chrNNN` y `<root>/UNI2-IM/Packs/*/data/chrNNN`; también se aceptan `UNI2-IM/`, `Packs/`, `data/` o
   una carpeta directa `chrNNN`. Solo se informan carpetas que contienen `chrNNN.cg`; los archivos opcionales
   `.pal`/`.pat`/`.ha6` ausentes se toleran.
2. Revisar `candidates[]`: cada entrada trae `source` (`data`, `pack:<name>` o `custom`),
   `relative_directory`, indicadores de disponibilidad, tamaños y `cg_sha256` opcional.
3. Llamar a `game_import_character` con `game_root`, `character_id`, un `project_dir` vacío fuera de la raíz del
   juego y, opcionalmente, `name`, `source` (etiqueta, ruta relativa o carpeta absoluta del candidato), `palette_path`
   y `extract` (por defecto `true`). Sin `source`, se prefiere el candidato `data`.
4. Confirmar `game_data_modified=false` y el origen en el resultado; luego continuar editando o exportar un bundle.

**Precauciones:** los archivos del juego son de solo lectura; se rechazan proyectos dentro de la raíz del juego,
`data/chrNNN` o `UNI2-IM`.

## Flujo de trabajo 8 — Exportar, editar en otro equipo y reimportar un bundle de sprites

Skill: `bundle-and-game-transfer` (detalles en [BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md)).

1. `bundle_export` con `project_dir` y un nuevo `output_path`; elija `format` (`directory`, `zip`, `tar`,
   `tar.gz`/`tgz`) o deje que decida la extensión de la ruta. `sprite_ids`, `only_modified=true` e
   `include_palette=false` opcionales restringen el bundle. La salida existente requiere `overwrite=true` y
   `confirm_overwrite=true` (nunca rutas del juego u `original/`).
2. Mueva el bundle al otro equipo y edite `sprites/NNNN.png` con un editor de PNG indexado, conservando dimensiones,
   índices de paleta y spans editables. Edite `palette/palette.pal` solo si el bundle debe llevar otra paleta para
   revisión/distribución: al importar, una paleta declarada es autoritativa y cambia la paleta del proyecto
   (`palette_applied`); sin paleta declarada, las diferencias consistentes de PLTE en índices usados se capturan
   cuando la paleta del proyecto es stock.
3. `bundle_inspect` para verificar la estructura del bundle y ver `modified_since_export` / avisos de hash del
   manifiesto para PNG editados externamente.
4. `bundle_import` con `dry_run=true` para previsualizar `edited_ids`, `reverted_ids`, `unchanged_ids`,
   `changed_pixels`, `palette_present`, `palette_applied` y `writes_performed`; luego llame de nuevo a
   `bundle_import` sin `dry_run` para aplicar (incluida la paleta destino declarada o capturada). Si una edición
   guardada existente sería reemplazada o eliminada, la llamada se rechaza hasta suministrar `allow_overwrite=true`
   y `confirm_overwrite=true`.
5. Ejecutar `project_integrity`, `sprite_compare` y `palette_project_info`, luego `reconstruct_verify` y el
   empaquetado de variación (use `palette_override` o la fila exacta de paleta necesaria para el paquete
   reconstruido), o exportar de nuevo el bundle actualizado.

**Precauciones:** la importación de bundle valida cada entrada antes de escribir, ejecuta la pre-pasada de paleta
antes del mapeo RGBA, rechaza `palette_mismatch` / `palette_inconsistent` y character ids distintos, entradas con
traversal/duplicados/symlink/cifrado, ZIP64 y datos gzip inseguros, hace rollback de ediciones y paleta si falla
la escritura, y nunca modifica archivos del juego ni `.ha6`/`.pat`.

## Flujo de trabajo 9 — Validar cada sprite de un bundle antes de importarlo

Skill: `validate-bundle` (reglas, códigos de problema y campos por sprite en
`skills/workflows/validate-bundle/SKILL.md` y [BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md)).

1. Ejecute `bundle_validate` (CLI `uni2-sprite bundle validate --project DIR --bundle PATH [--format F]
   [--accept-rgba] [--json]`) contra el proyecto de destino. Es de solo lectura (`writes_performed=false` /
   `writesPerformed=false`) e informa todos los problemas en lugar de detenerse en el primer fallo.
2. Revise los problemas de nivel de bundle (`archive_invalid`, `duplicate_entry`, `unexpected_entry`,
   `manifest_missing`, `manifest_invalid`, `character_mismatch`, `no_sprites`, `palette_*`) y luego cada entrada
   de `sprites[]`: dimensiones, tipo de color/profundidad, `outside_span_nonzero`, `semi_transparent_pixels`,
   colores RGBA sin correspondencia/ambiguos y muestras, `representable` y `changed_pixels`.
3. Corrija los sprites o el bundle de origen para cada problema `error` (los avisos `manifest_size_mismatch` y
   `manifest_hash_mismatch` no bloquean la importación); use las coordenadas y muestras de color informadas para
   ubicar píxeles fuera de los spans de alineación almacenados, colores que no son un índice exacto de la paleta
   destino o problemas de paleta (`palette_mismatch` contra una paleta declarada, `palette_inconsistent` entre
   sprites).
4. Ejecute `bundle_validate` de nuevo hasta `valid=true`, `error_count=0` e `invalid_sprite_count=0`, y luego siga
   el Flujo de trabajo 8 (`bundle_inspect` → `bundle_import --dry-run` → `bundle_import`).

**Precauciones:** la validación comprueba el bundle contra el `.cg` de un proyecto; nunca modifica archivos del
proyecto, bundle o juego, ejecuta la pre-pasada de paleta en solo lectura (informando `palette_mismatch` /
`palette_inconsistent` sin cambiar la paleta del proyecto) y no valida `.pat`/`.ha6` (los bundles no pueden
contenerlos). Aprobar la validación no es validación dentro del juego.

## Flujo de trabajo 10 — Exportar diagnósticos de paleta orientados a IA

Skill: `export-diagnostics` (salidas, modos de paleta y seguridad en [DIAGNOSTICS_EXPORT.md](DIAGNOSTICS_EXPORT.md)).

1. Elija un origen de solo lectura, exactamente uno entre `project_dir` o `package_dir`, y un nuevo `output_dir`
   fuera del origen y de los datos del juego.
2. Elija `palette_mode` (`original` predeterminado, `active`, `embedded` o `custom` con `palette_file`), `source`
   opcional (`working` / `original`, predeterminado `working`), `label`, `language` (`en`, `pt-BR`, `es`) y
   `create_zip` / `zip_path` opcionales.
3. Llame a `diagnostics_export` (CLI `uni2-sprite diagnostics export (--project DIR | --package DIR) --out DIR
   [--palette original|active|embedded|custom] [--palette-file FILE.pal] [--zip] [--force] [--json]`) o pulse
   **Diagnostics** para una variación válida en el menú **Sprite Variations** del add-on (exportación solo
   carpeta bajo `diagnostics/<Character>_<Variation>/` del add-on con la paleta original, generada en un hilo de
   trabajo en segundo plano sin bloquear el juego; el log/toast informa la finalización).
4. Revise `<label>_UsedIndices.png`, `<label>_DiagnosticSprites.png`, `<label>_IndexCounts.csv`, el
   `<label>_Diagnostic.pal` contado, `masks/index_NNN.png`, `layout.json`, `manifest.json` y `README.txt`. Use
   `used_index_list`, `mask_files` y `palette_description` / `palette_rows` para ver qué índices usa cada sprite
   y qué fila de paleta se visualiza.
5. Ejecute de nuevo con otro modo de paleta sin modificar el origen. Una salida existente no vacía se rechaza
   salvo que se confirme la sobrescritura (`overwrite=true` + `confirm_overwrite=true` en MCP, `--force` en CLI);
   escribir en el origen o en rutas `data/chrNNN` del juego nunca está permitido.

**Precauciones:** las exportaciones de diagnósticos contienen renders derivados de sprites e índices de paleta de
contenido del juego; manténgalas fuera del repositorio y no las redistribuya a ciegas. El clic en el menú del
add-on, el consumo de `diagnostics.request`, la exportación en segundo plano sin bloquear el juego y la carpeta de
salida `diagnostics/` siguen en investigación hasta su verificación manual en el juego real.

## Barreras de seguridad para cada flujo de trabajo

- Nunca escribir en la carpeta del juego, excepto en un destino `variation_install` confirmado por el usuario bajo `UNI2-IM/Palettes/`.
- La exportación de diagnósticos (`diagnostics_export` y el botón **Diagnostics** del add-on) lee el origen en
  solo lectura y escribe solo en la carpeta/zip de salida explícita fuera del origen y de los datos del juego;
  las salidas no vacías requieren sobrescritura más confirmación.
- El descubrimiento/importación del juego es de solo lectura para archivos del juego y rechaza carpetas de proyecto dentro de la raíz del juego, `data/chrNNN` o `UNI2-IM`.
- La exportación/importación de bundles rechaza rutas del juego/original; las salidas existentes y ediciones existentes requieren indicadores explícitos de overwrite + confirmación (`overwrite`/`allow_overwrite` + `confirm_overwrite`).
- Nunca solicitar ni exponer credenciales; los servidores no realizan llamadas de red.
- Informar los errores de las herramientas literalmente; no eludir una importación rechazada ni un fallo de validación.
- Mantener afirmaciones honestas: las pruebas automatizadas, las pruebas unitarias/de humo del add-on y la verificación PE no son validación dentro del juego.
