> Documento en español (es). La versión canónica en inglés está en [../SECURITY.md](../SECURITY.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Modelo de Seguridad y Protección

La herramienta edita archivos reales dentro de carpetas adyacentes al juego. La seguridad se aplica en el núcleo, la CLI, los servidores
MCP y el ensamblaje del Mod, no solo por la disciplina del usuario.

## Invariantes de seguridad

1. **Los archivos de origen son de solo lectura.** `project create` copia los originales en el proyecto y registra hashes
   SHA-256; la carpeta de origen nunca es un destino de escritura. La carga del proyecto y `validate` vuelven a calcular los hashes de `original/` y
   fallan ante manipulación.
2. **La carpeta del juego nunca es un destino de escritura del núcleo.** El núcleo se niega a escribir salidas `.cg` reconstruidas en
   rutas `data/chrNNN`, carpetas `original/`, archivos `.ha6` o `.pat`. Solo se escriben rutas de paquete explícitas y validadas,
   rutas de proyecto o destinos de instalación.
3. **Los paquetes de variación están en lista blanca.** Los paquetes formato 2 pueden contener solo
   `manifest.json`, `palette.pal` opcional y assets `sprites/`; se rechaza cualquier `.png` o archivo extra. Los
   paquetes heredados formato 1 pueden contener además solo los `sprites/*.png` editados declarados por el manifiesto. Los
   objetivos permitidos son `data/chrNNN/chrNNN.cg` (obligatorio, primer asset), `data/_csel/csel_chrNNN.cg` y
   `grpdat/Network/new/avater/ava_chrNNN.cg` (opcionales, como máximo un asset por tipo); se rechazan `.pat`, `.ha6` y
   cualquier otro objetivo. Los flags de seguridad deben declarar `gameplayDataModified=false`, `ha6Modified=false`, `scriptFilesModified=false`,
   `allowedTargetsOnly=true`. Las rutas relativas se comprueban en busca de path traversal/rutas absolutas/nombres reservados de Windows;
   los tamaños y los hashes SHA-256 se verifican de nuevo antes de usar un archivo; el `.cg` reconstruido se vuelve a analizar y
   los IDs/dimensiones de sprites del formato 2 deben coincidir con sus slots de imagen. El formato heredado 1 también verifica
   hash/decode y round-trip de píxeles de cada PNG declarado. Una paleta opcional del manifiesto debe ser exactamente
   `palette.pal`, coincidir con su tamaño/SHA-256 declarados y analizarse como `.pal`.
4. **Guardas de escritura en MCP.** `reconstruct_build` se niega ante rutas de salida `original/`, `data/chrNNN` y `.ha6`/`.pat`,
   exige sobrescritura explícita y confirmación. `variation_install` y `variation_restore_backup` exigen
   `confirm=true` y solo operan bajo `<UNI2-IM>/Packs/ModSprites/`; la sobrescritura crea primero una copia de seguridad en
   `<stateDir>/backups/<timestamp>/<Character>/<Name>`. `variation_restore_backup` restaura solo esas
   copias de seguridad. `game_import_character` crea un proyecto nuevo/vacío fuera de la raíz del juego y nunca escribe
   archivos del juego; `bundle_validate` comprueba archivos, manifiestos, paletas y cada sprite en modo solo lectura
   (`writes_performed=false`); `bundle_export`/`bundle_import` rechazan rutas del juego y `original/`, validan entradas de
   archivo y PNG antes de escribir, admiten vista previa dry-run y exigen indicadores explícitos de sobrescritura más
   confirmación antes de reemplazar salidas de bundle o ediciones guardadas existentes; la importación aplica un
   `palette/palette.pal` declarado o una paleta consistente capturada de los PNG indexados en los índices usados (con
   rollback si falla la escritura de la paleta) y rechaza discrepancias como `palette_mismatch` /
   `palette_inconsistent`. `diagnostics_export` lee un proyecto o paquete validado en modo solo lectura y escribe
   archivos solo en su carpeta/zip de salida explícita fuera del origen y de rutas `data/chrNNN` del juego, y rechaza
   sobrescribir una salida no vacía sin confirmación. Los lectores de bundle aplican límites de entradas/tamaño y
   rechazan traversal, duplicados, symlinks, cifrado, compresión no soportada, ZIP64, CRCs inválidos y gzip
   malformado/multimiembro.
5. **Sin herramienta de shell, sin ejecución de código arbitrario en MCP.** La sandbox de automatización Lua elimina `os`, `io`,
   `package`, `debug`, `require`, `load`, `dofile`, etc.; aplica un límite de memoria y un presupuesto de instrucciones; es
   de solo lectura (sin escrituras, sin lanzamiento de procesos, sin red). Los errores de tiempo de ejecución/sandbox se convierten en resultados estructurados, no en
   fallos.
6. **Sin parcheo en disco de UNI2-IM ni inyector externo.** La cadena de herramientas produce archivos (variantes
   `.cg` y paletas `.pal`) y un add-on híbrido de UNI2-IM compilado desde `src/addon/` contra la API pública de
   add-on v7 y la API de UI Lua (`addon.ini`, `menu.lua`, `Uni2ModSpritesAddon.dll`), cargado por el propio host de
   add-ons de UNI2-IM. Nunca modifica binarios de UNI2-IM en disco ni lanza un inyector externo. En tiempo de
   ejecución la DLL nativa instala hooks inline en el proceso verificados por firma en la ruta de selección
   de paleta (`PaletteChoice::Apply`, `RememberFor`, `ForgetFor`, `ColourSlotMemory::Remember`) y en las rutas de publicación online de
   paleta/lobby (`BuildLocal`, `Publish` del lobby), además del hook instanciado del host en el wrapper del propietario de paleta de batalla del juego
   (RVA `0xbf1b0`), con respaldo de sondeo de INI/worn; los fallos de hook se informan (incluidos `hooks.battleOwner` y
   `battle.variants[].error` en `status.json`) y nunca derriban al host. Su único hilo de trabajo en segundo plano
   (orientado a eventos, prioridad inferior a la normal, unido al cierre) escanea y valida `UNI2-IM/Packs/ModSprites/`,
   escribe `catalog.json`/`state.json`/`status.json`, genera archivos seleccionables
   `UNI2-IM/Palettes/<Character>/<Variation>.pal` a partir de paletas de paquetes validadas o del respaldo incrustado del `.cg` (formato contado de 1176 bytes; los
   archivos idénticos se adoptan, las colisiones con `.pal` no relacionadas/modificadas bloquean ese paquete y se
   preservan), y precarga/verifica con SHA-256 los archivos de batalla seleccionados. Nunca escribe archivos `.cg`/`.pal`
   bajo `Mods/` ni materializa assets `csel`/`ava`; en batalla intercambia el propietario de paleta en memoria
   (propietario en sombra creado mediante el cargador `0xa90d0` e inicializador `0xa9aa0` propios del juego a partir del archivo de paquete validado, con la clave de caché sintética restaurada tras la llamada)
   solo para la ranura de jugador 0/1 mientras ese lado lleva una paleta generada lista. Nunca escribe paletas
   `_csel`/`_coloredit`, conserva los registros de paletas generadas más los metadatos de batalla en `state.json` formato 2,
   elimina solo los overrides heredados gestionados de `Mods/` verificados por hash durante la migración/aplicación/cierre, y nunca sobrescribe ni elimina archivos no gestionados preexistentes. Seguridad online: solo el
   lado local (0/1) puede activar una variación; las paletas generadas se suprimen de los paquetes salientes de paleta y
   las publicaciones de avatar de lobby, así que paletas/sprites permanecen locales.
   También consume `diagnostics.request` y escribe diagnósticos solo bajo su propia carpeta `diagnostics/`,
   generándolos en un hilo separado de baja prioridad (sin callbacks del host desde hilos de trabajo; una
   exportación a la vez). El script Lua solo lee `catalog.json`/`status.json` y el estado de selección local,
   escribe el ajuste `Enabled` del add-on mediante la API del host y crea archivos de señal
   `apply.request`/`rescan.request`/`diagnostics.request`; no escribe archivos `.cg`/`.pal` ni ejecuta comandos
   externos.

## Qué todavía puede fallar

- **Paquetes maliciosos**: cualquiera puede construir un `.cg` con estructura válida pero arte indeseado, o un
  `palette.pal` personalizado que cambie los colores del personaje. Instale solo paquetes en los que confíe.
- **Exportaciones de diagnósticos**: las carpetas/zips de diagnósticos contienen renders derivados de sprites e
  índices de paleta de contenido del juego. Manténgalos fuera del repositorio y compártalos deliberadamente.
- **Binarios de add-on de terceros**: las releases del Mod incluyen `Uni2ModSpritesAddon.dll` y `menu.lua` desde
  `src/addon/`; verifique `SHA256SUMS.txt` de la release. No use DLL/scripts de fuentes desconocidas. UNI2-IM en sí
  no se incluye.
- **Permisos de archivos locales**: la CLI/el editor escriben donde usted apunte `--out`/`--project`. Use carpetas de salida dedicadas
  y mantenga copias de seguridad de la carpeta `UNI2-IM/` del juego antes de instalar cualquier cosa.
- **Deriva de la API de add-on**: el add-on apunta a la API de add-on v7 de UNI2-IM. Si UNI2-IM cambia o rechaza la
  versión de la API, el host omite el add-on; revise el log de UNI2-IM tras actualizar UNI2-IM.

## Secretos, privacidad y manejo de datos

- La herramienta no tiene código de red, telemetría ni cuentas.
- Los registros de auditoría de MCP almacenan el nombre de la herramienta, la marca de tiempo, el indicador de éxito y un resumen de argumentos; `script_text` se redacta
  (longitud + SHA-256). Los registros viven bajo `$UNI2_SPRITE_STATE_DIR` (predeterminado `~/.local/state/Uni2-ModSprites-Addon` en
  Linux, `%LOCALAPPDATA%/Uni2-ModSprites-Addon` en Windows) o `$UNI2_MCP_AUDIT_LOG`. Deshabilítelo con `--no-audit`
  o `--audit-log ""`.
- Nunca coloque credenciales o claves de API en archivos de proyecto, configuraciones MCP confirmadas aquí o prompts.

## Informar de una vulnerabilidad

Contacte con el mantenedor **MrWest** en privado. Incluya pasos de reproducción y archivos afectados; no adjunte
binarios del juego.

## Higiene del repositorio

`.gitignore` excluye archivos del juego, compilaciones, binarios, paquetes y contenido de inbox. CI ejecuta `tools/check_repo.py`
que rechaza archivos `.cg/.pat/.ha6/.pal` del juego, binarios, archivos grandes y cargas útiles de paquetes inesperadas en el
repositorio. Los artefactos de release se compilan con GitHub Actions desde el código fuente; no se sube ningún activo del juego.
