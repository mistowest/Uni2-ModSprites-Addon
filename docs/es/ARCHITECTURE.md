> Documento en español (es). La versión canónica en inglés está en [../ARCHITECTURE.md](../ARCHITECTURE.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Arquitectura

## Objetivos

1. Editar píxeles reales de sprites de los archivos `.cg` de UNI2 y reconstruir archivos `.cg` válidos sin tocar los datos de juego.
2. Compartir un único núcleo en C++ entre el editor de escritorio, la CLI, la herramienta de auditoría y los servidores MCP.
3. Mantener cada operación inspeccionable, reversible y segura por defecto (los originales se copian y se les calcula el hash; las escrituras van a
   carpetas de proyecto o a carpetas de paquetes confirmadas explícitamente).
4. Exponer las mismas capacidades a agentes de IA mediante herramientas MCP estructuradas y una base de conocimiento compartida.

## Capas

```
        +----------------+   +----------------+   +----------------+   +----------------+
        | GTK 3 editor   |   | Win32/GDI      |   | uni2-sprite    |   | uni2-mcp       |
        | (Linux)        |   | editor         |   | CLI + audit    |   | (+ 11 domains) |
        +-------+--------+   +-------+--------+   +-------+--------+   +-------+--------+
                |                    |                    |                    |
                +--------------------+---------+----------+--------------------+
                                                     v
                                          EditorModel / Project
                                                     |
          +------------------+--------------+--------+--------+------------------+
          v                  v              v                 v                  v
   sprite_formats     sprite_extraction  sprite_image   sprite_reconstruction  sprite_lua
   (.cg .pal .pat .ha6) (catalog, .ha6)   (PNG, preview)  (in-place rebuild)     (sandbox)
                                                     |
                                          sprite_integration (VariantPackage)
                                                     |
                                          sprite_bundles (bundles, game import)
                                                     |
                                          sprite_core (Fs, Sha256, Json)
```

Directorios:

| Directorio | Responsabilidad | Notas |
|---|---|---|
| `src/core` | utilidades de sistema de archivos, SHA-256, lector/escritor JSON, versión | sin dependencia de interfaz de usuario/plataforma |
| `src/formats` | `CgFile`, `PalFile`, `PatFile`, `Ha6File` | el escritor de `.cg` valida antes de cualquier escritura |
| `src/image` | envoltorios de lodepng: PNG indexado de 8 bits, PNG RGBA estricto, composición de vistas previas, escalado por vecino más cercano, lado a lado | |
| `src/extraction` | construye el catálogo de sprites/animaciones y estadísticas por personaje | enlaza sprites `.cg` con secuencias `.ha6` y capas `.pat` |
| `src/reconstruction` | `Reconstructor`: reconstruye un `.cg` a partir de las ediciones, valida, verifica el round-trip | |
| `src/project` | creación/apertura/guardado de proyectos, extracción, importación, reversión, vinculación de paletas, validación | API central del dominio |
| `src/integration` | construcción/validación/instalación/listado de paquetes de variación Tipo B | manifiesto + hashes + indicadores de seguridad; batalla `data/chrNNN/chrNNN.cg` más activos derivados opcionales `data/_csel/csel_chrNNN.cg` y `grpdat/Network/new/avater/ava_chrNNN.cg` |
| `src/addon` | add-on híbrido de UNI2-IM API v7: `addon.ini`, UI Lua `menu.lua`, `Uni2ModSpritesAddon.dll` nativa | escanea `UNI2-IM/Packs/ModSprites/`, escribe `catalog.json`/`status.json`, valida paquetes, genera archivos seleccionables `Palettes/<Character>/<Variation>.pal`, precarga archivos de batalla en un hilo de trabajo, intercambia el `.cg` de batalla correspondiente en memoria por lado mediante un propietario de paleta en sombra solo mientras su paleta generada está activa en batalla, y suprime el intercambio online de paleta/lobby; nunca escribe `.cg` en `Mods/` |
| `src/bundles` | exportación/inspección/importación de bundles PNG editables (`directory`, `.zip`, `.tar`, `.tar.gz`/`.tgz`), descubrimiento/importación de solo lectura de la carpeta del juego y captura/validación de paleta | análisis seguro de archivos comprimidos con límites de entradas/tamaño, hashes de manifiesto, ediciones transaccionales |
| `src/diagnostics` | exportación genérica de diagnósticos de índices de paleta orientada a IA para cualquier personaje (proyecto o paquete validado) | `.pal` de diagnóstico contado, gráficos, máscaras de 1 bit por índice, CSV, diseño/manifiesto/README |
| `src/editor` | `EditorModel` (estado de edición independiente de la interfaz) y dos frontends | GTK 3 (Linux), Win32/GDI (Windows) |
| `src/lua` | sandbox opcional de Lua 5.4 que expone vistas del proyecto de solo lectura | `UNI2_SPRITE_ENABLE_LUA` |
| `src/mcp` | servidor JSON-RPC 2.0 sobre stdio, validación de esquemas, registro de herramientas, 51 herramientas en 11 dominios, registro de auditoría | cada dominio puede ejecutarse como su propio ejecutable |
| `src/cli` | `uni2-sprite` y `uni2-sprite-audit` | códigos de salida 0/1/2 |

## Flujo de datos: edición y reconstrucción

1. **Crear proyecto** (`Project::create`): copia `chrNNN.cg/.pal/.pat/.ha6` en `original/`, registra los tamaños y el SHA-256 en
   `project.json`. Alternativamente, `game_import` descubre carpetas de personaje bajo una raíz del juego o árbol `UNI2-IM`
   (solo lectura, solo carpetas con `.cg`) y crea el mismo proyecto desde el candidato seleccionado.
2. **Extraer** (`catalog`): analiza `.cg` (imágenes, alineaciones, spans de píxeles), `.pat` (estadísticas), `.ha6` (secuencias,
   fotogramas, referencias a capas). Escribe `extracted/catalog.json`, un PNG indexado por cada sprite soportado y el JSON de metadatos.
3. **Editar**: modifica los píxeles en el PNG indexado (editor, `sprite_edit_pixels` o importación de PNG). Al importar, el núcleo comprueba
   las dimensiones, los índices y las restricciones de los spans usando `CgFile::writeImage` sobre una copia en memoria antes de registrar el PNG
   y `edits/edits.json`.
4. **Validar/reconstruir**: `Reconstructor` copia `original/chrNNN.cg`, reescribe solo los bytes de píxeles de las imágenes editadas
   dentro de sus spans, vuelve a analizar el resultado y compara cada imagen y cada campo de metadatos con el mapa de bits esperado.
   Sin ediciones, el resultado es idéntico byte a byte.
5. **Empaquetar** (`VariantPackage::build`): escribe el paquete de manifiesto formato 2
   `<outputRoot>/<CharacterFolder>/<VariantName>/` con `manifest.json` (hashes/tamaños de activos, metadatos de sprites editados
   `{id,width,height}`, información opcional de paleta e indicadores de seguridad), `sprites/chrNNN.cg` y `palette.pal` opcional. Cuando el proyecto se creó con plantillas originales opcionales `csel`/`ava` (`--csel`/`--ava`),
   las ediciones cuyos nombres de imagen coinciden también se derivan en `sprites/csel_chrNNN.cg` (`target
   data/_csel/csel_chrNNN.cg`) y `sprites/ava_chrNNN.cg` (`target grpdat/Network/new/avater/ava_chrNNN.cg`),
   dejando intactas las imágenes no coincidentes de la plantilla. `validate` vuelve a comprobar todos los hashes, rutas seguras, destinos,
   análisis de `.cg` y metadatos de sprites (el formato heredado 1 también verifica hash/decodificación/ida y vuelta de píxeles de los PNG; el formato heredado 1 es
   solo de batalla).
6. **Integrar** (opcional): instalar en una raíz de UNI2-IM (`install`) copia el manifiesto, los activos del paquete y
   el `palette.pal` opcional en `Packs/ModSprites/<Character>/<Variant>/` (`tools/assemble_mod.py` compila entradas heredadas
   formato 1 a formato 2, rechaza archivos PNG en `Packs/ModSprites` y `Palettes`, y nunca sobrescribe
   archivos `.pal` no relacionados). El add-on híbrido (`src/addon/`, `menu.lua` + `Uni2ModSpritesAddon.dll`, API de add-on v7
   + API de UI Lua) escanea paquetes válidos, escribe `catalog.json`/`status.json` y genera una
   `Palettes/<Character>/<Variant>.pal` seleccionable por paquete válido (a partir del `palette.pal` del paquete, si no de la paleta incrustada
   del `.cg`; paleta contada UNI2-IM de 1176 bytes; las colisiones preservan archivos no relacionados). La selección de paleta se
   captura mediante hooks en `PaletteChoice::Apply`/`RememberFor`/`ForgetFor` más `ColourSlotMemory::Remember` y un
   respaldo de sondeo de INI/worn; los hooks de `BuildLocal`/lobby suprimen las paletas generadas del intercambio online. Un hilo
   de trabajo en segundo plano se encarga del escaneo, la validación, las lecturas de INI, la generación de paletas, las escrituras de estado/catálogo y la precarga de archivos de batalla/
   comprobaciones SHA-256; `OnFrame` solo publica una instantánea ligera del juego, vacía los mensajes de log/toast en cola
   y las solicitudes de diagnósticos, y precrea propietarios de paleta en sombra en la escena 15 (`kSceneRoomBattleStart`) antes de una
   batalla. Durante la batalla, la función del propietario de paleta del juego en RVA `0xbf1b0` se desvía: cuando el propietario solicitado
   pertenece al slot de jugador 0/1 y ese lado lleva una paleta generada lista, el add-on sustituye un propietario en sombra
   (construido en memoria a partir del `.cg` de batalla del paquete mediante el cargador propio del juego `0xa90d0` e inicializador `0xa9aa0`,
   nunca escrito en disco) y una clave de caché sintética (`>= 0x80000000` por variante/solicitud) solo para esa llamada,
   restaurando los campos de la solicitud después. Las selecciones stock/ajenas/vacías, los propietarios que no son de jugador y los lados online no locales
   conservan el propietario original. Nunca se escribe `.cg` en `UNI2-IM/Mods/`; `Mods/` solo recibe limpieza verificada por hash de
   overrides heredados gestionados registrados en `state.json`, donde los registros de paletas generadas ahora llevan
   metadatos `battleTarget`/`battleSource`/`battleSha256`/`battleSize`/`active`. Las vistas previas de selección, selección de personaje y
   lobby permanecen siempre en los sprites originales; la modificación solo existe en batalla y solo para el lado
   cuya paleta generada está activa (así P1 y P2 pueden vestir variaciones diferentes del mismo personaje). El menú Lua
   (`F1 -> Mod -> Sprite Variations — Status`) es una vista de estado/diagnósticos de solo lectura que escribe `Enabled`,
   `apply.request` / `rescan.request` / `diagnostics.request`; las exportaciones de diagnósticos se ejecutan en un hilo de trabajo en segundo plano de baja prioridad
   (una a la vez, unido en el apagado, finalización registrada en log/toast desde `OnFrame`).

## Flujo de datos: bundles editables

`bundle export` escribe `manifest.json` (identidad del personaje, ids/nombres/dimensiones de sprites, tamaños y hashes SHA-256 de los PNG, metadatos opcionales de paleta), PNG indexados `sprites/NNNN.png` y `palette/palette.pal` opcional como directorio, ZIP, TAR ustar o TAR gzip de un miembro. `bundle inspect` es de solo lectura y valida el contenedor, el manifiesto y la estructura de PNG/paleta, informando discrepancias de hash del manifiesto para PNG editados externamente. `bundle import` valida cada entrada y prueba cada PNG mediante `CgFile::writeImage` antes de tocar `edits/`, compara el id de personaje del manifiesto con el del proyecto, omite sprites sin cambios, revierte sprites iguales al original y escribe transaccionalmente las ediciones cambiadas (con rollback si falla). Las ediciones guardadas existentes que cambiarían requieren sobrescritura explícita más indicadores de confirmación. La resolución de paleta se ejecuta antes del mapeo GPU/RGBA: un `palette/palette.pal` declarado es autoritativo; en caso contrario, las diferencias en índices usados en las tablas PLTE de los PNG indexados se capturan cuando el proyecto es stock y deben coincidir entre sprites; una paleta declarada o capturada cambia la paleta del proyecto (`paletteApplied` / `palette_applied`), mientras que las discrepancias se rechazan (`palette_mismatch`, `palette_inconsistent`). La exportación de diagnósticos lee sprites del proyecto/paquete en solo lectura y escribe solo fuera del origen.

## Flujo de datos: MCP

`uni2-mcp` (o un binario de dominio) lee JSON delimitado por saltos de línea o JSON-RPC 2.0 enmarcado con `Content-Length` desde stdin. Un `ToolRegistry` contiene `ToolSpec`s con esquemas JSON de entrada y salida. `tools/call` valida los argumentos contra el esquema de entrada, ejecuta el manejador (las mismas funciones del núcleo que la CLI), valida el resultado contra el esquema de salida y devuelve `content` (resumen de texto + JSON cuando es pequeño, además de `image/png` para `sprite_render`) y `structuredContent`. Los fallos de las herramientas devuelven `isError: true`; los errores de protocolo usan los códigos de error estándar de JSON-RPC (`-32700`, `-32600`, `-32601`, `-32602`). Las llamadas se añaden a un registro de auditoría JSONL a menos que esté desactivado.

## Límites de seguridad

- La carpeta del juego nunca es un destino de escritura del núcleo. Los escritores aceptan rutas explícitas de proyecto/salida; las protecciones rechazan rutas bajo `data/chrNNN` u `original/` para salidas `.cg` reconstruidas, y salidas `.ha6`/`.pat` en cualquier ubicación. Los proyectos de importación del juego se rechazan dentro de la raíz del juego, `data/chrNNN` o `UNI2-IM`; la exportación/importación de bundles rechaza rutas del juego y `original/`.
- Los archivos de bundle se analizan en memoria con límites de entradas/tamaño y rechazan traversal, rutas absolutas/con unidad, duplicados, symlinks, cifrado, compresión no compatible, ZIP64, CRCs incorrectos y gzip malformado/multimiembro.
- `variation_install` y `variation_restore_backup` requieren `confirm=true`; instalar sobre archivos existentes requiere `overwrite=true` y crea una copia de seguridad en el directorio de estado.
- Las escrituras `.cg` se limitan a `typeId == 0` de 8bpp, spans inline, `copyFlag == 0`, sin solapamientos ni fuera de límites; en caso contrario, el archivo se informa como no compatible y nunca se escribe.
- El add-on instala hooks en proceso solo en direcciones verificadas por firma/prólogo y solo en `dinput8.dll` (UNI2-IM) más el hook del propietario de paleta de batalla creado por el host en `0xbf1b0`; los fallos de hooks se informan en `status.json` y nunca derriban al host. Escribe solo sus propios archivos generados `Palettes/<Character>/<Variation>.pal`, `state.json`/`catalog.json`/`status.json`, archivos de solicitud y `diagnostics/`, además de la eliminación verificada por hash de overrides heredados `Mods/` que registró antes; los archivos no gestionados nunca se sobrescriben ni eliminan.
- El sandbox de Lua es de solo lectura y está limitado en recursos.

## Puntos de extensión

- Nuevas codificaciones de imagen: amplíe `CgFile` solo después de documentar las garantías; las imágenes no soportadas se catalogan.
- Se espera que los nuevos flujos de trabajo de paletas (PAL Color Studio) vivan en un módulo dedicado del núcleo que comparta `PalFile` y las capas de proyecto/paquete; consulte `ROADMAP.md`.
- Nuevas herramientas MCP: añada un `ToolSpec` + manejador en `src/mcp/src/*Tools.cpp`, añada pruebas en `tests/integration/mcp_tests.cpp`, regenere `mcp/schemas/` y `docs/MCP_TOOLS_REFERENCE.md`.
