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
        addon.ini                 manifiesto del add-on de UNI2-IM (API v7)
        menu.lua                  menú Sprite Variations (UI Lua de UNI2-IM, selección en vivo)
        Uni2ModSpritesAddon.dll   add-on nativo: catálogo, validación y overrides .cg/.pal
    Palettes/
      <CharacterFolder>/<VariationName>/
        manifest.json         paquete de variación Type B (manifiesto formato 2)
        sprites/<chrNNN>.cg   archivo de sprites reconstruido completo
        palette.pal           paleta opcional incluida con la variación
  BUILD_INFO.json             qué se compiló, hashes del add-on/paquetes, avisos
  LICENSE, THIRD_PARTY_NOTICES.md
```

- El Mod incluye un **add-on híbrido de UNI2-IM** (`Id = uni2-modsprites-addon`, `Entry = menu.lua`,
  `Native = Uni2ModSpritesAddon.dll`) compilado contra la API de add-on v7 y la API de UI Lua de UNI2-IM. No
  instala hooks y nunca aplica parches a los binarios de UNI2-IM: el propio `AddonManager` de UNI2-IM carga el
  script del menú y la DLL al iniciar.
- El add-on escanea `UNI2-IM/Palettes/<CharacterFolder>/<VariationName>/` en busca de paquetes Type B válidos,
  escribe la lista seleccionable en `catalog.json` y copia el `sprites/chrNNN.cg` seleccionado a
  `UNI2-IM/Mods/data/chrNNN/chrNNN.cg`, donde la capa de overrides de archivos ya existente de UNI2-IM lo carga.
  Cuando el paquete declara un `palette.pal` válido, también sintetiza una paleta de juego contada de 130 filas y
  la instala atómicamente con el `.cg` en `UNI2-IM/Mods/data/chrNNN/chrNNN.pal` (solo la paleta de batalla; las
  paletas `_csel`/`_coloredit` nunca se tocan). Solo se reemplazan o eliminan archivos `.cg`/`.pal` instalados
  previamente por este add-on; un `.cg` o `.pal` no gestionado bloquea el par, y los archivos preexistentes, datos
  de gameplay, archivos `.ha6` y `.pat` nunca se tocan. Consulte [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md).
- `menu.lua` añade una ventana **Sprite Variations** a las tarjetas del launcher `F1 -> Mod` de UNI2-IM. Lista los
  paquetes por personaje (los candidatos inválidos muestran su problema), ofrece **Usar** por variación, **Usar
  ninguna (original)** por personaje, **Automático** / **Ninguna** globales, el botón **Activar variaciones de
  sprites**, **Actualizar paquetes** y un botón **Diagnostics** por variación, y escribe `Enabled` / `Variation`
  mediante la API de configuración del host más archivos `apply.request` / `rescan.request` /
  `diagnostics.request`. La DLL nativa observa esas peticiones en su callback de frame (~400 ms), aplica la selección
  en vivo sin reiniciar el juego y exporta diagnósticos a su carpeta `diagnostics/`. Las exportaciones de
  diagnósticos se ejecutan en un hilo de trabajo en segundo plano de baja prioridad; el callback de frame solo
  despacha la petición y entrega la línea de log y el toast finales, así que el juego sigue funcionando mientras se
  codifican las imágenes. El menú Lua solo presenta `catalog.json` y avisa a la DLL; la validación y la
  materialización siguen en el código nativo.
- El Mod de release **no incluye paquetes de variación** por defecto porque los paquetes embeben datos `.cg` de
  juego reconstruidos (~30–143 MB cada uno) que no deben commitearse ni redistribuirse en este repositorio. Añada
  personajes con el flujo de `inbox/` siguiente (su propia compilación local), o construya un zip del Mod que
  contenga sus paquetes.
- `BUILD_INFO.json` registra los archivos preparados del add-on, los hashes y el diseño de los paquetes, y si se
  incluyó algún paquete.

## Añadir personajes modificados: el flujo `inbox/`

1. Cree una variación en el editor (**Build package**) o con la CLI:
   ```bash
   uni2-sprite build --project /path/to/project --out /path/to/packages \
     --id variant --name "Variant" --author "MrWest"
   ```
   El paquete se escribe en `/path/to/packages/<CharacterFolder>/<VariationName>/`.
   Para iniciar un proyecto directamente desde una instalación local del juego, use `uni2-sprite game import` (o
   MCP `game_import_character`); para mover PNG editables entre máquinas, use `bundle export`, compruebe con
   `bundle validate` y reimporte con `bundle import`.
   Consulte [BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md).
2. Coloque la carpeta del paquete, una carpeta que contenga paquetes o un `.zip` de ella en `inbox/`, en la raíz
   del repositorio. `inbox/` está ignorada por git excepto por su README, así que los paquetes nunca entran en el
   control de versiones.
3. Compile el Mod (vea abajo). Cada paquete se valida:
   - **Validación estructural en Python** (`tools/assemble_mod.py`): formato de manifiesto 1 o 2 / tipo
     `uni2-sprite-variant`, slug y nombres de carpeta seguros, `character.id` = `chrNNN`, flags de seguridad, destino
     de asset permitido (solo `data/chrNNN/chrNNN.cg`), rutas relativas seguras, tamaños, SHA-256 de assets, sprites
     y paleta, metadatos de sprites (`id`/`width`/`height`) frente a los límites de las imágenes del `.cg`, y rechazo
     de archivos inesperados (por ejemplo `.pat`, `.ha6`, scripts o ejecutables). El formato 2 rechaza archivos PNG
     y campos desconocidos en sprites.
   - **Validación autoritativa en C++** (`uni2-sprite package validate`) cuando la CLI está disponible: vuelve a
     analizar el `.cg`, verifica de nuevo los metadatos de sprites, la forma de la paleta y las restricciones de
     destino; el formato heredado 1 también verifica el hash/decode/round-trip de píxeles de los PNG.
4. Las entradas válidas se compilan a manifiesto formato 2 (`manifest.json`, `sprites/chrNNN.cg` y
   `palette.pal` opcional) y se copian a `<output>/UNI2-IM/Palettes/<CharacterFolder>/<VariationName>/`.
   Las variaciones existentes se omiten a menos que se use `--overwrite`, así que puede añadir nuevos
   personajes repetidamente sin sobrescribir la preparación anterior.

Para quitar un personaje, borre su carpeta de `inbox/` y recompile en un directorio de salida limpio (o borre la
carpeta preparada en `<output>/UNI2-IM/Palettes/`).

## Opción A — objetivo CMake `uni2-mod` (ensamblar una carpeta de Mod)

Primero compile la DLL del add-on Win32 (MSVC, o un cross-toolchain MinGW i686) y después ensamble el Mod. En
Windows el objetivo `uni2-mod` depende automáticamente de `uni2_modsprites_addon`:

```powershell
cmake -S . -B build -A x64 -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target uni2-sprite

