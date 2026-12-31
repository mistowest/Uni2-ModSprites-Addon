# Uni2-ModSprites-Addon

**Autor: MrWest** · [English](README.md) · [Português (pt-BR)](README.pt-BR.md) · [Español](README.es.md)

Editor de escritorio de sprites, núcleo C++ headless, CLI, servidores MCP y herramientas de Mod para UNI2-IM
orientados a los sprites de batalla de **UNDER NIGHT IN-BIRTH II Sys:Celes** (`chrNNN.cg`), con edición real de
píxeles, reconstrucción sin pérdidas y paquetes Tipo B de variación de sprites para
[UNI2-Improvement-Mod](https://github.com/Zanaylo/UNI2-Improvement-Mod) (UNI2-IM).

El proyecto edita **píxeles indexados reales dentro de archivos `.cg`**: un sombrero, cambio de vestuario o
recoloreado se pinta en los propios píxeles del sprite y se reconstruye en un paquete `.cg`.

> **Estado:** La Fase 1 (formatos, proyectos, reconstrucción, editor, CLI, paquetes Tipo B), la Fase 2
> (auditoría de 28 personajes, base de conocimiento, servidores MCP, Skills, documentación en inglés/pt-BR/es) y los
> flujos de transferencia (importación directa de la carpeta del juego y bundles PNG editables) están
> implementados y cubiertos por pruebas automatizadas. Las builds MSVC de las herramientas de Windows y del Mod se
> producen en GitHub Actions; **la validación dentro del juego de variaciones de sprites/paletas no se ha
> realizado** (estado *En investigación*). PAL Color Studio está especificado y **planificado**, no implementado;
> solo existen las primitivas de paleta del proyecto. Vea [docs/es/ROADMAP.md](docs/es/ROADMAP.md) para el estado
> honesto por área.

No se incluyen archivos del juego, sprites extraídos ni binarios propietarios en este repositorio.

## Características

- **Formatos** (C++17, sin dependencia del juego): parser/escritor `.cg` (BMP Cutter3), lector de `.pal` stock y
  UNI2-IM y escritor de contenedor personalizado, parsers de solo lectura `.pat` y `.ha6`.
- **Proyectos**: copian los originales con SHA-256, extraen sprites compatibles a PNG indexado de 8 bits +
  metadatos JSON, guardan las ediciones separadas de los originales y validan la integridad antes de cada
  escritura/empaquetado.
- **Edición**: flujo de PNG indexado que preserva índices; la importación rechaza cambios de dimensión, píxeles
  fuera de los spans y colores RGBA ambiguos; comparación original/modificado; reversión; ida y vuelta con editor
  externo.
- **Reconstrucción**: sobrescribe solo los bytes de los spans de píxeles editados en una copia del `.cg` original,
  vuelve a analizar y verifica, con ida y vuelta de segunda pasada; cero ediciones significa salida idéntica byte a
  byte. Los archivos `.ha6`, `.pat` y los datos de gameplay nunca se modifican.
- **Importación del juego y bundles editables**: descubre carpetas de personaje en una instalación local del juego o
  en el árbol `UNI2-IM/Packs` (solo lectura) y las importa a un proyecto nuevo; exporta bundles PNG
  editables (`directory`, `.zip`, `.tar`, `.tar.gz`/`.tgz`) con `manifest.json` y hashes, valida cada
  sprite/regla en modo solo lectura (`bundle validate` / `bundle_validate`), los inspecciona y reimporta PNG
  editados de forma transaccional con dry-run y protecciones de sobrescritura. La importación captura un
  `palette/palette.pal` declarado o una paleta consistente de los PNG indexados y cambia la paleta del proyecto a
  ella (`palette_applied`); las discrepancias se rechazan como `palette_mismatch` / `palette_inconsistent`.
- **Paquetes de variación (Tipo B)**: manifiesto formato 2 — `manifest.json` (`uni2-sprite-variant`) + `chrNNN.cg`
  reconstruido + `palette.pal` opcional, con metadatos de sprites, flags de seguridad, lista de destinos permitidos
  y hashes; validados antes de instalar/preparar en `UNI2-IM/Packs/ModSprites/<Personaje>/<Variación>/` con la paleta
  generada en `UNI2-IM/Palettes/<Personaje>/<Variación>.pal`. Los paquetes opcionales derivados `csel`/`ava` (cuando
  hay plantillas originales) se validan con hash/tamaño. Los paquetes heredados formato 1 (con PNG editados) siguen
  siendo legibles y `tools/assemble_mod.py` los compila al formato 2.
- **Exportación de diagnósticos**: `uni2-sprite diagnostics export` / MCP `diagnostics_export` (y el botón
  **Diagnostics** del add-on) escriben un paquete genérico de diagnósticos orientado a IA para cualquier personaje:
  `.pal` de diagnóstico contado, mapa de índices usados, vista general de sprites, máscaras 1-bit por índice, CSV
  de conteo de índices, `layout.json`, `manifest.json` y un README localizado. Vea
  [docs/es/DIAGNOSTICS_EXPORT.md](docs/es/DIAGNOSTICS_EXPORT.md).
- **Editor de escritorio**: GTK 3 en Linux, Win32/GDI en Windows; inglés por defecto con
  `UNI2_UI_LANG=en|pt-BR|es` (o fallback por locale) y `Ver -> Modo oscuro` / `UNI2_UI_THEME=dark|light` en GTK.
  Crear/abrir proyecto, lista de sprites con miniaturas, zoom, fondos, comparación, panel de paleta indexada,
  herramientas de píxel, editor externo, validar, construir/instalar paquete.
- **CLI**: `uni2-sprite` (comandos de proyecto, sprite, paleta, paquete, juego, bundle, diagnostics y Lua) y
  `uni2-sprite-audit`.
- **Servidores MCP**: `uni2-mcp` más once binarios por dominio (`uni2-mcp-{projects,formats,sprites,animations,
  palettes,reconstruction,characters,variations,bundles,scripts,knowledge}`), **51 herramientas validadas por
  esquema** en 11 dominios, JSON-RPC 2.0 sobre stdio (framing por salto de línea o `Content-Length`), registro de
  auditoría y protecciones de escritura.
- **Automatización Lua**: Lua 5.4 de solo lectura en sandbox (`app.*`, `log`, `fail`, límites; sin
  `os`/`io`/`package`/`debug`).
- **Add-on híbrido de UNI2-IM**: `addon.ini` + `menu.lua` (UI Lua) + `Uni2ModSpritesAddon.dll` (API de add-ons v7)
  escanean `UNI2-IM/Packs/ModSprites/<Personaje>/<Variación>/` en un hilo de trabajo propio, validan paquetes Tipo B
  (archivo de batalla + `csel`/`ava` opcionales) y generan una `<Variación>.pal` seleccionable por paquete válido en
  `UNI2-IM/Palettes/<Personaje>/` sin sobrescribir paletas no relacionadas. Elegir esa paleta generada en el menú
  normal de paletas del juego activa la variación para ese lado; en batalla el add-on intercambia el `chrNNN.cg`
  correspondiente en memoria mediante un **shadow palette owner** por lado (P1 y P2 pueden usar variaciones distintas
  del mismo personaje) y nunca escribe `.cg` en `UNI2-IM/Mods/`. Selección, selección de personaje, lobby y vista
  previa del picker siempre muestran los sprites originales; las paletas stock/ajenas mantienen el archivo original,
  y las paletas generadas se suprimen del intercambio online de paleta/lobby. La ventana **Sprite Variations —
  Status** (`F1 -> Mod`) es una vista de solo lectura de estado/diagnósticos de paquetes, estado/colisiones de
  paletas, contadores de hooks y batalla, estado de precarga/shadow owner por variante, selección local y último
  informe de aplicación; tiene toggle **Enabled**, **Refresh packages** y un botón **Diagnostics** por variación
  (`diagnostics.request`) exportado en un hilo de diagnósticos en segundo plano de baja prioridad. Las solicitudes se
  aplican en vivo sin reiniciar el juego. Probado por unidad/contrato/smoke y verificado por PE; carga dentro del
  juego real, hooks de paleta, renderizado del shadow owner y supresión online pendientes de verificación manual.
- **Build del Mod**: `tools/assemble_mod.py`, objetivo CMake `uni2-mod`, `tools/build_mod.ps1` y flujo `inbox/`:
  coloque paquetes de personaje validados en `inbox/` y construya la carpeta/zip del Mod con el add-on híbrido en
  `UNI2-IM/Addons/Uni2-ModSprites-Addon/` sin tocar `data/` del juego.
- **Capa de IA**: base de conocimiento (`knowledge/index.json`, 80 hechos clasificados), documentación por personaje
  (`characters/`, 28 personajes × 7 documentos × en/pt-BR/es), **47 Skills** (`skills/`), configs de cliente MCP
  (`docs/mcp/`) y flujos de trabajo de extremo a extremo.
- **Documentación**: inglés por defecto con versiones completas en `pt-BR` y `es` bajo `docs/pt-BR/` y `docs/es/`.

## Descarga / releases

GitHub Actions (`.github/workflows/release.yml`) compila y adjunta en etiquetas `v*` (o ejecución manual):

- **Paquete Windows `.exe`** (`Uni2-ModSprites-Addon-<version>-windows-x64.zip`): editor, CLI, herramienta de
  auditoría, servidores MCP y documentación.
- **AppImage Linux** (`Uni2-ModSprites-Addon-<version>-x86_64.AppImage`): editor GTK 3 (oscuro por defecto cuando el
  escritorio no informa preferencia de esquema de colores, con `Ver -> Modo oscuro`), además de CLI, auditoría y
  MCP. El despachador los ejecuta sin extraer: `cli`, `audit`, `mcp`, cualquier herramienta `uni2-*`, o sin argumento
  para abrir el editor.
- **Paquetes de scripts** (`Uni2-ModSprites-Addon-<version>-scripts-linux.zip` y
  `Uni2-ModSprites-Addon-<version>-scripts-windows.zip`): wrappers Bash/PowerShell listos para el CLI (importación de
  personaje, paletas, bundles, diagnósticos, paquetes de variación, ejemplos de Lua en sandbox), ejemplos Lua de solo
  lectura, README y LICENSE. Apúntelos al AppImage/binario con `UNI2_APPIMAGE`/`UNI2_SPRITE` o colóquelos en la
  misma carpeta; véase [scripts/README.md](scripts/README.md).
- **Mod** (`Uni2-ModSprites-Addon-<version>-mod.zip`): add-on híbrido de UNI2-IM
  (`UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}`) más paquetes Tipo B
  ensamblados; añada sus propios paquetes mediante `inbox/` o compile localmente con `tools/build_mod.ps1`.

Los recursos del release incluyen `SHA256SUMS.txt`. Los workflows se ejecutan en GitHub cuando el mantenedor hace
push; no se publica nada desde el entorno de desarrollo.

## Inicio rápido (Linux)

```bash
sudo apt-get install build-essential cmake ninja-build pkg-config libgtk-3-dev python3
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure

# CLI
./build/uni2-sprite --help
./build/uni2-sprite project create --name "My Project" \
  --cg /path/to/chr007.cg --pal /path/to/chr007.pal --pat /path/to/chr007.pat \
  --ha6 /path/to/chr007.ha6 --out /tmp/my-project
./build/uni2-sprite extract --project /tmp/my-project
./build/uni2-sprite export --project /tmp/my-project --id 8 --out sprite8.png --indexed
./build/uni2-sprite import --project /tmp/my-project --id 8 --png edited8.png
./build/uni2-sprite validate --project /tmp/my-project

# Descubrimiento/importación de la carpeta del juego y bundles editables
./build/uni2-sprite game list --root /path/to/game --hashes
./build/uni2-sprite game import --root /path/to/game --character chr007 --out /tmp/character-project
./build/uni2-sprite bundle export --project /tmp/character-project --out /tmp/character-bundle.zip --format zip
./build/uni2-sprite bundle inspect --bundle /tmp/character-bundle.zip
./build/uni2-sprite bundle import --project /tmp/character-project --bundle /tmp/character-bundle.zip --dry-run

# Exportación de diagnósticos (CLI; también mediante MCP diagnostics_export y el menú del add-on)
./build/uni2-sprite diagnostics export --project /tmp/character-project --out /tmp/character-diagnostics --lang es

# Editor de escritorio (UNI2_UI_LANG=pt-BR o es para interfaz localizada)
./build/uni2-sprite-editor

# MCP (JSON-RPC sobre stdio delimitado por salto de línea; vea docs/es/MCP_INSTALLATION.md)
./build/uni2-mcp --list-tools

# Despachador del AppImage de release (sin argumentos abre el editor; sin extraer)
./Uni2-ModSprites-Addon-<version>-x86_64.AppImage --help
./Uni2-ModSprites-Addon-<version>-x86_64.AppImage cli --help
./Uni2-ModSprites-Addon-<version>-x86_64.AppImage mcp --list-tools
./Uni2-ModSprites-Addon-<version>-x86_64.AppImage --appimage-extract  # docs/skills en squashfs-root/usr/share/doc/
```

La build Windows (MSVC), el cross-build MinGW y la build del Mod están documentados en
[docs/es/BUILDING.md](docs/es/BUILDING.md) y [docs/es/MOD_BUILDING.md](docs/es/MOD_BUILDING.md).

## Estructura del repositorio

```
src/core/            sistema de archivos, SHA-256, JSON, versión
src/formats/         parsers y escritores .cg, .pal, .pat, .ha6
src/image/           PNG indexado/RGBA, renderizado de checker/fondo, escala
src/extraction/      catálogo de sprites, referencias de animación, estadísticas
src/reconstruction/  reconstrucción in-place del .cg + validación
src/project/         layout del proyecto, extracción, importaciones, ediciones, validación
src/integration/     paquetes Tipo B de variación (build/validate/install/list)
src/bundles/         importación de la carpeta del juego + exportación/inspección/importación de bundles PNG editables
src/diagnostics/     exportación genérica de diagnósticos de índices de paleta orientada a IA
src/editor/          EditorModel, frontend GTK 3, frontend Win32/GDI, localización UiText
src/lua/             automatización Lua 5.4 en sandbox
src/mcp/             servidor MCP stdio, registro, 11 dominios de herramientas
src/cli/             uni2-sprite y uni2-sprite-audit
src/addon/           add-on híbrido de UNI2-IM: menu.lua + DLL nativa (API v7) + manifiesto addon.ini
tests/               pruebas de unidad, integración, MCP y fixtures sintéticas
third_party/         lodepng, Lua 5.4 (licencias en THIRD_PARTY_NOTICES.md)
docs/                documentación (en) + docs/pt-BR + docs/es + configs docs/mcp
knowledge/           base de conocimiento compartida (hechos con clasificación y fuente)
characters/          28 personajes × 7 documentos (en, pt-BR, es)
skills/              biblioteca de Skills (general, workflows, characters, palettes)
mcp/                 esquemas, notas de servidor y notas de herramienta
tools/               generadores, ensambladores y validadores del repositorio
scripts/             scripts locales de verificación (Linux/macOS y Windows)
packaging/           script AppImage, archivo desktop, icono generado
inbox/               coloque paquetes Tipo B válidos aquí para la build del Mod
```

## Documentación

La versión canónica en inglés está en [README.md](README.md) y en [docs/](docs/). Documentación localizada:

| Documento | Contenido |
|---|---|
| [ARCHITECTURE.md](docs/es/ARCHITECTURE.md) | capas, flujo de datos, mapa de módulos |
| [TECHNICAL_DECISIONS.md](docs/es/TECHNICAL_DECISIONS.md) | decisiones y alternativas rechazadas |
| [FORMAT_SUPPORT.md](docs/es/FORMAT_SUPPORT.md) | matriz de soporte `.cg/.pal/.pat/.ha6` |
| [SPRITE_EXTRACTION.md](docs/es/SPRITE_EXTRACTION.md) | pipeline de extracción |
| [SPRITE_RECONSTRUCTION.md](docs/es/SPRITE_RECONSTRUCTION.md) | reconstrucción y reglas de seguridad |
| [PALETTE_INTEGRATION.md](docs/es/PALETTE_INTEGRATION.md) | formatos de paleta, paletas generadas, shadow owners de batalla e integración mediante add-on híbrido de UNI2-IM |
| [PALETTE_STUDIO.md](docs/es/PALETTE_STUDIO.md) | PAL Color Studio planificado y brechas actuales |
| [EDITOR_GUIDE.md](docs/es/EDITOR_GUIDE.md) | uso del editor de escritorio |
| [PROJECT_FORMAT.md](docs/es/PROJECT_FORMAT.md) | formato del directorio de proyecto |
| [BUNDLE_TRANSFER.md](docs/es/BUNDLE_TRANSFER.md) | descubrimiento/importación de la carpeta del juego, bundles PNG editables y validación de solo lectura |
| [DIAGNOSTICS_EXPORT.md](docs/es/DIAGNOSTICS_EXPORT.md) | exportación genérica de diagnósticos de índices de paleta (CLI, MCP, menú del add-on) |
| [BUILDING.md](docs/es/BUILDING.md) | builds Linux/Windows, pruebas, AppImage |
| [MOD_BUILDING.md](docs/es/MOD_BUILDING.md) | pipeline del Mod, `inbox/`, empaquetado del add-on híbrido, workflow de release |
| [AI_INTEGRATION.md](docs/es/AI_INTEGRATION.md) | visión general de la capa de IA |
| [MCP_ARCHITECTURE.md](docs/es/MCP_ARCHITECTURE.md) | servidor MCP, transporte, validación, protecciones de escritura |
| [MCP_INSTALLATION.md](docs/es/MCP_INSTALLATION.md) | configuración de clientes MCP |
| [MCP_TOOLS_REFERENCE.md](docs/es/MCP_TOOLS_REFERENCE.md) | las 51 herramientas MCP (generado) |
| [SKILLS_GUIDE.md](docs/es/SKILLS_GUIDE.md) | biblioteca de Skills |
| [AI_WORKFLOWS.md](docs/es/AI_WORKFLOWS.md) | flujos de trabajo de extremo a extremo para agentes |
| [CHARACTER_COMPATIBILITY.md](docs/es/CHARACTER_COMPATIBILITY.md) | matriz de 28 personajes (generado) |
| [AI_SECURITY.md](docs/es/AI_SECURITY.md) | modelo de seguridad de IA/MCP |
| [CONTRIBUTING.md](docs/es/CONTRIBUTING.md) | reglas de contribución |
| [SECURITY.md](docs/es/SECURITY.md) | invariantes de seguridad del núcleo |
| [ROADMAP.md](docs/es/ROADMAP.md) | estado honesto por área |
| [CHANGELOG.md](docs/es/CHANGELOG.md) | historial de versiones |
| [docs/mcp/](docs/mcp/) | ejemplos de configuración de clientes |
| [docs/pt-BR/](docs/pt-BR/README.md) · [docs/es/](docs/es/README.md) | índices de documentación localizada |

## Resumen de verificación

- Las suites CTest pasan localmente: 3177 comprobaciones de unidad (incluidas las suites del add-on
  `addon_apply_variation`, `addon_catalog_and_none_selector` y `addon_menu_lua_contract` y `bundle_validation`),
  235 de integración y 1390 de MCP — 4802 comprobaciones, 0 fallos (vea [CHANGELOG.md](docs/es/CHANGELOG.md)
  para la ejecución registrada).
- `uni2-sprite-audit`: 28/28 personajes stock pasan creación de proyecto, extracción, importación sin cambios,
  edición de 2 píxeles, reconstrucción validada, rechazo de cambio de dimensión, reversión y validación de paquete
  Tipo B.
- `tools/check_repo.py` y `tools/validate_skills.py` se ejecutan en CI y localmente.
- Aún no verificado: carga del add-on dentro del host UNI2-IM real, ejecución de binarios Windows aquí,
  selección por menú/renderizado/reproducción dentro del juego en ejecución (incluida la creación del shadow palette
  owner), ejecución de la CI de Windows. Seguimiento en [ROADMAP.md](docs/es/ROADMAP.md).

## Autor y licencia

Creado por **MrWest**.

El código del proyecto está licenciado bajo MIT (vea [LICENSE](LICENSE)). Componentes de terceros incluidos:
lodepng (licencia zlib) y Lua 5.4 (MIT). Vea [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
