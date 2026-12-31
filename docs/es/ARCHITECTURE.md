> Documento en español (es). La versión canónica en inglés está en [../ARCHITECTURE.md](../ARCHITECTURE.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Arquitectura

## Objetivos

1. Editar píxeles reales de sprites de los archivos `.cg` de UNI2 y reconstruir archivos `.cg` válidos sin tocar los datos de juego.
2. Compartir un único núcleo en C++ entre el editor de escritorio, la CLI, la herramienta de auditoría y los servidores MCP.
3. Mantener cada operación inspeccionable, reversible y segura por defecto (los originales se copian y se les calcula el hash; las escrituras van a carpetas de proyecto o a carpetas de paquetes confirmadas explícitamente).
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
| `src/integration` | construcción/validación/instalación/listado de paquetes de variación Tipo B | manifiesto + hashes + indicadores de seguridad |
| `src/addon` | add-on híbrido de UNI2-IM API v7: `addon.ini`, menú Lua `menu.lua`, `Uni2ModSpritesAddon.dll` nativa | escanea `UNI2-IM/Packs/ModSprites/`, escribe `catalog.json`/`status.json`, valida paquetes, genera paletas seleccionables `Palettes/<Character>/<Variation>.pal`, enlaza la elección local de paleta con el `chrNNN.cg` correspondiente en `UNI2-IM/Mods/data/` con seguimiento de archivos gestionados y supresión online de paleta/lobby |
| `src/bundles` | exportación/inspección/importación de bundles PNG editables (`directory`, `.zip`, `.tar`, `.tar.gz`/`.tgz`), descubrimiento/importación de solo lectura de la carpeta del juego y captura/validación de paleta | lectura segura de archivos con límites de entradas/tamaño, hashes del manifiesto, ediciones transaccionales |
| `src/diagnostics` | exportación genérica de diagnósticos de índices de paleta orientada a IA para cualquier personaje (proyecto o paquete validado) | `.pal` de diagnóstico contado, gráficos, máscaras 1-bit por índice, CSV, diseño/manifiesto/README |
| `src/editor` | `EditorModel` (estado de edición independiente de la interfaz) y dos interfaces de escritorio | GTK 3 (Linux), Win32/GDI (Windows) |
| `src/lua` | sandbox opcional de Lua 5.4 que expone vistas del proyecto de solo lectura | `UNI2_SPRITE_ENABLE_LUA` |
| `src/mcp` | servidor JSON-RPC 2.0 sobre stdio, validación de esquemas, registro de herramientas, 51 herramientas en 11 dominios, registro de auditoría | cada dominio puede ejecutarse como su propio ejecutable |
| `src/cli` | `uni2-sprite` y `uni2-sprite-audit` | códigos de salida 0/1/2 |

## Flujo de datos: edición y reconstrucción

1. **Crear proyecto** (`Project::create`): copia `chrNNN.cg/.pal/.pat/.ha6` en `original/` y registra los tamaños y el SHA-256 en `project.json`. Alternativamente, `game_import` descubre carpetas de personaje bajo una raíz del juego o árbol `UNI2-IM` (solo lectura, solo carpetas con `.cg`) y crea el mismo proyecto desde el candidato seleccionado.
2. **Extraer** (`catalog`): analiza `.cg` (imágenes, alineaciones, spans de píxeles), `.pat` (estadísticas) y `.ha6` (secuencias, fotogramas, referencias a capas). Escribe `extracted/catalog.json`, un PNG indexado por cada sprite soportado y el JSON de metadatos.
3. **Editar**: modifica los píxeles en el PNG indexado (editor, `sprite_edit_pixels` o importación de PNG). Al importar, el núcleo comprueba las dimensiones, los índices y las restricciones de los spans mediante `CgFile::writeImage` sobre una copia en memoria antes de registrar el PNG y `edits/edits.json`.
4. **Validar/reconstruir**: `Reconstructor` copia `original/chrNNN.cg`, reescribe solo los bytes de píxeles de las imágenes editadas dentro de sus spans, vuelve a analizar el resultado y compara cada imagen y cada campo de metadatos con el mapa de bits esperado. Si no hay ediciones, el resultado es idéntico byte a byte.
5. **Empaquetar** (`VariantPackage::build`): escribe el paquete formato 2 en `<outputRoot>/<CharacterFolder>/<VariantName>/` con `manifest.json` (hash/tamaño del `.cg`, metadatos de sprites editados `{id,width,height}`, información opcional de paleta e indicadores de seguridad), `sprites/chrNNN.cg` y `palette.pal` opcional; `validate` vuelve a comprobar todos los hashes, las rutas seguras, los destinos, el análisis del `.cg` y los metadatos de sprites (el formato heredado 1 también verifica hash/decode/round-trip de píxeles de los PNG).
6. **Integrar** (opcional): la instalación en una raíz de UNI2-IM (`install`) copia `manifest.json`, el `.cg` del paquete y el `palette.pal` opcional en `Packs/ModSprites/<Character>/<Variant>/` (`tools/assemble_mod.py` compila entradas heredadas formato 1 a formato 2, rechaza archivos PNG en `Packs/ModSprites` y `Palettes` y nunca sobrescribe `.pal` no relacionadas). El add-on híbrido (`src/addon/`, `menu.lua` + `Uni2ModSpritesAddon.dll`, API de add-on v7 + API de UI Lua) escanea paquetes válidos, escribe `catalog.json`/`status.json` y genera una `Palettes/<Character>/<Variant>.pal` seleccionable por paquete válido (de la `palette.pal` del paquete, si no de la paleta incrustada del `.cg`; paleta contada UNI2-IM de 1176 bytes; las colisiones preservan archivos no relacionados). Hooks en `PaletteChoice::Apply`/`RememberFor`/`ForgetFor` (más sondeo de INI/worn) enlazan la selección local de paleta en el juego con el `sprites/chrNNN.cg` correspondiente copiado a `Mods/data/chrNNN/chrNNN.cg`, donde la capa de overrides de archivos ya existente de UNI2-IM lo carga; selecciones stock/ajenas/vacías eliminan el `.cg` gestionado. Hooks en `BuildLocal`/lobby suprimen paletas generadas del intercambio online de paleta/lobby y solo el lado local puede activar un `.cg` online. El menú Lua (`F1 -> Mod -> Sprite Variations — Status`) es una vista de estado/diagnósticos que escribe `Enabled`, `apply.request` / `rescan.request` / `diagnostics.request`; el callback nativo `OnFrame` los aplica en vivo sin reiniciar y despacha exportaciones de diagnósticos para variaciones válidas a un hilo de trabajo en segundo plano de baja prioridad (la finalización se registra en log/toast desde `OnFrame`, una exportación a la vez). Overrides gestionados y registros de paletas generadas se guardan en `state.json` formato 2 (el estado formato 1 migra con limpieza verificada por hash de `.cg`/`.pal` heredados en `Mods`); los archivos `.cg`/`.pal` no gestionados nunca se sobrescriben.

## Flujo de datos: bundles editables

`bundle export` escribe `manifest.json` (identidad del personaje, ids/nombres/dimensiones de sprites, tamaños y hashes SHA-256 de los PNG, metadatos de la paleta opcional), `sprites/NNNN.png` indexados y `palette/palette.pal` opcional como directorio, ZIP, TAR ustar o TAR gzip de miembro único. `bundle inspect` es de solo lectura y valida contenedor, manifiesto y estructura de PNG/paleta, informando discrepancias de hash del manifiesto para PNG editados externamente. `bundle import` valida cada entrada y prueba cada PNG con `CgFile::writeImage` antes de tocar `edits/`, compara el character id del manifiesto con el del proyecto, omite sprites sin cambios, revierte sprites iguales al original y escribe ediciones cambiadas de forma transaccional (con rollback si falla). Las ediciones guardadas existentes que cambiarían requieren indicadores explícitos de sobrescritura más confirmación. La resolución de paleta ocurre antes del mapeo RGBA: un `palette/palette.pal` declarado es autoritativo; si no, las diferencias en índices usados en las tablas PLTE de los PNG indexados se capturan cuando el proyecto es stock y deben coincidir entre los sprites; una paleta declarada o capturada cambia la paleta del proyecto (`paletteApplied` / `palette_applied`), mientras que las discrepancias se rechazan (`palette_mismatch`, `palette_inconsistent`). La exportación de diagnósticos lee sprites del proyecto/paquete en solo lectura y escribe solo fuera del origen.

## Flujo de datos: MCP

`uni2-mcp` (o un binario de dominio) lee JSON delimitado por saltos de línea o JSON-RPC 2.0 enmarcado con `Content-Length` desde stdin. Un `ToolRegistry` contiene `ToolSpec`s con esquemas JSON de entrada y salida. `tools/call` valida los argumentos contra el esquema de entrada, ejecuta el manejador (las mismas funciones del núcleo que la CLI), valida el resultado contra el esquema de salida y devuelve `content` (resumen de texto + JSON cuando es pequeño, además de `image/png` para `sprite_render`) y `structuredContent`. Los fallos de las herramientas devuelven `isError: true`; los errores de protocolo usan los códigos de error estándar de JSON-RPC (`-32700`, `-32600`, `-32601`, `-32602`). Las llamadas se añaden a un registro de auditoría JSONL a menos que esté desactivado.

## Límites de seguridad

- La carpeta del juego nunca es un destino de escritura del núcleo. Los escritores aceptan rutas explícitas de proyecto/salida; las protecciones rechazan rutas bajo `data/chrNNN` u `original/` para salidas `.cg` reconstruidas, y salidas `.ha6`/`.pat` en cualquier ubicación. Los proyectos de importación del juego se rechazan dentro de la raíz del juego, `data/chrNNN` o `UNI2-IM`; la exportación/importación de bundles rechaza rutas del juego y `original/`.
- Los archivos de bundle se analizan en memoria con límites de entradas/tamaño y rechazan traversal, rutas absolutas/con unidad, duplicados, symlinks, cifrado, compresión no soportada, ZIP64, CRCs inválidos y gzip malformado/multimiembro.
- `variation_install` y `variation_restore_backup` requieren `confirm=true`; instalar sobre archivos existentes requiere `overwrite=true` y crea una copia de seguridad en el directorio de estado.
- Las escrituras `.cg` se limitan a `typeId == 0` de 8bpp, spans inline, `copyFlag == 0`, sin solapamientos ni píxeles fuera de límites; en caso contrario, el archivo se informa como no soportado y nunca se escribe.
- El sandbox de Lua es de solo lectura y tiene recursos limitados.

## Puntos de extensión

- Nuevas codificaciones de imagen: amplíe `CgFile` solo después de documentar las garantías; las imágenes no soportadas se catalogan.
- Se espera que los nuevos flujos de trabajo de paletas (PAL Color Studio) residan en un módulo dedicado del núcleo que comparta `PalFile` y las capas de proyecto/paquete; consulte `ROADMAP.md`.
- Nuevas herramientas MCP: agregue un `ToolSpec` + manejador en `src/mcp/src/*Tools.cpp`, añada pruebas en `tests/integration/mcp_tests.cpp` y regenere `mcp/schemas/` y `docs/MCP_TOOLS_REFERENCE.md`.