cmake -S . -B build-addon -A Win32 -DCMAKE_BUILD_TYPE=Release `
  -DUNI2_SPRITE_BUILD_GUI=OFF -DUNI2_SPRITE_BUILD_TESTS=OFF -DUNI2_SPRITE_ENABLE_LUA=OFF
cmake --build build-addon --config Release --target uni2_modsprites_addon
python tools\verify_addon.py build-addon\dist\Uni2-ModSprites-Addon\Uni2ModSpritesAddon.dll
```

En Linux, compile el mismo objetivo en cross-compile y pase el directorio preparado del add-on al ensamblador:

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
- `build/mod/Uni2-ModSprites-Addon.zip` — zip con los archivos en la raíz (extraiga junto a `uni2.exe`)

Opciones útiles de caché de CMake:

| Opción | Predeterminado | Significado |
|---|---|---|
| `UNI2_MOD_INBOX` | `<repo>/inbox` | carpeta escaneada en busca de paquetes/zips |
| `UNI2_MOD_OUTPUT` | `<build>/mod/Uni2-ModSprites-Addon` | carpeta de salida del Mod |
| `UNI2_MOD_VARIANTS` | vacío | ruta extra de paquete/raíz/zip pasada como `--variants` |
| `UNI2_MOD_ADDON_DIR` | vacío | directorio con `addon.ini`, `menu.lua` y `Uni2ModSpritesAddon.dll` preparados (se define automáticamente en Windows) |
| `UNI2_MOD_OVERWRITE` | `OFF` | reemplazar variaciones ya presentes en la salida del Mod |

Uso directo de la CLI:

