> Documento en español (es). La versión canónica en inglés está en [../BUILDING.md](../BUILDING.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Compilación

Uni2-ModSprites-Addon es un proyecto C++17/CMake. El núcleo, la CLI, la herramienta de auditoría y los servidores MCP se compilan en cualquier entorno donde estén disponibles CMake, un compilador de C++17 y Python 3 (opcional, para `uni2-mod`). El editor de escritorio tiene dos frontends: GTK 3 en Linux y Win32/GDI en Windows.

## Requisitos

| Componente | Linux | Windows |
|---|---|---|
| Compilador | GCC o Clang con C++17 | MSVC 2019+ (x86/x64) o MinGW i686 |
| Sistema de compilación | CMake ≥ 3.16, Ninja o Make | CMake ≥ 3.16, generador de Visual Studio |
| UI del editor | archivos de desarrollo de `gtk+-3.0` (`libgtk-3-dev`, pkg-config) | bibliotecas de Win32 (gdi32, comctl32, comdlg32, ole32, shell32, uuid) |
| Opcional | Python 3 (ensamblaje del mod, scripts), herramientas de `tests/integration` | Python 3 |
| Pruebas | CTest (se compila automáticamente cuando no se compila de forma cruzada) | CTest |
| AppImage | `packaging/build_appimage.sh`, curl, linuxdeploy, appimagetool | — |
| Compilación del Mod | cross-build del add-on Win32 (MinGW i686) + ensamblaje (`tools/assemble_mod.py`) | herramientas de Visual Studio C++ x86, Python 3, CMake |

Los códigos de terceros están incluidos en el repositorio (vendored): `lodepng` y Lua 5.4. Lua se puede deshabilitar con `-DUNI2_SPRITE_ENABLE_LUA=OFF`.

## Linux

```bash
sudo apt-get install build-essential cmake ninja-build pkg-config libgtk-3-dev python3
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/uni2-sprite --help
./build/uni2-sprite-editor
```

Si falta GTK 3, CMake muestra una advertencia y omite `uni2-sprite-editor` mientras sigue compilando la CLI, la herramienta de auditoría, los servidores MCP y las bibliotecas. Sin Lua, los comandos/herramientas de automatización informan la característica como no disponible.

### Pruebas

`ctest` ejecuta tres conjuntos de pruebas:

1. `unit` — formatos, round-trip de imágenes, reglas de proyecto/importación, Lua, modelo del editor y la lógica del
   add-on híbrido (`addon_apply_variation`, `addon_catalog_and_none_selector`, `addon_menu_lua_contract`: selección
   de paquetes, catálogo, overrides gestionados, protección de archivos no gestionados y comportamiento del menú Lua).
2. `integration` — pruebas de extremo a extremo de proyecto, reconstrucción y paquetes sobre fixtures sintéticos.
3. `mcp` — servidor de herramientas JSON-RPC (esquemas, framing, herramientas, registro de auditoría, sandbox, manejo de errores).

Las pruebas usan fixtures sintéticos en `tests/fixtures/synthetic/` (regenérelos con
`python3 tests/fixtures/make_fixtures.py tests/fixtures/synthetic`). No se necesitan archivos del juego.

### AppImage

`packaging/build_appimage.sh [BUILD_DIR] [OUTPUT_DIR]` empaqueta el editor GTK 3 junto con `uni2-sprite`,
`uni2-sprite-audit`, `uni2-mcp` y los servidores por dominio en un único AppImage. El script descarga linuxdeploy, el
plugin GTK de linuxdeploy y appimagetool en un directorio de caché la primera vez que se usa; los flujos de trabajo de release/CI lo ejecutan en
Ubuntu 22.04. Véanse `packaging/uni2-modsprites-addon.desktop`, el despachador `packaging/AppRun` y el icono generado.

El AppImage abre el editor sin argumentos y también ejecuta directamente la CLI, la herramienta de auditoría y los
servidores MCP incluidos (el despachador carga el entorno empaquetado sin extraer):

```bash
./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage              # editor GTK 3
./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage cli --help   # uni2-sprite
./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage audit --help # uni2-sprite-audit
./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage mcp --list-tools
./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage uni2-mcp-variations --list-tools
./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage --help       # uso del despachador

# AppDir completo (también expone usr/share/doc/uni2-modsprites-addon/{docs,skills,knowledge,characters})
./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage --appimage-extract
```

El AppImage usa el editor GTK en modo oscuro de forma predeterminada cuando el escritorio no informa preferencia
de esquema de colores; use `Ver -> Modo oscuro` o `UNI2_UI_THEME=dark|light` para cambiarlo (véase [EDITOR_GUIDE.md](EDITOR_GUIDE.md)).

### Paquetes de scripts (Linux y Windows)

El flujo de trabajo de release también publica archivos autónomos solo de scripts:
`Uni2-ModSprites-Addon-<version>-scripts-linux.zip` y `Uni2-ModSprites-Addon-<version>-scripts-windows.zip`.
Contienen `scripts/linux/*.sh` o `scripts/windows/*.ps1`, los ejemplos Lua de solo lectura compartidos de
`scripts/lua/`, el README de la plataforma y `LICENSE`; sin binarios ni archivos del juego. Los wrappers reenvían los
argumentos a `uni2-sprite` / `uni2-sprite.exe` (los wrappers Linux también llaman al AppImage con `cli`) y localizan
la herramienta mediante `UNI2_SPRITE`, `UNI2_APPIMAGE`, el directorio de los scripts/padre o `PATH`. Tareas de
ejemplo: importación de personaje, paleta info/set/reset, exportación/importación de bundle, exportación de
diagnósticos, construcción/validación/instalación de variación, listado de paquetes y `lua run` con los ejemplos
incluidos. Véase [scripts/README.md](../../scripts/README.md), `scripts/linux/README.md` y `scripts/windows/README.md`.

Compile ambos localmente con:

```bash
python3 tools/assemble_scripts.py --platform linux --out dist
python3 tools/assemble_scripts.py --platform windows --out dist
```

La CI prueba los wrappers Bash contra un proyecto sintético y los wrappers PowerShell en Windows; el flujo de trabajo
de release sube los zips junto con los artefactos de Windows y Linux.

## Windows (MSVC, recomendado)

```powershell
cmake -S . -B build -A x64 -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
build\Release\uni2-sprite.exe --help
build\Release\uni2-sprite-editor.exe
```

Esto produce `uni2-sprite-editor.exe` (GUI Win32/GDI, `file name` `uni2-sprite-editor.exe`), `uni2-sprite.exe`,
`uni2-sprite-audit.exe`, `uni2-mcp.exe` y los once servidores `uni2-mcp-<domain>.exe`. La configuración x64 omite el
objetivo `uni2_modsprites_addon` porque el add-on de UNI2-IM es una DLL PE32 exclusiva de x86; compílalo por separado
con `-A Win32` (vea [MOD_BUILDING.md](MOD_BUILDING.md)). El flujo de trabajo `Release` de GitHub Actions empaqueta
estos en `Uni2-ModSprites-Addon-<version>-windows-x64.zip`.

### Compilación cruzada de Windows con MinGW i686

Para compilar de forma cruzada ejecutables PE de 32 bits desde Linux, se incluye `cmake/toolchain-mingw-i686.cmake`. Ejemplo
con una cadena de herramientas MinGW i686 (GCC/G++ más windres):

```bash
cmake -S . -B build-windows -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw-i686.cmake \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-windows
```

La compilación cruzada produce herramientas de consola PE32 y un editor GUI de Win32 (`uni2-sprite-editor.exe`) con las pruebas omitidas.
Los binarios compilados de forma cruzada localmente no se han ejecutado en Windows; el trabajo de CI con MSVC es la comprobación de referencia
del tiempo de ejecución. La ruta de Win32 también funciona con MSVC.

## Compilación del Mod

Véase [MOD_BUILDING.md](MOD_BUILDING.md):

- `cmake --build build --target uni2-mod` compila el add-on híbrido cuando el objetivo `uni2_modsprites_addon` está
  disponible (configuración Windows/x86 de 32 bits) o usa `-DUNI2_MOD_ADDON_DIR=<staged dir>`, y después ensambla
  paquetes desde `inbox/` con `tools/assemble_mod.py`.
- `tools/build_mod.ps1` compila la DLL del add-on Win32 (`addon.ini`, `menu.lua`, DLL), la verifica con
  `tools/verify_addon.py` y ensambla el Mod completo en Windows.
- `.github/workflows/release.yml` compila el paquete `.exe` de Windows, el AppImage de Linux y el Mod, y los publica
  como un GitHub Release en las etiquetas `v*`.

## Otras opciones de compilación

| Opción de CMake | Valor predeterminado | Efecto |
|---|---|---|
| `UNI2_SPRITE_BUILD_GUI` | `ON` | compila el frontend de escritorio (GTK 3 / Win32) |
| `UNI2_SPRITE_BUILD_TESTS` | `ON` | compila los objetivos de CTest en compilaciones nativas |
| `UNI2_SPRITE_ENABLE_LUA` | `ON` | incrusta la automatización Lua 5.4 en sandbox |
| `UNI2_MOD_INBOX` | `<repo>/inbox` | carpeta de inbox para `uni2-mod` |
| `UNI2_MOD_OUTPUT` | `<build>/mod/Uni2-ModSprites-Addon` | carpeta de salida del Mod |
| `UNI2_MOD_VARIANTS` | vacío | ruta de paquete adicional para `uni2-mod` |
| `UNI2_MOD_ADDON_DIR` | vacío | directorio preparado del add-on (`addon.ini`, `menu.lua`, `Uni2ModSpritesAddon.dll`) para `uni2-mod` |
| `UNI2_MOD_OVERWRITE` | `OFF` | reemplaza las variaciones existentes en la salida del Mod |

Ejemplo de compilación mínima (solo CLI + MCP):

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DUNI2_SPRITE_BUILD_GUI=OFF -DUNI2_SPRITE_BUILD_TESTS=OFF
cmake --build build
```

## Diseño instalado

`cmake --install build --prefix <prefix>` instala `uni2-sprite`, `uni2-sprite-audit`, `uni2-mcp`, los servidores por dominio
y (si se compiló) `uni2-sprite-editor` en `<prefix>/bin`.

## Añadir la identidad de la fuente

El nombre del proyecto es **Uni2-ModSprites-Addon** (CMake `project(Uni2-ModSprites-Addon)`, `kProjectName` en
`src/core/include/sprite/Version.h`, cadena de generador en los archivos JSON). Los nombres de los ejecutables permanecen `uni2-sprite`,
`uni2-sprite-editor`, `uni2-sprite-audit` y `uni2-mcp*` por compatibilidad con la línea de comandos. Autor: **MrWest**.
