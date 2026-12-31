> Documento en español (es). La versión canónica en inglés está en [../CHANGELOG.md](../CHANGELOG.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Registro de cambios

Todos los cambios notables de **Uni2-ModSprites-Addon** (autor: **MrWest**). Vocabulario de estado: implementado
(validado por pruebas automatizadas salvo que se indique), experimental (requiere verificación manual/en el juego
real), planificado.

## 0.3.0 — 2026-12-31 (pre-lanzamiento)

### Intercambio de sprites solo en batalla mediante propietarios de paleta en sombra en memoria (implementado, verificación en el juego en investigación)

- El add-on ya no copia archivos `.cg` de variación en `UNI2-IM/Mods/data/`. En su lugar, en batalla desvía
  el wrapper de propietario de paleta del juego en el RVA `0xbf1b0` mediante la API de hooks del host de UNI2-IM. Cuando el propietario de la petición
  pertenece al slot de jugador 0/1 (resuelto mediante el array de personajes en `0xc65280`, stride `0xbc0`, tabla de paletas
  `+0x660`, propietario actual `table+4`, personaje del lado `+0x434`, cacheado por propietario y limpiado al cambiar de escena) y
  ese lado lleva una paleta generada lista, el add-on sustituye un **propietario de paleta en sombra** creado a partir del
  `.cg` de batalla del paquete validado en memoria con el cargador (`0xa90d0`) e inicializador (`0xa9aa0`) propios del juego,
  repitiendo la fila de paleta generada para las 16 filas de descriptor y verificando los campos de textura
  `+0x15048`/`+0x15054` mediante `readMemory` del host. El propietario de la petición y una clave de caché sintética (`>= 0x80000000`,
  asignada por variante/petición y conservada entre refrescos de variante) se sustituyen solo durante la duración de la
  llamada original y se restauran con `PaletteRequestSave`; los propietarios que no son de jugador, los lados desconocidos/espectadores y el
  lado online no local llaman al original sin cambios. Los fallos se capturan, registran e informan, con respaldo al
  propietario original.
- Los propietarios en sombra se crean previamente uno por frame durante la escena 15 (`kSceneRoomBattleStart`, la
  transición VS/carga) y se rearman después de cada creación, con creación diferida en el hook como respaldo. P1 y P2 usan
  slots de personaje y propietarios de paleta separados, de modo que cada lado puede llevar una variación distinta del mismo personaje.
  La selección, la selección de personaje, el lobby y las vistas previas del selector de paletas siempre renderizan los sprites originales; la
  modificación existe solo en batalla mientras la paleta generada está activa para ese lado. Las selecciones stock/ajenas
  conservan el archivo original.
- `state.json` sigue en formato 2: los registros de paletas generadas ahora llevan metadatos de batalla opcionales `battleTarget`,
  `battleSource`, `battleSha256`, `battleSize` y `active`; `files[]` solo enumera overrides heredados gestionados en `Mods/`
  pendientes de limpieza verificada por hash. `catalog.json` formato 2 marca una variación como `active` solo cuando el registro de estado está
  `active` y aún coincide con el hash de la paleta generada con metadatos de batalla válidos. `status.json` formato 1 gana
  `hooks.battleOwner`, `battle.calls`/`swapped`/`unmatched`, `battle.shadowOwners` y `battle.variants[]`
  (`label`, `characterId`, `characterNumber`, `preloaded`, `bytes`, `shadowOwner`, `error`). `menu.lua` muestra el
  hook `battleOwner`, contadores de batalla y estado de precarga/sombra/error por variante con redacción actualizada de batalla activa
  en en/pt-BR/es.
- Recursos opcionales derivados de selección de personaje/avatar: un proyecto creado con plantillas originales `csel`/`ava`
  (`--csel`/`--ava`, MCP `csel_path`/`ava_path`, inferidas del diseño de carpetas del juego) construye y valida
  `sprites/csel_chrNNN.cg` (`data/_csel/csel_chrNNN.cg`) y `sprites/ava_chrNNN.cg`
  (`grpdat/Network/new/avater/ava_chrNNN.cg`) aplicando las ediciones de batalla coincidentes por nombre de imagen y conservando
  las imágenes de plantilla sin correspondencia. Hasta tres recursos se validan con hashes/tamaños/destinos/metadatos de sprite; el
  add-on no materializa `csel`/`ava` (ni ningún `.cg`), así que la selección/lobby permanecen originales; el formato 1 heredado sigue
  siendo solo de batalla. Nueva prueba unitaria `variant_csel_ava_assets`.

### Hilo de trabajo en segundo plano y runtime del add-on sin bloqueos (implementado, verificación en el juego en investigación)

- Toda la E/S de archivos del add-on y el trabajo pesado de CPU se trasladaron a un único hilo de trabajo en segundo plano (`WorkerThreadProc`, iniciado
  en `UNI2_AddonInit` con `THREAD_PRIORITY_BELOW_NORMAL`, dirigido por eventos con una espera de 250 ms, despertado por hooks/cambios de escena):
  `apply.request`/`rescan.request`, lecturas INI (`Data/Palettes.ini`, `Config/Palettes.ini`,
  `Config/Mod.ini`), detección offline de cambios de slot en INI, cálculo de selección, `applyVariations`, precarga de archivo de batalla
  y verificación SHA-256, y escrituras de `status.json`. `OnFrame` en el hilo del juego solo drena mensajes de log/toast en cola
  y resultados de diagnósticos, publica un `LiveSnapshot` ligero (online, en partida, escena,
  lado local, personaje por lado y paleta llevada) bajo un lock, limpia la caché de propietarios y arma la pasada de precreación
  al cambiar de escena, y ejecuta la pasada de precreación de la escena 15. Las API de log/toast del host permanecen en el hilo del juego mediante una
  cola de mensajes.
- `UNI2_AddonInit` no realiza escaneo/hash pesados síncronos; `UNI2_AddonShutdown` detiene y espera a que termine el hilo de trabajo antes de
  desactivar los hooks, drena los mensajes, espera al hilo de diagnósticos y elimina los overrides heredados gestionados verificados por hash
  mientras se conservan los archivos/registros de paletas generadas. Las peticiones de diagnósticos las recoge el hilo de trabajo y se
  ejecutan en un hilo separado de baja prioridad (una exportación a la vez, unido al cierre).
- Versión actualizada a `0.3.0` en CMake, CLI, manifiesto del add-on (descripción de `src/addon/addon.ini` actualizada),
  scripts de empaquetado, índice de esquemas MCP y docs.

### Estado de verificación

- `./scripts/verify.sh` (build de Linux, `ctest` incl. suites de add-on/unidad/MCP/integración, `tools/check_repo.py`,
  `tools/validate_skills.py`) pasa; el add-on Win32 se compila de forma cruzada con MinGW i686 y pasa
  `tools/verify_addon.py` (PE32 i386, exporta `UNI2_AddonInit`/`UNI2_AddonShutdown`, importa solo
  `KERNEL32.dll`/`msvcrt.dll`). La carga en el juego real, la capacidad de respuesta del hilo de trabajo, el comportamiento de hooks, la
  creación/renderizado del propietario de paleta en sombra, el intercambio P1/P2 por lado, el renderizado original en selección/lobby, la supresión online y Diagnostics
  siguen **en investigación** pendientes de verificación manual. La build MSVC de Windows la realiza la CI.

## 0.2.0 — 2026-12-30 (pre-lanzamiento)

### Diseño `Packs/ModSprites`, paletas seleccionables generadas y hooks locales de selección de paleta (implementado)

- Los paquetes Tipo B instalados viven ahora en `UNI2-IM/Packs/ModSprites/<Character>/<Variation>/` (formato 2:
  `manifest.json` + `sprites/chrNNN.cg` + `palette.pal` opcional); `tools/assemble_mod.py`, `variation_install`, la
  acción de instalación del editor y las salidas MCP usan este diseño y rechazan archivos `.png` en `Packs/ModSprites`
  y `Palettes`. Las carpetas de nivel superior en `Packs/` siguen siendo paquetes de override de archivos de UNI2-IM
  (solo indexación de metadatos); el add-on nunca carga paquetes directamente desde `Packs/ModSprites`.
- Para cada paquete válido el add-on nativo genera una paleta contada seleccionable de UNI2-IM en
  `UNI2-IM/Palettes/<Character>/<Variation>.pal` (1176 bytes: cabecera `{0x0000ffff,1,0,1}`, una fila RGBA de 1024
  bytes, tráiler `UNI2IMPL` con nombre = carpeta de la variación). La fila proviene de la `palette.pal` del paquete
  cuando está presente; si no, de la paleta incrustada del `.cg` en `0x14` con índice 0 normalizado a stock
  `(0,140,74,255)` y alfa forzado opaco. Las paletas existentes idénticas se adoptan; las paletas gestionadas
  anteriormente se actualizan solo mientras su hash coincide con `state.json`; cualquier colisión con `.pal` no
  relacionada o modificada bloquea ese paquete y preserva el archivo. Las paletas generadas nunca se instalan en
  `Mods/data/chrNNN/chrNNN.pal`; los overrides `.pal` heredados gestionados en `Mods` del estado formato 1 se eliminan
  verificados por hash durante la migración.
- El estado del add-on pasa a formato 2 (`files` con `.cg` gestionados más `palettes` con registros de paletas
  generadas) y migra el estado formato 1. `catalog.json` formato 2 registra rutas de paquete/paleta, preparación,
  generación, bloqueo y problemas; `status.json` añade estado/contadores de hooks, selección local, variaciones
  activas, paletas generadas, colisiones de paleta y el último informe de aplicación.
- El menú Lua es ahora una ventana de solo lectura **Sprite Variations — Status** (`uni2_modsprites_status`) guiada
  por `catalog.json` (formato 2) y `status.json`, con toggle `Enabled`, **Refresh packages**, **Diagnostics** por
  variación, vista de hooks/selección/informe/colisiones y textos en en/pt-BR/es; escribe `Enabled`, `apply.request`,
  `rescan.request` y `diagnostics.request` (`Character/id|lang`).
- La selección local de paleta en el juego se enlaza con el `.cg` de la variación correspondiente: hooks inline sin
  solapamiento en `PaletteChoice::Apply`, `RememberFor` y `ForgetFor` capturan selecciones por jugador, con respaldo
  de sondeo de INI/worn. Solo una paleta generada lista seleccionada activa el `Mods/data/chrNNN/chrNNN.cg`
  correspondiente; las selecciones stock, ajenas, vacías o limpiadas eliminan el `.cg` gestionado. Instalar un paquete
  solo nunca lo activa; el ajuste heredado `Variation` se ignora (`variationSelector` permanece para
  herramientas/pruebas).
- Seguridad online: solo el lado local (0/1) puede activar un `.cg` online; lado desconocido/espectador no devuelve
  selección y no hay respaldo de INI online. Hooks en `BuildLocal` y `Publish` del lobby suprimen paletas generadas
  de paquetes salientes de paleta y publicaciones de avatar de lobby, manteniendo paletas/sprites estrictamente
  locales y los clientes sin modificar ven paletas/sprites stock. Desactivar el add-on elimina paletas generadas y
  overrides `.cg` gestionados (verificados por hash); el cierre elimina los overrides gestionados.
- Documentación (en, pt-BR, es), descripciones/esquemas/referencia de herramientas MCP, Skills, informes de validación
  de personajes, base de conocimiento, cadenas de instalación del editor y scripts auxiliares se actualizaron al
  nuevo diseño y flujo. Las pruebas unitarias cubren diseño del paquete, generación/adopción/colisión de paletas,
  migración y limpieza de estado heredado, catálogo/estado y el contrato de `menu.lua`. El comportamiento de los
  hooks, la captura de paleta en el juego, la supresión online y el botón Diagnostics dentro del juego real siguen en
  investigación hasta su verificación manual.

### Paquetes de variación Tipo B con manifiesto formato 2 (implementado)

- `uni2-sprite build` / MCP `variation_build` / el editor ahora emiten **manifiesto formato 2**: `manifest.json` +
  `sprites/chrNNN.cg` + `palette.pal` opcional, con `sprites[]` solo como metadatos (`{id, width, height}`). Esto
  elimina los cientos de PNG de vista previa (`sprites/NNNN.png`, ~600–620 archivos / ~3,7 MB por
  variación en las muestras heredadas instaladas) de `UNI2-IM/Palettes`, manteniendo las ediciones de sprites
  validadas en memoria mediante el round-trip de reconstrucción. El formato 2 rechaza archivos `.png`, campos
  desconocidos en sprites y archivos inesperados del paquete.
- El validador C++, el add-on nativo y las salidas de CLI/MCP aceptan el formato 2 y siguen siendo compatibles con
  paquetes heredados formato 1 (validados con el hash/decode/round-trip de píxeles de los PNG). Las salidas exponen
  `manifestFormat`/`manifest_format` y renombran los recuentos de PNG del paquete a `spriteCount`/`sprite_count`
  (los campos de PNG de bundle no cambian).
- `tools/assemble_mod.py` valida entradas formato 1 o 2, compila ambas a formato 2, rechaza cualquier `.png`
  en `UNI2-IM/Palettes/` y vuelve a validar el paquete compilado con el CLI cuando está disponible. Se actualizaron
  documentación, referencias MCP, Skills e informes de validación de personajes en inglés, pt-BR y es; se corrigieron
  afirmaciones obsoletas de que se aceptaban destinos `.pat` (solo se permite `data/chrNNN/chrNNN.cg`).
- El catálogo del add-on y la ventana **Sprite Variations** ahora muestran el `manifestFormat` de cada paquete
  (por ejemplo `manifiesto formato 2`), y los logs de aplicación al inicio incluyen el formato del manifiesto de
  las variaciones instaladas/actuales, para comprobar el formato activo dentro del juego y en los logs de UNI2-IM.

### Paquetes de scripts autónomos para Linux y Windows (implementado)

- `tools/assemble_scripts.py` empaqueta `scripts/linux/*.sh` o `scripts/windows/*.ps1` más los ejemplos Lua de solo lectura compartidos (`scripts/lua/{project-summary,palette-summary,list-edited}.lua`), README de la plataforma y LICENSE en archivos autónomos `Uni2-ModSprites-Addon-<version>-scripts-linux.zip` y `-scripts-windows.zip` (sin binarios ni archivos del juego). Los wrappers reenvían los argumentos al CLI (localizándolo mediante `UNI2_SPRITE`, `UNI2_APPIMAGE`, junto a los scripts o `PATH`; los wrappers Linux llaman al AppImage con `cli`) para importación de personaje, paleta info/set/reset, exportación/importación de bundle, exportación de diagnósticos, construcción/validación/instalación de variación, listado de paquetes y `lua run`; `tool-info` muestra la herramienta resuelta. La CI prueba sintaxis Bash y automatización contra un proyecto sintético y analiza/ejecuta los wrappers PowerShell en Windows; el flujo de release publica ambos zips como assets y las notas de release los enumeran. Docs README, BUILDING y scripts actualizadas en inglés, `pt-BR` y `es`.

### Modo oscuro del editor GTK 3 (implementado)

- El editor GTK 3 añade **Ver -> Modo oscuro** (traducido en inglés, `pt-BR` y `es`) y alterna la variante clara/oscura del Adwaita incluido en tiempo de ejecución mediante `GtkSettings` (`gtk-theme-name=Adwaita` + `gtk-application-prefer-dark-theme`). `UNI2_UI_THEME=dark|light` fuerza el tema inicial; el hook GTK del AppImage ahora usa oscuro de forma predeterminada cuando el escritorio no informa preferencia de esquema de colores, mientras que una preferencia explícita `prefer-light` sigue seleccionando claro. Las compilaciones locales conservan el tema GTK del sistema hasta alternar la opción. Verificado con capturas reales de ventana GTK para oscuro/claro locales, `Adwaita:dark`/`Adwaita:light` simulados en el AppImage y alternancia en vivo desde el menú; los controles Win32 no cambiaron.

### Despachador del AppImage para CLI, auditoría y MCP incluidos (implementado)

- `packaging/AppRun` (instalado por `packaging/build_appimage.sh`) mantiene el comportamiento predeterminado de abrir el editor GTK sin argumentos y añade despacho directo sin extraer: `cli` -> `uni2-sprite`, `audit` -> `uni2-sprite-audit`, `mcp` -> `uni2-mcp`, cualquier binario `uni2-*` por nombre y `--help` con el uso. La build hace una prueba rápida de `--help`, `cli version` y `mcp --list-tools` sobre el AppDir preparado antes de empaquetar. La documentación, las Skills y la base de conocimiento siguen incluidas en `usr/share/doc/uni2-modsprites-addon/`; `--appimage-extract` sigue exponiendo todo el AppDir y los clientes MCP pueden apuntar directamente al AppImage con `args: ["mcp"]`.

### Exportación de diagnósticos del add-on sin bloquear el juego (implementado, verificación en el juego en investigación)

- Pulsar **Diagnostics** en la ventana **Sprite Variations** ya no bloquea el bucle de frames del juego. El callback
  nativo `OnFrame` consume `diagnostics.request` con el nuevo helper `takeDiagnosticsRequest` (probado por unidad
  para recorte del selector, idioma predeterminado y eliminación de la petición) e inicia un hilo de trabajo Win32
  de baja prioridad (`CreateThread` + `THREAD_PRIORITY_BELOW_NORMAL`) que ejecuta `exportVariationDiagnostics` sin
  llamar a APIs del host. La finalización y los errores se publican bajo una sección crítica y los recoge `OnFrame`
  en el hilo del juego, que registra el resultado en el log y muestra los toasts de inicio/finalización/fallo. Solo
  se ejecuta una exportación a la vez (una petición recibida mientras está ocupado se consume y se ignora con un
  aviso), y `UNI2_AddonShutdown` espera y cierra el hilo antes de descargar la DLL. `Uni2ModSpritesAddon.dll` se
  recompiló y se instaló en vivo; la capacidad de respuesta dentro del juego sigue en verificación manual.
- La entrada genérica de diagnósticos de paleta anterior comparte esta ruta no bloqueante del add-on; su
  comportamiento de CLI/MCP no cambió.

### Bundles con conciencia de paleta y overrides de paleta del add-on (implementado, captura de paleta en el juego en investigación)

- Captura/validación/importación de paleta en bundles: un `palette/palette.pal` declarado es autoritativo; sin él,
  las diferencias consistentes en los índices usados entre las tablas PLTE de los PNG indexados y una paleta de
  proyecto stock se capturan (índice 0 e índices no usados ignorados); las diferencias conflictivas o en un
  proyecto no stock se rechazan como `palette_inconsistent` / `palette_mismatch`. RGBA se mapea exactamente contra
  la paleta destino (declarada, capturada o del proyecto). La importación aplica la paleta destino al final
  (`paletteApplied` / MCP `palette_applied`), normaliza los PNG editados a ella, hace rollback de ediciones y
  paleta si falla, mantiene el dry-run solo en memoria y cuenta cambios solo de paleta en `writes_performed`;
  `bundle_validate` ejecuta la misma pre-pasada en solo lectura e informa todos los problemas.
- Override `.pal` del add-on: `manifest.palette` se valida (ruta exactamente `palette.pal`, tamaño, SHA-256,
  análisis `.pal`); la paleta de un paquete seleccionado se sintetiza en un `.pal` contado de 130 filas (cabecera de
  16 bytes `{0x0000ffff,1,0,130}` + 130 filas idénticas con alfa 255, 133136 bytes) y se instala atómicamente en
  par con el `.cg` en `UNI2-IM/Mods/data/chrNNN/chrNNN.pal` (solo paleta de batalla; `_csel`/`_coloredit`
  intactas). Los destinos `.cg`/`.pal` gestionados se registran en `state.json`, las entradas del catálogo exponen
  `palette` / `paletteTarget`, los candidatos con destinos conflictivos se omiten, un `.cg` o `.pal` no gestionado
  bloquea el par (`skipped == 2`) y la eliminación de paleta gestionada registra `removed managed palette`. Esto
  corrige el síntoma de traje verde en el que la PLTE personalizada del PNG se renderizaba con el `.pal` stock.
  Prueba unitaria `addon_palette_override`.
- Los paquetes de variación Tipo B llevan la paleta del proyecto (`variation_build` `palette_override`), y
  docs/skills describen autoría, validación e instalación de paleta.

### Exportación genérica de diagnósticos de paleta orientada a IA (implementado, clic en el menú del add-on en investigación)

- Añadido `src/diagnostics/`, exportador de diagnósticos orientado a datos que funciona para los 28 personajes sin
  tablas por personaje: CLI `uni2-sprite diagnostics export (--project DIR | --package DIR) --out DIR [--source
  working|original] [--palette original|active|embedded|custom] [--palette-file FILE.pal] [--label NAME] [--lang
  en|pt-BR|es] [--zip] [--force] [--json]` y MCP `diagnostics_export` (dominio `bundles` ahora con 7 herramientas;
  51 herramientas en 11 dominios).
- Escribe `<label>_Diagnostic.pal` (paleta contada de 1176 bytes), `<label>_IndexCounts.csv`,
  `<label>_UsedIndices.png`, `<label>_DiagnosticSprites.png`, máscaras por índice `masks/index_NNN.png`,
  `layout.json`, `manifest.json`, `README.txt` localizado y zip opcional, con modos de paleta `original`,
  `active`, `embedded` y `custom`, campos estructurados en el resultado, origen de solo lectura y protecciones de
  sobrescritura. El botón **Diagnostics** del add-on escribe `diagnostics.request` (`<selector>|<language>`); el
  callback nativo consume la petición y ejecuta la exportación solo carpeta a
  `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/` con la paleta original en un hilo de
  trabajo en segundo plano (véase la entrada no bloqueante abajo). El análisis/exportación de `diagnostics.request`
  está probado por unidad (`addon_diagnostics_export`) y el botón del menú está cubierto por
  `addon_menu_lua_contract`.
- Añadida la Skill de flujo `export-diagnostics` (47 Skills, 8 flujos), hecho de conocimiento (80 hechos),
  `docs/DIAGNOSTICS_EXPORT.md` (+ pt-BR/es) y pruebas/esquemas de diagnósticos; `docs/MCP_TOOLS_REFERENCE.md` y
  comprobaciones del repositorio actualizados (51 herramientas MCP, 80 hechos, 47 Skills).

### Validación de solo lectura de bundle por sprite (implementado)

- Añadidos `uni2-sprite bundle validate --project DIR --bundle PATH [--format F] [--accept-rgba] [--json]` y MCP
  `bundle_validate` (dominio `bundles` ahora con 7 herramientas): validación de solo lectura
  (`writesPerformed` / `writes_performed = false`) contra el `.cg` del proyecto, que informa todos los problemas en
  una sola pasada en lugar de detenerse en el primer fallo, compartiendo `validateBundle` con la ruta de importación.
- Comprueba reglas de archivo del contenedor; `manifest.json` (`format`, `kind`, character id, lista de sprites no
  vacía; las discrepancias de tamaño/hash del archivo son avisos); declaración, presencia y análisis de
  `palette/palette.pal` opcional; y cada sprite del manifiesto (id editable, nombre `sprites/%04d.png`, dimensiones
  frente a proyecto y manifiesto, PNG indexado de 8 bits o RGBA exacto opcional, diagnósticos de alfa/colores sin
  correspondencia/ambiguos con muestras, píxeles dentro de los spans de alineación almacenados, prueba de escritura
  en el `.cg` sobre una copia, comparación con píxeles originales para `changed_pixels`).
- Los problemas llevan `code`, `severity` (`error`/`warning`), `scope`, `spriteId` (`-1` para nivel de bundle),
  `file` y `message`; los fallos estructurales retornan pronto solo para `archive_invalid`, `manifest_missing` y
  `manifest_invalid`. Los registros por sprite exponen todas las mediciones incluso cuando otra comprobación falló,
  y `valid` es verdadero solo cuando `errorCount == 0`. Los límites de RGBA aceptados en la importación y las
  entradas estrictas de bundle permanecen sin cambios.
- Añadida la Skill de flujo `validate-bundle` (47 Skills, 8 flujos) que documenta cada regla, código de problema,
  campo CLI/MCP por sprite y corrección, además de pruebas de unidad/integración/MCP `bundle_validation` y
  documentación (+ pt-BR/es). Las herramientas MCP crecieron a 51 en 11 dominios y la base de conocimiento a 80
  hechos.

### Importación del juego y bundles de sprites editables (implementado)

- Descubrimiento de solo lectura de la carpeta del juego (`game list` / MCP `game_list_characters`) en
  `<root>/chrNNN`, `<root>/data/chrNNN`, `UNI2-IM/Packs/*/data/chrNNN` y raíces directas `UNI2-IM`/`Packs`/`data`;
  solo se listan carpetas con `.cg` y se informa la disponibilidad opcional de `.pal`/`.pat`/`.ha6`.
- Importación directa de proyecto desde el juego (`game import` / MCP `game_import_character`) con reemplazo
  opcional de paleta, extracción por defecto y rechazo de proyectos dentro de la raíz del juego, `data/chrNNN` o
  `UNI2-IM`.
- Bundles de sprites editables (`bundle export|validate|inspect|import`, MCP
  `bundle_export|bundle_validate|bundle_inspect|bundle_import`): contenedores directorio, `.zip`, `.tar` y
  `.tar.gz`/`.tgz` con `manifest.json`, PNG indexados y `palette/palette.pal` opcional. Lectores en memoria
  acotados rechazan traversal/rutas absolutas, duplicados, symlinks, cifrado, compresión no soportada, ZIP64, CRCs
  inválidos y gzip malformado/multimiembro; la importación valida cada entrada y prueba los PNG con el escritor
  `.cg` antes de editar `edits/` de forma transaccional (con rollback), admite dry-run, avisos de hash del
  manifiesto, RGBA opcional, protecciones de sobrescritura y confirmación e inicialmente mantenía la paleta del proyecto sin
  cambios (la captura/aplicación de paleta se describe en la sección más reciente de arriba).
- Se añadieron `src/bundles/` (`sprite_bundles`), comandos CLI `game`/`bundle`, dominio MCP `bundles` (7
  herramientas; 51 herramientas en 11 dominios / 11 binarios de dominio), pruebas de unidad/integración/MCP y
  `docs/BUNDLE_TRANSFER.md` (+ pt-BR/es).
- La base de conocimiento creció a 80 hechos; la biblioteca de Skills creció a 47 Skills (nuevas skills de flujo
  `bundle-and-game-transfer` y `validate-bundle`, además de Skills de personaje/generales/flujos actualizadas);
  documentos, esquemas, notas MCP y comprobaciones del repositorio actualizados (51 herramientas, 11 dominios).

### Add-on híbrido de UNI2-IM y pipeline del Mod (implementado, experimental en tiempo de ejecución)

- Se reemplazó la integración anterior vía código fuente de UNI2-IM por un add-on híbrido en `src/addon/`
  (`addon.ini` + `menu.lua` + `Uni2ModSpritesAddon.dll`, `Id = uni2-modsprites-addon`, `Entry = menu.lua`,
  `Native = Uni2ModSpritesAddon.dll`, API de add-on v7 + API de UI Lua de UNI2-IM). No se usa ningún parche/hook de
  UNI2-IM.
- `Uni2ModSpritesAddon.dll` exporta `UNI2_AddonInit`/`UNI2_AddonShutdown`, escanea
  `UNI2-IM/Palettes/<Character>/<Variation>/`, valida manifiestos/hashes Type B, escribe `catalog.json` (incluidos
  candidatos inválidos y su problema) y materializa el `sprites/chrNNN.cg` seleccionado en
  `UNI2-IM/Mods/data/chrNNN/chrNNN.cg`. La configuración `Enabled` y `Variation` vive en
  `Addon.uni2-modsprites-addon`; `Variation` vacío se aplica automáticamente cuando existe exactamente un paquete
  válido para un personaje, `none` no aplica nada y selectores separados por coma/punto y coma/barra eligen entre
  varios paquetes. Los overrides gestionados se registran en `state.json`; solo se eliminan archivos gestionados
  previamente e inalterados, y los archivos no gestionados nunca se sobrescriben.
- `menu.lua` añade la ventana **Sprite Variations** a las tarjetas del launcher `F1 -> Mod` de UNI2-IM: lista de
  paquetes por personaje desde `catalog.json`, marcadores activos de `state.json`, botón **Usar** por variación,
  **Usar ninguna (original)** por personaje, **Automático** / **Ninguna** globales, activar/desactivar y
  **Actualizar paquetes**, localizado en inglés, portugués y español. Escribe `Enabled`/`Variation` mediante la API
  de configuración del host más `apply.request`/`rescan.request`; el callback nativo `OnFrame` consulta esas
  peticiones (~400 ms) y cambia selecciones en vivo sin reiniciar el juego.
- `tools/verify_addon.py` verifica estáticamente las exportaciones/importaciones de la DLL PE32. `tools/assemble_mod.py`,
  el objetivo CMake `uni2-mod`, `tools/build_mod.ps1`, `inbox/` y el job `Mod` de CI/release de GitHub Actions ahora
  preparan el add-on en `UNI2-IM/Addons/Uni2-ModSprites-Addon/` (incluido `menu.lua`) más paquetes validados en
  `UNI2-IM/Palettes/`; el zip del Mod ya no incluye binarios de UNI2-IM. La validación de paquetes de variación ahora
  acepta solo destinos `data/chrNNN/chrNNN.cg`.
- El descubrimiento del juego ya no escanea `UNI2-IM/Patches`; las fuentes son `data`, `pack:<name>` o `custom`.
- Añadida cobertura unitaria (`addon_apply_variation`: aplicación, idempotencia, desactivación/eliminación,
  protección de archivos no gestionados, comportamiento de selectores; `addon_catalog_and_none_selector`: escritura
  del catálogo, candidatos inválidos, selector `none` y peticiones del menú; `addon_menu_lua_contract`:
  ventana/botones/acciones con stub de host Lua), una prueba de humo en diseño desechable, comprobación de sintaxis Lua
  5.4 y un cross-build MinGW i686 verificado por `tools/verify_addon.py`. La carga en el host/juego real de UNI2-IM
  sigue pendiente.
- Ejecución de pruebas Linux registrada: 3177 comprobaciones unitarias (incluidas las tres suites del add-on y
  `bundle_validation`), 235 de integración y 1390 de MCP (4802 comprobaciones, 0 fallos).

## 0.1.0 — 2026-12-29 (estado inicial del repositorio público)

### Identidad y repositorio

- El proyecto, las cadenas de generador, los títulos de escritorio, la información del servidor MCP y la
  documentación se identifican como **Uni2-ModSprites-Addon**; los nombres de ejecutables siguen siendo
  `uni2-sprite`, `uni2-sprite-editor`, `uni2-sprite-audit` y `uni2-mcp*`.
- El inglés es el idioma predeterminado para código, documentación, interfaz y conocimiento. Se añadió
  documentación en portugués (`pt-BR`) y español (`es`) (`README.pt-BR.md`, `README.es.md`, `docs/pt-BR/`,
  `docs/es/`, documentos de personajes localizados); la interfaz de escritorio admite `UNI2_UI_LANG` (`en`
  predeterminado, `pt-BR`, `es`).
- Se añadieron `LICENSE` MIT (Copyright 2026 MrWest), `THIRD_PARTY_NOTICES.md`, `.gitignore`, `inbox/`.

### Núcleo, formatos, editor y CLI (implementado)

- Analizador/escritor `.cg` BMP Cutter3 con validación de rangos; analizador `.pal` stock y UNI2-IM + escritor
  personalizado; analizadores de solo lectura `.pat`/`.ha6`.
- Flujo de proyecto: crear, extraer (PNG indexado de 8 bits que conserva índices de paleta + metadatos), listar,
  exportar, comparar, importar (indexado o RGBA mapeado sin ambigüedad), revertir, validar, paleta set/reset/info.
- Reconstrucción con escrituras de píxeles in-place, validación con reanálisis, ida y vuelta idéntica byte a byte
  sin ediciones.
- Paquetes de variación Tipo B (`manifest.json`, `.cg` reconstruido, PNG editados, `palette.pal` opcional),
  validación, instalación/listado bajo `<UNI2-IM>/Palettes/`.
- Interfaces de escritorio GTK 3 (Linux) y Win32/GDI (Windows) que comparten `EditorModel` (interfaz predeterminada
  en inglés, traducciones con `UNI2_UI_LANG`).
- Auditoría headless del pipeline por personaje `uni2-sprite-audit`; 28/28 personajes pasan.
- Ejecución de pruebas Linux registrada: 1304 comprobaciones unitarias, 134 de integración y 958 de MCP.

### IA y automatización (implementado)

- Servidores MCP headless: `uni2-mcp` más 10 binarios por dominio, 44 herramientas en 10 dominios, JSON-RPC 2.0
  sobre stdio (framing por salto de línea y `Content-Length`), validación de esquemas de entrada/salida,
  resultados estructurados, registro de auditoría, protecciones de escritura.
- Automatización Lua 5.4 de solo lectura en sandbox (`app.*`, `log`, `fail`, límites, sin
  `os/io/package/debug/require/load`).
- Base de conocimiento compartida (`knowledge/index.json`, 76 hechos con clasificaciones y fuentes), documentos por
  personaje en `characters/` (7 documentos cada uno; en + pt-BR + es), biblioteca de Skills (`skills/general`,
  `skills/workflows`, `skills/characters`, `skills/palettes`), configs de cliente MCP (`docs/mcp/`).

### Integración UNI2-IM y compilación del Mod (inicial; reemplazada por el add-on nativo en Sin publicar)

- La integración inicial con UNI2-IM y el empaquetado del Mod se introdujeron; más tarde fueron reemplazados por el
  add-on nativo descrito en la sección Sin publicar, que elimina cualquier dependencia de una compilación modificada
  de UNI2-IM.
- Pipeline del Mod: `tools/assemble_mod.py`, objetivo CMake `uni2-mod`, `tools/build_mod.ps1`, flujo de validación
  de `inbox/`, `BUILD_INFO.json` con hashes de paquetes, salida en carpeta del Mod y zip.
- GitHub Actions: `ci.yml` (pruebas/comprobación/AppImage en Linux + build/pruebas MSVC en Windows) y `release.yml`
  (AppImage Linux, zip de `.exe` de Windows, zip del Mod, GitHub Release con `SHA256SUMS.txt` en etiquetas `v*`).

### Documentación (implementado)

- Se añadieron `EDITOR_GUIDE`, `PROJECT_FORMAT`, `BUILDING`, `CONTRIBUTING`, `SECURITY`, `ROADMAP`, `CHANGELOG`,
  `AI_INTEGRATION`, `MCP_ARCHITECTURE`, `MCP_INSTALLATION`, `SKILLS_GUIDE`, `AI_WORKFLOWS`, `AI_SECURITY`,
  `MOD_BUILDING`, `PALETTE_STUDIO`, más copias en pt-BR/es.

### Brechas conocidas / experimental

- La validación dentro del juego (carga del add-on nativo, pickup del override en `Mods/data`, renderizado,
  reproducción de animación, tiempos de recarga, conflicto P1/P2) está pendiente de prueba manual; lista de
  verificación en `docs/MOD_BUILDING.md`.
- El comportamiento en tiempo de ejecución de Windows (GUI, diálogos) no se ejerció en este entorno; CI ejecuta
  pruebas en Windows.
- La reescritura de `.pal` conservando bytes y el PAL Color Studio completo están **planificados** (solo existen
  primitivas).
- La decodificación Shift-JIS de `.ha6` y la semántica de `PPTP` son desconocidas.
- El conteo de herramientas MCP para paletas sigue siendo 4 herramientas de paleta de proyecto hasta que se
  implemente PAL Color Studio.

## Próximos pasos planificados

- PAL Color Studio (núcleo + CLI + MCP + UI + Skills + pruebas, vea `docs/PALETTE_STUDIO.md`).
- Ronda de validación en el juego real y resultados por personaje documentados dentro del juego.
- Ida y vuelta `.pal` conservando bytes y análisis de mapeo paleta/personaje.