```bash
# ensamblar desde inbox/ más cualquier raíz de paquetes adicional fuera del repositorio
python3 tools/assemble_mod.py \
  --inbox inbox \
  --variants "/path/to/packages" \
  --addon-dir build-addon/dist/Uni2-ModSprites-Addon \
  --cli build/uni2-sprite \
  --out dist/Uni2-ModSprites-Addon \
  --zip dist/Uni2-ModSprites-Addon.zip

# opcional: verificar lo que se preparó
./build/uni2-sprite package list --root dist/Uni2-ModSprites-Addon/UNI2-IM --json
```

`--addon-dir` es obligatorio (predeterminado: `<repo>/build/dist/Uni2-ModSprites-Addon`); el ensamblado falla si el
manifiesto, `menu.lua` o la DLL del add-on faltan o están malformados. `package list --root` espera la carpeta de
datos de UNI2-IM (la carpeta que contiene `Palettes/`), por lo tanto `<out>/UNI2-IM`.

## Opción B — `tools/build_mod.ps1` (compilación del add-on + ensamblado en Windows)

Compila el add-on nativo Win32 con MSVC, verifica la DLL y después ensambla el Mod:

```powershell
# Opcional: compile la CLI primero (usada como validador autoritativo de paquetes)
cmake -S . -B build -A x64 -DCMAKE_BUILD_TYPE=Release -DUNI2_SPRITE_BUILD_GUI=OFF -DUNI2_SPRITE_BUILD_TESTS=OFF
cmake --build build --config Release --target uni2-sprite

powershell -ExecutionPolicy Bypass -File tools\build_mod.ps1 `
  -Uni2SpriteCli build\Release\uni2-sprite.exe `
  -OutDir dist\mod\Uni2-ModSprites-Addon `
  -Zip dist\Uni2-ModSprites-Addon-mod.zip `
  -Overwrite
```

Qué hace el script:

1. Configura y compila el objetivo CMake `uni2_modsprites_addon` para `Win32`/`Release` en `build-addon`,
   produciendo `dist\Uni2-ModSprites-Addon\Uni2ModSpritesAddon.dll`, `addon.ini` y `menu.lua`.
2. Verifica la DLL con `tools/verify_addon.py`: DLL PE32 de 32 bits, exporta exactamente `UNI2_AddonInit` y
   `UNI2_AddonShutdown` (sin decoración), importa solo `KERNEL32.dll` y `msvcrt.dll`.
3. Llama a `tools/assemble_mod.py` con el directorio preparado del add-on, `inbox/`, `-Variants`, `--overwrite` (si
   se usa `-Overwrite`) y el validador de la CLI.

Requisitos en Windows: Visual Studio con la carga de trabajo **Desktop development with C++** y herramientas x86
(Win32), CMake, Python 3. No se clona ni compila ningún árbol de código de UNI2-IM. Pase `-SkipBuild` para reutilizar
archivos ya compilados del add-on en `-BuildDir`.

**Estado de verificación.** La lógica nativa tiene pruebas unitarias en Linux (`addon_apply_variation`,
`addon_catalog_and_none_selector`, `addon_palette_override`, `addon_diagnostics_export`), el contrato del menú Lua
se ejercita con un stub de host Lua 5.4 (`addon_menu_lua_contract`), el add-on se comprobó con una prueba de humo
contra un diseño desechable de UNI2-IM, y
se compiló en cross-compile para Win32 con MinGW i686 con `tools/verify_addon.py` confirmando sus
exportaciones/importaciones. La exportación de diagnósticos en segundo plano usa un hilo Win32 (`CreateThread`,
`SetThreadPriority`, `WaitForSingleObject` y secciones críticas), comprobado en la tabla de importaciones de la DLL;
el comportamiento sin bloqueo dentro del juego sigue **En investigación**. Como el manifiesto híbrido usa
`Entry = menu.lua`, el script Lua se carga antes de la
DLL nativa y un error de sintaxis/ejecución Lua impediría cargar la DLL; `tools/check_repo.py`, la CI y el contrato
unitario validan el script. Una compilación MSVC y una prueba dentro del juego **no** se ejecutaron en el entorno de
desarrollo (Linux, sin Visual Studio); el job `Mod` de GitHub Actions compila el add-on en un runner Windows.
Reporte cualquier fallo del workflow como issue con el log de la ejecución.

## Pipeline de release de GitHub Actions

`.github/workflows/release.yml` se ejecuta en etiquetas `v*` y en disparo manual:

