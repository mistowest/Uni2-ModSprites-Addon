> Documento en español (es). La versión canónica en inglés está en [../MOD_BUILDING.md](../MOD_BUILDING.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Compilación del Mod y Adición de Personajes Modificados

Esta guía explica cómo **Uni2-ModSprites-Addon** ensambla el **Mod** para
[UNI2-IM (UNI2-Improvement-Mod)](https://github.com/Zanaylo/UNI2-Improvement-Mod) y cómo seguir añadiendo
personajes modificados con el tiempo. El Mod de release se publica mediante el workflow de GitHub Actions
`.github/workflows/release.yml` junto con el paquete `.exe` de Windows y el AppImage de Linux.

## Qué es el Mod

El Mod es un árbol de carpetas listo para extraer en la carpeta del juego (`uni2.exe`), instalado junto a una
instalación normal de UNI2-IM:

```
Uni2-ModSprites-Addon/
  UNI2-IM/
    Addons/
      Uni2-ModSprites-Addon/
        addon.ini                 UNI2-IM add-on manifest (API v7)
        menu.lua                  status/diagnostics window (UNI2-IM Lua UI)
        Uni2ModSpritesAddon.dll   native add-on: worker thread, catalog, generated palettes, battle shadow owners
    Packs/
      ModSprites/
        <CharacterFolder>/<VariationName>/
          manifest.json           Type B variation package (manifest format 2; legacy format 1 readable)
          sprites/<chrNNN>.cg     full rebuilt battle sprite archive
          sprites/csel_chrNNN.cg  optional derived character-select archive (validated, not materialized)
          sprites/ava_chrNNN.cg   optional derived network avatar archive (validated, not materialized)
          palette.pal             optional palette shipped with the variation
    Palettes/
      <CharacterFolder>/<VariationName>.pal   generated selectable palette for each valid variation
  BUILD_INFO.json             what was built, add-on/package hashes, generated palettes, warnings
  LICENSE, THIRD_PARTY_NOTICES.md
```

- El Mod distribuye un **add-on híbrido de UNI2-IM** (`Id = uni2-modsprites-addon`, `Entry = menu.lua`,
  `Native = Uni2ModSpritesAddon.dll`) compilado contra la API de add-on v7 de UNI2-IM y su API de UI Lua. Nunca aplica
  parches a binarios de UNI2-IM: el propio `AddonManager` de UNI2-IM carga el script de menú y la DLL al inicio.
- El add-on escanea `UNI2-IM/Packs/ModSprites/<CharacterFolder>/<VariationName>/` buscando paquetes Tipo B válidos,
  escribe el catálogo y los diagnósticos de estado en `catalog.json` / `status.json`, y genera una paleta seleccionable
  `<VariationName>.pal` bajo `UNI2-IM/Palettes/<CharacterFolder>/` por cada paquete válido. La fila de paleta proviene de
  la `palette.pal` del paquete cuando está presente (analizada con `pal::parseFile`); en caso contrario proviene de la
  paleta incrustada del `.cg` en el offset `0x14` con el índice 0 normalizado al color stock `(0,140,74,255)` y alpha
  forzado opaco. El archivo generado es una paleta contada de UNI2-IM de 1176 bytes (cabecera `{0x0000ffff,1,0,1}`, una
  fila de 1024 bytes, tráiler `UNI2IMPL`) cuyo nombre en el tráiler es la carpeta de la variación para que la lista de
  paletas de UNI2-IM pueda seleccionarla.
- Las paletas generadas son estrictamente locales y nunca sobrescriben archivos no relacionados. Un archivo existente
  con bytes idénticos se adopta como actual; una paleta gestionada anterior cuyos bytes aún coinciden con `state.json`
  se actualiza; cualquier otro `.pal` existente o modificado bloquea ese paquete (`paletteBlocked`), preserva el archivo
  y se informa en `catalog.json`, `status.json` y el menú. Cuando se desactiva, el add-on elimina únicamente las paletas
  generadas verificadas por hash que posee y limpia los overrides heredados gestionados de `Mods/` registrados en
  `state.json`.
- Elegir la `<VariationName>.pal` generada en el propio menú de paletas del juego activa la variación correspondiente
  para ese lado. No se copia nada a `UNI2-IM/Mods/`: el intercambio de sprites de batalla ocurre por completo en memoria.
  El add-on precarga y verifica con SHA-256 el `sprites/chrNNN.cg` del paquete en su hilo de trabajo y, en batalla, su
  hook sobre el wrapper del propietario de paleta del juego (RVA `0xbf1b0`) sustituye un **propietario de paleta en
  sombra** construido a partir del `.cg` del paquete con el propio cargador (`0xa90d0`) e inicializador (`0xa9aa0`) del
  juego solo para el lado cuya paleta generada está activa. La selección, la selección de personajes, el lobby y las
  vistas previas del selector siempre renderizan los sprites originales. La selección se captura localmente mediante
  hooks en `PaletteChoice::Apply`, `RememberFor`, `ForgetFor` y `ColourSlotMemory::Remember` (con respaldo de sondeo de
  INI/worn) y solo se activa la variación correspondiente. Una paleta stock/ajena o una selección vacía la desactiva;
  instalar un paquete solo nunca activa automáticamente una variación. El ajuste heredado `Variation` se ignora; un
  `variationSelector` explícito en `ApplyOptions` sigue disponible solo para herramientas/pruebas.
- **P1/P2 por lado:** los propietarios en sombra se resuelven por ranura de personaje del jugador y propietario de
  paleta, de modo que P1 y P2 pueden llevar variaciones distintas del mismo personaje en la misma batalla (o uno stock
  y otro una variación).
- **Seguridad online y de lobby:** durante el juego online solo el lado local (0 o 1) puede activar una variación;
  espectando o con lado local desconocido no se activa nada y no hay respaldo de INI online. Los hooks también impiden
  que las paletas generadas se compartan en paquetes de paleta (supresión en `BuildLocal`) o publicaciones de avatar de
  lobby (supresión en `PublishDetour`). Las paletas y sprites generados permanecen locales: los jugadores sin el add-on
  o sin esa variación siguen viendo paletas y sprites originales.
- `menu.lua` añade una ventana **Sprite Variations — Status** a las tarjetas del lanzador `F1 -> Mod` de UNI2-IM. Es
  una vista de estado/diagnósticos, no un selector: lista paquetes por personaje (los candidatos inválidos muestran su
  problema, formato y columnas de paleta incluyendo estado generada/lista/bloqueada), variaciones de batalla activas,
  selección local de paleta, estado de los hooks del puente (incluido `battleOwner`) y contadores, contadores de batalla
  (`calls`/`swapped`/`unmatched`) con estado por variante de precarga/propietario en sombra, el último informe de
  aplicación y colisiones de paletas. Los controles son el toggle **Enable local sprite variations**, **Refresh
  packages** y un botón **Diagnostics** por variación. Escribe `Enabled`, `apply.request`, `rescan.request` y
  `diagnostics.request` (`Character/id|lang`) y trae textos en inglés, pt-BR y español. El escaneo, la validación, la
  generación de paletas, el sondeo de INI, las comprobaciones de precarga/SHA-256 y las exportaciones de diagnósticos se
  ejecutan fuera del hilo del juego (un único hilo de trabajo en segundo plano más un hilo de diagnósticos de baja
  prioridad); el callback de cuadro solo publica una instantánea ligera, drena resultados y precrea propietarios en
  sombra uno por cuadro durante la escena 15, así que el juego sigue funcionando mientras se calculan hashes de archivos
  o se codifican imágenes.
- El Mod de release **no incluye paquetes de variación** por defecto porque los paquetes incorporan datos `.cg`
  reconstruidos del juego (~30–143 MB cada uno) que no deben commitearse ni redistribuirse en este repositorio. Añada
  personajes con el flujo de `inbox/` de abajo (su compilación local), o arme un zip de Mod con sus paquetes.
- `BUILD_INFO.json` registra los archivos del add-on preparados, hashes de paquetes, objetivos/hashes de paletas
  generadas y la disposición, y si se incluyó algún paquete.

## Añadiendo personajes modificados: el flujo de `inbox/`

1. Cree una variación en el editor (**Build package**) o con la CLI:
   ```bash
   uni2-sprite build --project /path/to/project --out /path/to/packages \
     --id variant --name "Variant" --author "MrWest"
   ```
   El paquete se escribe en `/path/to/packages/<CharacterFolder>/<VariationName>/`.
   Para iniciar un proyecto directamente desde una instalación local del juego, use `uni2-sprite game import` (o MCP
   `game_import_character`); para mover PNG editables entre máquinas, use `bundle export`, verifique con
   `bundle validate` y reimporte con `bundle import`.
   Vea [BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md).
2. Coloque la carpeta del paquete, una carpeta que contenga paquetes o un `.zip` de ella en `inbox/` en la raíz del
   repositorio. `inbox/` es ignorado por git excepto el README, así que los paquetes nunca entran al control de
   versiones.
3. Compile el Mod (vea abajo). Cada paquete se valida:
   - **Validación estructural en Python** (`tools/assemble_mod.py`): manifiesto formato 1 o 2 / tipo
     `uni2-sprite-variant`, slug y nombres de carpeta seguros, `character.id` = `chrNNN`, flags de seguridad,
     objetivos de asset permitidos (`data/chrNNN/chrNNN.cg` obligatorio primero, luego opcionalmente
     `data/_csel/csel_chrNNN.cg` y `grpdat/Network/new/avater/ava_chrNNN.cg`, cada tipo como máximo una vez), rutas
     relativas seguras, tamaños, SHA-256 de assets, sprites y paleta, metadatos de sprite (`id`/`width`/`height`)
     contra los límites de imagen del `.cg`, análisis de paleta y rechazo de archivos inesperados (por ejemplo
     `.pat`, `.ha6`, scripts o ejecutables). El formato 2 rechaza archivos PNG y campos de sprite desconocidos; el
     formato 1 heredado es solo de batalla.
   - **Validación autoritativa en C++** (`uni2-sprite package validate`) cuando la CLI está disponible: vuelve a
     analizar el `.cg`, revalida metadatos de sprite, forma de paleta y restricciones de objetivo; el formato 1 heredado
     también verifica hash/decode/round-trip de píxeles del PNG.
4. Las entradas válidas se compilan a manifiesto formato 2 (`manifest.json`, `sprites/chrNNN.cg`,
   `sprites/csel_chrNNN.cg`/`sprites/ava_chrNNN.cg` opcionales y `palette.pal` opcional) y se copian a
   `<output>/UNI2-IM/Packs/ModSprites/<CharacterFolder>/<VariationName>/`.
   El ensamblador también escribe la paleta seleccionable generada en
   `<output>/UNI2-IM/Palettes/<CharacterFolder>/<VariationName>.pal` usando el mismo formato de bytes que el add-on
   nativo. Las variaciones existentes se omiten salvo que se use `--overwrite`; un `.pal` existente no relacionado nunca
   se sobrescribe (bytes idénticos se mantienen como actuales, y solo una paleta generada anteriormente se actualiza con
   `--overwrite`). Los destinos duplicados sin distinguir mayúsculas/minúsculas y cualquier `.png` bajo
   `UNI2-IM/Packs/ModSprites` o `UNI2-IM/Palettes` abortan el ensamblado.

Para quitar un personaje, elimine su carpeta de `inbox/` y vuelva a ensamblar en un directorio de salida limpio (o
elimine la carpeta preparada en `<output>/UNI2-IM/Packs/ModSprites/` y su `<VariationName>.pal` generada).

Actualizando desde el diseño antiguo: mueva cada carpeta antigua `UNI2-IM/Palettes/<CharacterFolder>/<VariationName>/`
a `UNI2-IM/Packs/ModSprites/<CharacterFolder>/<VariationName>/`. El add-on migra automáticamente `state.json` formato 1,
eliminando los overrides heredados gestionados `Mods/data/chrNNN/chrNNN.cg` y `.pal` verificados por hash, y luego genera
las paletas seleccionables para los paquetes migrados.

## Opción A — objetivo CMake `uni2-mod` (ensamblar una carpeta de Mod)

Primero compile la DLL del add-on Win32 (MSVC o toolchain cruzada MinGW i686), luego ensamble el Mod. En Windows el
objetivo `uni2-mod` depende automáticamente de `uni2_modsprites_addon`:

```powershell
cmake -S . -B build -A x64 -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target uni2-sprite

cmake -S . -B build-addon -A Win32 -DCMAKE_BUILD_TYPE=Release `
  -DUNI2_SPRITE_BUILD_GUI=OFF -DUNI2_SPRITE_BUILD_TESTS=OFF -DUNI2_SPRITE_ENABLE_LUA=OFF
cmake --build build-addon --config Release --target uni2_modsprites_addon
python tools\verify_addon.py build-addon\dist\Uni2-ModSprites-Addon\Uni2ModSpritesAddon.dll
```

En Linux, compile de forma cruzada el mismo objetivo y pase la carpeta preparada del add-on al ensamblador:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target uni2-sprite

cmake -S . -B build-addon -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=/path/to/mingw-i686.cmake \
  -DUNI2_SPRITE_BUILD_GUI=OFF -DUNI2_SPRITE_BUILD_TESTS=OFF -DUNI2_SPRITE_ENABLE_LUA=OFF
cmake --build build-addon --target uni2_modsprites_addon
python3 tools/verify_addon.py build-addon/dist/Uni2-ModSprites-Addon/Uni2ModSpritesAddon.dll

cmake -S . -B build -DUNI2_MOD_ADDON_DIR="$PWD/build-addon/dist/Uni2-ModSprites-Addon"
cmake --build build --target uni2-mod
```

`uni2-mod` ejecuta `tools/assemble_mod.py` y escribe:

- `build/mod/Uni2-ModSprites-Addon/` — carpeta de salida del Mod
- `build/mod/Uni2-ModSprites-Addon.zip` — zip con archivos en la raíz (extraiga junto a `uni2.exe`)

Opciones útiles de caché de CMake:

| Opción | Predeterminado | Significado |
|---|---|---|
| `UNI2_MOD_INBOX` | `<repo>/inbox` | carpeta escaneada en busca de paquetes/zips |
| `UNI2_MOD_OUTPUT` | `<build>/mod/Uni2-ModSprites-Addon` | carpeta de salida del Mod |
| `UNI2_MOD_VARIANTS` | vacío | ruta extra de paquete/raíz/zip pasada como `--variants` |
| `UNI2_MOD_ADDON_DIR` | vacío | directorio con `addon.ini`, `menu.lua` y `Uni2ModSpritesAddon.dll` preparados (definido automáticamente en Windows) |
| `UNI2_MOD_OVERWRITE` | `OFF` | reemplaza variaciones ya presentes en la salida del Mod y actualiza paletas generadas |

Uso directo de la CLI:

```bash
# assemble from inbox/ plus any additional package root outside the repository
python3 tools/assemble_mod.py \
  --inbox inbox \
  --variants "/path/to/packages" \
  --addon-dir build-addon/dist/Uni2-ModSprites-Addon \
  --cli build/uni2-sprite \
  --out dist/Uni2-ModSprites-Addon \
  --zip dist/Uni2-ModSprites-Addon.zip

# optional: verify what was staged
./build/uni2-sprite package list --root dist/Uni2-ModSprites-Addon/UNI2-IM --json
```

`--addon-dir` es obligatorio (predeterminado: `<repo>/build/dist/Uni2-ModSprites-Addon`); el ensamblado falla si el
manifiesto del add-on, `menu.lua` o la DLL faltan o están malformados. `package list --root` espera la carpeta de datos
de UNI2-IM (la carpeta que contiene `Packs/ModSprites/`), de ahí `<out>/UNI2-IM`.

## Opción B — `tools/build_mod.ps1` (compilación del add-on Windows + ensamblado)

Compila el add-on nativo Win32 con MSVC, verifica la DLL y luego ensambla el Mod:

```powershell
# Optional: build the CLI first (used as authoritative package validator)
cmake -S . -B build -A x64 -DCMAKE_BUILD_TYPE=Release -DUNI2_SPRITE_BUILD_GUI=OFF -DUNI2_SPRITE_BUILD_TESTS=OFF
cmake --build build --config Release --target uni2-sprite

powershell -ExecutionPolicy Bypass -File tools\build_mod.ps1 `
  -Uni2SpriteCli build\Release\uni2-sprite.exe `
  -OutDir dist\mod\Uni2-ModSprites-Addon `
  -Zip dist\Uni2-ModSprites-Addon-mod.zip `
  -Overwrite
```

Qué hace el script:

1. Configura y compila el objetivo CMake `uni2_modsprites_addon` para `Win32`/`Release` en `build-addon`, produciendo
   `dist\Uni2-ModSprites-Addon\Uni2ModSpritesAddon.dll`, `addon.ini` y `menu.lua`.
2. Verifica la DLL con `tools/verify_addon.py`: DLL PE32 de 32 bits, exporta exactamente `UNI2_AddonInit` y
   `UNI2_AddonShutdown` (sin decoración), importa solo `KERNEL32.dll` y `msvcrt.dll`.
3. Llama a `tools/assemble_mod.py` con la carpeta preparada del add-on, `inbox/`, `-Variants`, `--overwrite` (si
   `-Overwrite`) y el validador de la CLI.

Requisitos en Windows: Visual Studio con la carga de trabajo **Desktop development with C++** y herramientas x86 (Win32),
CMake, Python 3. Ningún árbol de código de UNI2-IM se clona ni compila. Pase `-SkipBuild` para reutilizar los archivos
ya compilados del add-on en `-BuildDir`.

**Estado de verificación.** La lógica nativa se prueba con pruebas unitarias en Linux (`addon_apply_variation`,
`addon_catalog_and_none_selector`, `addon_palette_override`, `addon_palette_collisions_and_adoption`,
`addon_legacy_state_migration_and_cleanup`, `addon_diagnostics_export`, `variant_csel_ava_assets`), el contrato del menú
Lua se ejercita con un stub de host Lua 5.4 (`addon_menu_lua_contract`), el add-on se comprueba con una prueba de humo
contra un diseño desechable de UNI2-IM, y se compila de forma cruzada para Win32 con MinGW i686 con
`tools/verify_addon.py` confirmando sus exports/imports (PE32 i386, `UNI2_AddonInit`/`UNI2_AddonShutdown`, importa solo
`KERNEL32.dll`/`msvcrt.dll`). Como el manifiesto híbrido usa `Entry = menu.lua`, el script Lua carga antes que la DLL
nativa y un error de sintaxis/ejecución Lua impediría cargar la DLL; `tools/check_repo.py`, el CI y el contrato unitario
validan el script. En tiempo de ejecución se añade un único hilo de trabajo en segundo plano (orientado a eventos,
`THREAD_PRIORITY_BELOW_NORMAL`, espera de 250 ms) que posee el escaneo, la validación, el sondeo de INI, las escrituras
de paletas, las escrituras de catálogo/estado y la precarga/SHA-256 de archivos de batalla, además de la precreación de
propietarios en sombra de la escena 15 en el callback de cuadro. Los hooks de selección de paleta
(`PaletteChoice::Apply`, `RememberFor`, `ForgetFor`, `ColourSlotMemory::Remember`, `BuildLocal`, `Publish` del lobby) y
el hook del propietario de batalla en `0xbf1b0` (con el cargador `0xa90d0` e inicializador `0xa9aa0` del juego) se
verifican estáticamente contra los binarios instalados y se ejercitan solo mediante seams de pruebas unitarias. La
selección/uso/limpieza en vivo dentro del juego, el renderizado del propietario en sombra por lado, la supresión online y
el comportamiento de lobby aún requieren prueba manual en el juego real. Una compilación MSVC y una prueba dentro del
juego **no** se ejecutaron en el entorno de desarrollo (Linux, sin Visual Studio); el job `Mod` de GitHub Actions compila
el add-on en un runner Windows. Reporte cualquier falla de workflow como issue con el log de la ejecución.

## Pipeline de release de GitHub Actions

`.github/workflows/release.yml` se ejecuta en tags `v*` y en dispatch manual:

| Job | Runner | Asset de salida |
|---|---|---|
| `linux-appimage` | ubuntu-22.04 | `Uni2-ModSprites-Addon-<version>-x86_64.AppImage` (editor GTK 3 + CLI + audit + MCP) |
| `windows-exe` | windows-latest | `Uni2-ModSprites-Addon-<version>-windows-x64.zip` (`uni2-sprite-editor.exe`, `uni2-sprite.exe`, `uni2-sprite-audit.exe`, servidores MCP, docs) |
| `mod` | windows-latest | `Uni2-ModSprites-Addon-<version>-mod.zip` (add-on híbrido `UNI2-IM/Addons/Uni2-ModSprites-Addon/` + `UNI2-IM/Packs/ModSprites` ensamblado + `UNI2-IM/Palettes` generado + `BUILD_INFO.json`) |
| `release` | ubuntu-latest | **pre-release** de GitHub con los tres assets y `SHA256SUMS.txt` (marcada como pre-release, no latest) |

Para publicar un release:

```bash
git tag v0.3.0
git push origin v0.3.0
```

O ejecute **Build and Release** manualmente desde la pestaña Actions y opcionalmente indique un tag (por ejemplo
`v0.3.0`) en el input `tag`; déjelo vacío para solo generar artefactos. Los releases publicados siempre se marcan como
**pre-release** (no latest) mientras el proyecto está en prueba. `ci.yml` compila y prueba Linux/Windows en cada push
y pull request, compila el add-on Win32 en Windows y verifica la DLL, y compila el AppImage en Linux.

## Instalando el Mod en el juego

1. Asegúrese de que UNI2-IM ya está instalado en la carpeta del juego (donde está `uni2.exe`) y que su API de add-on v7
   está disponible. Haga copia de seguridad de `UNI2-IM/` antes de instalar contenido personalizado.
2. Extraiga el zip del Mod en ese directorio, fusionando carpetas. Añade
   `UNI2-IM/Addons/Uni2-ModSprites-Addon/`, `UNI2-IM/Packs/ModSprites/` y paletas generadas en
   `UNI2-IM/Palettes/`; no sobrescribe binarios de UNI2-IM ni archivos `.pal` no relacionados.
3. Inicie el juego. UNI2-IM carga el add-on automáticamente; el hilo de trabajo de la DLL escanea
   `UNI2-IM/Packs/ModSprites/`, escribe `catalog.json` y `status.json` junto a ella, genera/actualiza una
   `<VariationName>.pal` por paquete válido bajo `UNI2-IM/Palettes/<CharacterFolder>/` (sin tocar nunca paletas no
   relacionadas) y precarga el archivo de batalla de la variación seleccionada. Nunca se escribe ningún `.cg` en
   `UNI2-IM/Mods/`; los overrides heredados gestionados registrados en `state.json` se eliminan verificados por hash.
4. Abra el menú de paletas del juego y elija la paleta generada `<VariationName>.pal` para el personaje. Los hooks del
   add-on registran la elección local de paleta y activan la variación correspondiente para ese lado; elegir una paleta
   stock/ajena o despejar la paleta la desactiva. Sin selección, ninguna variación está activa y el personaje permanece
   stock. La modificación aparece solo en batalla; la selección, selección de personajes, lobby y vistas previas del
   selector permanecen originales.
5. Abra las tarjetas del lanzador `F1 -> Mod` y la ventana **Sprite Variations — Status** para inspeccionar paquetes,
   variaciones de batalla activas, paletas generadas, colisiones de paletas, la selección local actual de paleta,
   estado/contadores de los hooks del puente, contadores de batalla y estado por variante de precarga/propietario en
   sombra, el último informe de aplicación y cualquier error de batalla. **Enable local sprite variations** activa o
   desactiva el add-on (desactivarlo elimina las paletas generadas que posee y limpia los overrides heredados
   gestionados), **Refresh packages** vuelve a escanear `Packs/ModSprites/`, y el botón **Diagnostics** por variación
   solicita una exportación en segundo plano en `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`.
   Los cambios de selección y las solicitudes se aplican en vivo sin reiniciar el juego.
6. Si el personaje ya está cargado en una partida, salga y vuelva a entrar en training/versus una vez tras cambiar la
   selección para que la solicitud de paleta de batalla se reconstruya con el propietario del nuevo lado. Los
   propietarios en sombra se preparan en la escena 15 (la transición VS/carga) y caen a la creación bajo demanda en la
   primera solicitud de batalla.
7. Instale solo paquetes Tipo B en los que confíe: el add-on carga en memoria cualquier archivo `.cg` de batalla válido
   y paleta generada que contenga un paquete. Las paletas y sprites generados permanecen locales a esta instalación;
   los jugadores online sin el add-on o sin la variación ven paletas y sprites stock.

## Lista de verificación manual en el juego

Use esta lista de verificación tras instalar un Mod ensamblado con su propio paquete de variación:

1. Compile u obtenga el Mod (`Uni2-ModSprites-Addon-<version>-mod.zip` del workflow de release, o una salida local de
   `tools/build_mod.ps1` con su paquete en `inbox/`).
2. Haga copia de seguridad de la carpeta del juego (directorio de `uni2.exe`) y especialmente de `UNI2-IM/`.
3. Extraiga el Mod en la carpeta del juego, fusionando directorios. Confirme que
   `UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}` existe, que el paquete existe en
   `UNI2-IM/Packs/ModSprites/<CharacterFolder>/<VariationName>/`, que la paleta seleccionable
   `UNI2-IM/Palettes/<CharacterFolder>/<VariationName>.pal` existe (1176 bytes, nombre en el tráiler = variación), y que
   `BUILD_INFO.json` los lista.
4. Inicie el juego. Verifique el log de UNI2-IM para la línea de inicio `Uni2-ModSprites-Addon:`, paletas generadas y
   estado de los hooks. Abra `F1 -> Mod -> Sprite Variations — Status`; confirme que el paquete aparece con su formato
   de manifiesto, origen/objetivo de paleta y estado generado, y que los hooks del puente muestran `ok`.
5. Seleccione la `<VariationName>.pal` generada en el menú de paletas del juego para ese personaje. Confirme que
   `state.json` (formato 2) registra la paleta generada bajo `palettes` con `battleTarget`
   `data/chrNNN/chrNNN.cg`, `battleSource`, `battleSha256`, `battleSize` y `active: true`, que `catalog.json` muestra la
   variación `active`, que no se escribió ningún `.cg`/`.pal` bajo `UNI2-IM/Mods/`, y que la ventana de estado muestra
   la selección y la variación de batalla activa.
6. Seleccione ese personaje en training/versus y verifique que los sprites editados se renderizan como se pretendía
   (píxeles en las poses que cambió), que la transparencia fuera de los sprites está intacta, que la reproducción de
   animación es normal y que otros personajes no se ven afectados. Compruebe que la selección de personajes, el lobby y
   la vista previa del selector de paletas siguen mostrando los sprites originales, y que `battle.calls`/`battle.swapped`
   de `status.json` aumentan mientras `unmatched` se mantiene para propietarios que no son de jugador y que
   `battle.variants[]` muestra la variante precargada con un propietario en sombra.
7. Cambie a otra `<VariationName>.pal` generada (o a una paleta stock/ajena), salga y vuelva a entrar en la partida, y
   verifique que los sprites renderizados cambian o vuelven a stock; verifique las rutas "remember/forget" de paleta
   (guardar/cargar una ranura de paleta, quitar la paleta, revisar los contadores del menú/estado) y que una paleta
   stock/ajena mantiene los sprites originales en batalla.
8. Desmarque **Enable local sprite variations** (o defina `Enabled = false`) y verifique que se eliminan las paletas
   generadas que posee el add-on, que se limpian los overrides heredados gestionados de `Mods/`, que las variaciones se
   desactivan y que el personaje stock vuelve.
9. Pruebe la actualización de paquetes: añada o elimine un paquete en `Packs/ModSprites/`, pulse **Refresh packages** y
   confirme que la lista del menú, las paletas generadas y las variantes de batalla se actualizan desde los
   `catalog.json`/`state.json`/`status.json` regenerados.
10. Pruebe la protección contra sobrescritura: coloque un `UNI2-IM/Palettes/<Character>/<VariationName>.pal` no
    relacionado y verifique que el paquete se marca como bloqueado por paleta y que el archivo se preserva; compruebe
    que la colisión aparece en el menú. Coloque un `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` no relacionado y confirme que
    el add-on lo deja intacto (nunca escribe ni elimina archivos no gestionados; un override no gestionado sigue
    ocultando el archivo original, así que elimínelo si quiere probar el intercambio en memoria sin interferencias).
11. Pruebe P1 vs P2 y la seguridad online: en versus local seleccione el mismo personaje para ambos jugadores, asigne a
    P1 una variación generada y a P2 otra variación (o stock), y verifique que cada lado renderiza su propia paleta
    activa de forma independiente. En juego online/lobby, verifique que solo el lado local (0/1) activa una variación,
    que espectar no activa nada, que las paletas generadas se suprimen de las publicaciones compartidas de
    paleta/lobby, y que un jugador sin el add-on o sin la variación ve paletas y sprites stock. Todo esto queda **En
    investigación** hasta comprobarlo manualmente en el juego real.
12. Registre resultados y capturas de pantalla fuera del repositorio; actualice
    [CHARACTER_COMPATIBILITY.md](CHARACTER_COMPATIBILITY.md) solo para entradas realmente validadas.
13. Pulse **Diagnostics** para una variación válida y confirme que el juego sigue respondiendo (sin cuadros congelados
    mientras la exportación corre en segundo plano), que el log del add-on reporta inicio y finalización, y que
    `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/` contiene el `.pal` de diagnóstico, el
    gráfico de índices usados, la vista general de sprites, `masks/`, el CSV de conteo de índices, `layout.json`,
    `manifest.json` y `README.txt`. Confirme que `diagnostics.request` se consume y que un segundo clic durante una
    exportación se ignora con un aviso. El botón del menú y el camino de exportación en segundo plano quedan **En
    investigación** hasta verificarse manualmente en el juego real.

Limitaciones conocidas a revisar durante las pruebas:

- Los sprites fuera del conjunto editado mantienen el arte stock.
- Los píxeles fuera de los spans almacenados no pueden modificarse; el arte debe caber en los sprites existentes.
- El arte modificado se muestra solo en batalla, solo mientras la paleta generada está activa para ese lado y solo
  mediante el propietario en sombra en memoria; la selección de personajes, el lobby, los assets `csel`/`ava` y la vista
  previa del selector permanecen originales por diseño. Una batalla ya en curso conserva el propietario con el que se
  construyó; salga y vuelva a entrar en la partida tras cambiar la selección.
- Los archivos de paleta generados describen la fila de color de la variación e impulsan la selección local; nunca
  modifican `chrNNN.pal` stock, paletas `_csel`/`_coloredit` ni otros personajes. La selección de paleta y la captura de
  la paleta llevada en el juego, el renderizado del propietario en sombra, los hooks de supresión online, el botón
  Diagnostics y la exportación de diagnósticos en segundo plano no bloqueante siguen en investigación hasta verificarse
  manualmente.
- `.ha6` / `.pat` no se tocan; los nombres de animación siguen siendo vistas previas Shift-JIS.
- El add-on resuelve el hook de batalla contra los RVAs del juego/UNI2-IM (`0xbf1b0`, `0xa90d0`, `0xa9aa0`, tabla de
  personajes `0xc65280`); una actualización del juego que los cambie hace que la creación falle de forma segura y caiga
  al propietario original, informado en `status.json` `hooks.battleOwner` / `battle.variants[].error`.

El comportamiento de integración y el estado honesto de validación están en [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md).

## Solución de problemas

| Síntoma | Causa / solución |
|---|---|
| aviso `no variation packages found` | `inbox/` está vacío o solo tiene README. Es válido para un Mod base; añada paquetes o pase `--variants`. |
| `add-on directory not found` / DLL ausente | Compile el add-on Win32 (objetivo `uni2_modsprites_addon` o `tools/build_mod.ps1`) y pase `--addon-dir` / `-DUNI2_MOD_ADDON_DIR`. |
| `asset SHA-256 mismatch` | El paquete se copió incompleto o se modificó tras la compilación. Vuelva a construir el paquete con `uni2-sprite build`. |
| `unexpected file in package` | Un paquete formato 2 contiene solo `manifest.json`, `sprites/chrNNN.cg` y `palette.pal` opcional; cualquier `.png` o archivo extra se rechaza. Los paquetes heredados formato 1 también pueden contener los archivos `sprites/*.png` editados listados por el manifiesto. Elimine archivos extra. |
| `asset target must be ...cg` | Solo se admiten overrides de sprites `.cg` en el add-on nativo; vuelva a construir el paquete Tipo B sin objetivos `.pat`. |
| errores de `palette` en el manifiesto / paquete inválido | `manifest.palette.path` debe ser exactamente `palette.pal`, coincidir con el tamaño/SHA-256 declarados y ser analizable como `.pal`. Vuelva a construir el paquete. |
| `refusing to overwrite unrelated palette` | La salida ya tiene un `.pal` en `Palettes/<Character>/<Variation>.pal` que no es idéntico en bytes ni una paleta generada anteriormente que esté actualizando con `--overwrite`. Muévalo/elimínelo o renombre la variación. |
| `refusing PNG output under UNI2-IM/...` | Hay un `.png` en `Packs/ModSprites` o `Palettes` fuera de una variación que se reemplaza con `--overwrite`. Elimínelo o vuelva a ensamblar con `--overwrite`. |
| `variations already staged and skipped` | La carpeta de salida ya contiene la variación. Use `--overwrite` / `-Overwrite` / `-DUNI2_MOD_OVERWRITE=ON`. |
| Add-on no cargado / error de versión de API | Confirme que UNI2-IM está instalado y usa API de add-on v7, y que `UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}` existen. Revise el log de UNI2-IM; un error Lua en `menu.lua` también impide cargar la DLL nativa porque es el script de entrada del add-on. |
| La ventana de estado dice que el catálogo no está disponible | Confirme que `Uni2ModSpritesAddon.dll` cargó (el menú reintenta `catalog.json` cada 2 s) y pulse **Refresh packages** para solicitar un nuevo escaneo. |
| La ventana de estado dice que el formato del catálogo está desactualizado | `menu.lua` solo acepta catálogo formato 2. Actualice `Uni2ModSpritesAddon.dll` y `menu.lua` juntos y pulse **Refresh packages**. |
| El personaje sigue stock en batalla tras seleccionar la paleta generada | Confirme que hay un paquete válido en `UNI2-IM/Packs/ModSprites/<Character>/<Variation>/` con su `.pal` generada en `UNI2-IM/Palettes/<Character>/`, revise `status.json`/`catalog.json` y el log del add-on para hooks, selección local, variación activa, variante de batalla `preloaded`/`shadowOwner`/`error` y `battle.swapped`, asegúrese de que ningún `.cg` no gestionado está ocultando el archivo, y salga y vuelva a entrar en la partida tras cambiar. Online solo el lado local (0/1) activa; espectando/lado desconocido permanece stock. La selección, la selección de personajes, el lobby y las vistas previas del selector son originales por diseño; el cambio se muestra solo en batalla. |
| El paquete muestra `palette blocked` | Un `Palettes/<Character>/<Variation>.pal` existente no relacionado o modificado está en el camino. El add-on lo preserva y se niega a emparejar el `.cg`. Elimine/mueva la paleta (o vuelva a construirla) y pulse **Refresh packages**. |
| Un hook del puente muestra `unavailable` en la ventana de estado | El binario instalado de UNI2-IM no coincidió con la firma esperada del hook. La selección cae a sondeo de estado/INI; la supresión online de paletas puede quedar incompleta. Revise el log del add-on para el nombre del hook y reporte la versión de UNI2-IM. |
| El hook `battleOwner` no está ok o `battle.variants[]` muestra un error | El hook del propietario de paleta (`0xbf1b0`) o la creación del propietario en sombra (`0xa90d0`/`0xa9aa0`, campos de textura del propietario `+0x15048`/`+0x15054`) falló para esta compilación del juego; el add-on cae al propietario original. Revise el error en `status.json`/el menú y el log del add-on (`load X ms, init Y ms`), y reporte la versión del juego. |
| El personaje se renderiza con colores stock tras seleccionar una paleta de variación | Confirme que la paleta generada es la seleccionada en el menú de paletas del juego y que la ventana de estado muestra esa selección y la variación de batalla activa; verifique que la fila de paleta del paquete vino de `palette.pal` o de la paleta incrustada del `.cg` como se pretendía. Los sprites modificados aparecen solo en batalla; salga y vuelva a entrar en la partida si ya estaba cargada. La recogida de paleta en el juego y el renderizado del propietario en sombra están en investigación aquí. |
| El botón Diagnostics no produjo carpeta | Confirme que `Uni2ModSpritesAddon.dll` cargó, revise el log del add-on para las líneas de inicio y finalización (o error) de la exportación en segundo plano, y verifique la carpeta en `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`; `diagnostics.request` se consume de inmediato y la carpeta aparece cuando el hilo termina (varios segundos para paquetes grandes). |
| La exportación de diagnósticos dice que ya está en ejecución | Solo corre una exportación a la vez; espere el toast/línea de log de finalización antes de pulsar **Diagnostics** de nuevo. |