| Job | Runner | Asset de salida |
|---|---|---|
| `linux-appimage` | ubuntu-22.04 | `Uni2-ModSprites-Addon-<version>-x86_64.AppImage` (editor GTK 3 + CLI + audit + MCP) |
| `windows-exe` | windows-latest | `Uni2-ModSprites-Addon-<version>-windows-x64.zip` (`uni2-sprite-editor.exe`, `uni2-sprite.exe`, `uni2-sprite-audit.exe`, servidores MCP, docs) |
| `mod` | windows-latest | `Uni2-ModSprites-Addon-<version>-mod.zip` (add-on híbrido `UNI2-IM/Addons/Uni2-ModSprites-Addon/` + `UNI2-IM/Palettes` ensambladas + `BUILD_INFO.json`) |
| `release` | ubuntu-latest | GitHub **pre-release** con los tres assets y `SHA256SUMS.txt` (marcada como pre-release, no como latest) |

Para publicar un release:

```bash
git tag v0.1.0
git push origin v0.1.0
```

O ejecute **Build and Release** manualmente desde la pestaña Actions y opcionalmente indique una etiqueta (por
ejemplo `v0.1.0`) en el campo `tag`; déjelo vacío para solo generar los artefactos. Los releases publicados se
marcan siempre como **pre-release** (no latest) mientras el proyecto esté en pruebas. `ci.yml` compila y prueba
Linux/Windows en cada push y pull request, compila el add-on Win32 en Windows y verifica la DLL, y genera el
AppImage en Linux.

## Instalar el Mod en el juego

1. Asegúrese de que UNI2-IM ya está instalado en la carpeta del juego (donde está `uni2.exe`) y de que su API de
   add-on v7 está disponible. Haga una copia de seguridad de `UNI2-IM/` antes de instalar contenido personalizado.
2. Extraiga el zip del Mod en ese directorio, fusionando carpetas. Añade
   `UNI2-IM/Addons/Uni2-ModSprites-Addon/` y `UNI2-IM/Palettes/`; no sobrescribe binarios de UNI2-IM.
3. Inicie el juego. UNI2-IM carga el add-on automáticamente; la DLL escanea `UNI2-IM/Palettes/`, escribe
   `catalog.json` junto a ella e instala el paquete de variación seleccionado para cada personaje en
   `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` (además del `UNI2-IM/Mods/data/chrNNN/chrNNN.pal` sintetizado cuando el
   paquete declara `palette.pal`). El watcher de archivos de UNI2-IM detecta entonces el override.
4. Abra las tarjetas del launcher `F1 -> Mod` y la ventana **Sprite Variations**. Elija una variación por personaje
   con **Usar**, limpie una con **Usar ninguna (original)**, o use **Automático** (aplica solo cuando existe
   exactamente un paquete válido por personaje) / **Ninguna** (todos originales). **Activar variaciones de sprites**
   activa/desactiva el add-on, y **Actualizar paquetes** vuelve a escanear `Palettes/` tras instalar o quitar un
   paquete.
5. El menú escribe `Enabled` / `Variation` en `Addon.uni2-modsprites-addon` (la tabla de configuración también
   funciona directamente) y crea `apply.request` / `rescan.request` / `diagnostics.request`; el callback nativo
   `OnFrame` las observa cada ~400 ms y aplica el cambio en vivo, sin reiniciar el juego. Con `Variation` vacío, el
   paquete de un personaje se aplica automáticamente solo cuando existe exactamente un paquete válido para ese
   personaje; para varios paquetes funcionan selectores como `Vatista/MyVariation`, `Vatista/variant-id` o un
   nombre único de variación, con varios selectores separados por `,`, `;` o `|`. Si el personaje ya está cargado,
   recárguelo o vuelva a entrar en training/versus para leer el nuevo `.cg`/`.pal`. El botón **Diagnostics**
   solicita una exportación en segundo plano en
   `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`; el juego sigue respondiendo
   mientras se ejecuta, y el log/toast informa el inicio y la finalización.
6. El par `.cg`/`.pal` se carga cuando el personaje se carga en la selección de personajes. Desmarcar **Activar
   variaciones de sprites** o elegir **Usar ninguna (original)** / **Ninguna** hace que el add-on elimine solo los
   archivos de override `.cg`/`.pal` que él mismo instaló y registró en `state.json`.
7. Instale solo paquetes Type B de confianza: el add-on materializa cualquier `.cg` válido y la paleta declarada
   que contenga un paquete.

El add-on no añade entradas a la lista **Palettes** del juego. Instala el override de sprites `.cg` seleccionado y,
cuando el paquete incluye una paleta válida, el override `.pal` de batalla sintetizado en
`Mods/data/chrNNN/chrNNN.pal`; las paletas `_csel` y `_coloredit` nunca se tocan. Cada variación válida tiene
también un botón **Diagnostics** que solicita una exportación en segundo plano de una carpeta de diagnósticos en
`UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`.

## Lista de verificación manual en el juego

Use esta lista tras instalar un Mod compilado con su propio paquete de variación:

1. Compile u obtenga el Mod (`Uni2-ModSprites-Addon-<version>-mod.zip` del workflow de release, o una salida local
   de `tools/build_mod.ps1` con su paquete en `inbox/`).
2. Haga una copia de seguridad de la carpeta del juego (directorio de `uni2.exe`) y especialmente de `UNI2-IM/`.
3. Extraiga el Mod en la carpeta del juego, fusionando directorios. Confirme que
   `UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}` existe, que el paquete existe
   en `UNI2-IM/Palettes/<CharacterFolder>/<VariationName>/`, y que `BUILD_INFO.json` lista ambos.
4. Inicie el juego. Revise en el log de UNI2-IM la línea de inicialización `Uni2-ModSprites-Addon:` y el mensaje
   `active variations: ...` (o `ready; no variation packages are active`). Abra `F1 -> Mod -> Sprite Variations`;
   confirme que el paquete aparece y que el botón **Usar** lo aplica sin reiniciar el juego.
5. Confirme que `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` existe y coincide con el SHA-256 de `sprites/chrNNN.cg` del
   paquete, que `UNI2-IM/Addons/Uni2-ModSprites-Addon/state.json` lo registra y (cuando el paquete declara
   `palette.pal`) que `UNI2-IM/Mods/data/chrNNN/chrNNN.pal` existe con 133136 bytes y también está registrado.
6. Seleccione el personaje en training/versus y verifique que los sprites editados se renderizan como se espera
   (píxeles en las poses editadas), transparencia fuera de los sprites intacta, animación normal y otros personajes
   sin afectar.
7. Use el menú para cambiar a otro paquete (o **Usar ninguna (original)**) y verifique que el hash del
   `Mods/data/chrNNN/chrNNN.cg` gestionado cambia o el archivo se elimina sin reiniciar; recargue el personaje para
   ver el cambio.
8. Desmarque **Activar variaciones de sprites** (o defina `Enabled = false`) y verifique que el
   `Mods/data/chrNNN/chrNNN.cg` gestionado se elimina y vuelve el personaje original tras recargarlo.
9. Pruebe la actualización de paquetes: añada o quite un paquete en `Palettes/`, pulse **Actualizar paquetes** y
   confirme que la lista del menú se actualiza desde el `catalog.json` regenerado.
10. Pruebe la protección contra sobrescritura: coloque un `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` (o `.pal`) no
    relacionado antes de iniciar y verifique que el add-on registra que no está gestionado, omite el par
    (`skipped == 2`) y lo deja intacto.
11. Pruebe P1 vs P2: seleccione el mismo personaje para ambos jugadores y registre el comportamiento real (limitación
    esperada: un `.cg` por personaje, el override instalado es compartido).
12. Registre resultados y capturas fuera del repositorio; actualice
    [CHARACTER_COMPATIBILITY.md](CHARACTER_COMPATIBILITY.md) solo para entradas realmente validadas.
13. Pulse **Diagnostics** para una variación válida y confirme que el juego sigue respondiendo (sin frames
    congelados mientras la exportación se ejecuta en segundo plano), que el log del add-on registra inicio y
    finalización, y que `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/` contiene el
    `.pal` de diagnóstico, gráfico de índices usados, vista general de sprites, `masks/`, CSV de conteos,
    `layout.json`, `manifest.json` y `README.txt`. Confirme que `diagnostics.request` se consume y que un segundo
    clic durante una exportación se ignora con un aviso. El botón del menú/ruta de exportación en segundo plano
    está **En investigación** hasta comprobarse manualmente en el juego real.

Limitaciones conocidas a observar durante la prueba:

- Los sprites fuera del conjunto editado conservan el arte original.
- Los píxeles fuera de los spans almacenados no pueden modificarse; el arte debe caber en los sprites existentes.
- El add-on aplica un `.cg` (y `.pal` opcional emparejado) por personaje; P1/P2 no pueden usar variaciones de
  sprite distintas del mismo personaje simultáneamente.
- El override de paleta afecta solo a la paleta de batalla `Mods/data/chrNNN/chrNNN.pal`; las paletas
  `_csel`/`_coloredit` no cambian. La captura de la paleta en el juego, el botón Diagnostics y la exportación de
  diagnósticos en segundo plano sin bloquear el juego siguen en investigación hasta su verificación manual.
- `.ha6` / `.pat` no se tocan; los nombres de animación siguen siendo vistas previas Shift-JIS.
- Los cambios de selección se aplican en vivo por el add-on, pero el archivo `.cg` se lee cuando se carga el
  personaje; recargue el personaje (o vuelva a entrar en training/versus) tras cambiar si ya estaba cargado.

El comportamiento de la integración y el estado honesto de validación están en
[PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md).

## Solución de problemas

| Síntoma | Causa / solución |
|---|---|
| aviso `no variation packages found` | `inbox/` está vacío o solo tiene el README. Es válido para un Mod base; añada paquetes o pase `--variants`. |
| `add-on directory not found` / DLL ausente | Compile el add-on Win32 (objetivo `uni2_modsprites_addon` o `tools/build_mod.ps1`) y pase `--addon-dir` / `-DUNI2_MOD_ADDON_DIR`. |
| `asset SHA-256 mismatch` | El paquete se copió de forma incompleta o se modificó tras la compilación. Recompile el paquete con `uni2-sprite build`. |
| `unexpected file in package` | Un paquete formato 2 contiene solo `manifest.json`, `sprites/chrNNN.cg` y `palette.pal` opcional; se rechaza cualquier `.png` o archivo extra. Los paquetes heredados formato 1 también pueden contener los `sprites/*.png` editados listados por el manifiesto. Quite archivos sobrantes. |
| `asset target must be ...cg` | El add-on nativo solo admite overrides de sprites `.cg`; recompile el paquete Type B sin destinos `.pat`. |
| Errores de `palette` en el manifiesto / paquete inválido | `manifest.palette.path` debe ser exactamente `palette.pal`, coincidir con el tamaño/SHA-256 declarados y analizarse como `.pal`. Recompile el paquete. |
| `variations already staged and skipped` | La carpeta de salida ya contiene la variación. Use `--overwrite` / `-Overwrite` / `-DUNI2_MOD_OVERWRITE=ON`. |
| Add-on no cargado / error de versión de API | Confirme que UNI2-IM está instalado y usa la API de add-on v7, y que existen `UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}`. Revise el log de UNI2-IM; un error Lua en `menu.lua` también impide cargar la DLL nativa porque es el script de entrada del add-on. |
| La ventana Sprite Variations dice que el catálogo no está disponible | Confirme que `Uni2ModSpritesAddon.dll` se cargó (el menú reintenta leer `catalog.json` cada 2 s) y pulse **Actualizar paquetes** para pedir un nuevo escaneo. |
| El personaje sigue original tras iniciar o seleccionar | Confirme que hay un paquete válido en `UNI2-IM/Palettes/<Character>/<Variation>/`, revise en el menú/`catalog.json` y en el log del add-on la variación seleccionada/activa, asegure que ningún `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` o `.pal` no gestionado bloqueó la instalación (`skipped == 2`), y recargue el personaje tras cambiar. |
| El personaje se renderiza con colores originales tras seleccionar un paquete con paleta | Confirme que el paquete declara un `palette.pal` válido, que `Mods/data/chrNNN/chrNNN.pal` existe con 133136 bytes, que ningún `.cg`/`.pal` no gestionado bloqueó el par y recargue el personaje. La captura de la paleta en el juego está en investigación aquí. |
| El botón Diagnostics no generó carpeta | Confirme que `Uni2ModSpritesAddon.dll` se cargó, revise en el log del add-on las líneas de inicio y finalización (o error) de la exportación en segundo plano y la carpeta en `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`; `diagnostics.request` se consume de inmediato y la carpeta aparece cuando termina el hilo (varios segundos para paquetes grandes). |
| La exportación de diagnósticos dice que ya está en ejecución | Solo se ejecuta una exportación a la vez; espere el toast/línea de log de finalización antes de pulsar **Diagnostics** de nuevo. |
