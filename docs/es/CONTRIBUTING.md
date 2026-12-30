> Documento en español (es). La versión canónica en inglés está en [../CONTRIBUTING.md](../CONTRIBUTING.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Contribución

Las contribuciones son bienvenidas. El proyecto está mantenido por **MrWest** y se identifica como **Uni2-ModSprites-Addon**.

## Reglas básicas

1. **El inglés es el idioma predeterminado.** El código, los identificadores, los comentarios, la salida de la CLI, los campos JSON, los esquemas, las pruebas, `README.md` y todos los archivos bajo `docs/`, `mcp/`, `knowledge/`, `skills/`, `characters/` se escriben en inglés. Las traducciones al portugués y al español viven en copias localizadas (`README.pt-BR.md`, `README.es.md`, `docs/pt-BR/`, `docs/es/`; la documentación de personajes generada incluye carpetas `pt-BR/` y `es/`). Mantenga sin cambios los nombres de comandos, las rutas, los nombres de campos JSON y los enlaces Markdown en las traducciones.
2. **Nunca confirme en el repositorio archivos de juego ni activos propietarios.** Eso incluye `.cg`, `.pat`, `.ha6`, `.pal` de serie, sprites extraídos o editados del juego real, capturas de pantalla que contengan arte del juego, DLL, EXE, archivos comprimidos o paquetes. Las pruebas usan los archivos de prueba sintéticos en `tests/fixtures/synthetic/`.
3. **Solo píxeles reales de sprites.** Las ediciones son píxeles de índice de paleta escritos en los spans de `.cg`; `.ha6`, `.pat` y los datos de juego permanecen intactos.
4. **Estados honestos.** No afirme validación dentro del juego, verificación con MSVC ni pruebas de ejecución en Windows que no se hayan realizado. Use los estados de compatibilidad de forma coherente.
5. **La seguridad primero.** Valide antes de escribir; mantenga los originales inmutables; rechace las codificaciones no soportadas; conserve los datos desconocidos en lugar de hacer conjeturas.

## Flujo de trabajo de desarrollo

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
python3 tools/check_repo.py
python3 tools/validate_skills.py
```

Cross-build opcional del add-on nativo Win32 (toolchain MinGW i686) y verificación estática del PE:

```bash
cmake -S . -B build-addon -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=/path/to/mingw-i686.cmake \
  -DUNI2_SPRITE_BUILD_GUI=OFF -DUNI2_SPRITE_BUILD_TESTS=OFF -DUNI2_SPRITE_ENABLE_LUA=OFF
cmake --build build-addon --target uni2_modsprites_addon
python3 tools/verify_addon.py build-addon/dist/Uni2-ModSprites-Addon/Uni2ModSpritesAddon.dll
```

## Dónde cambiar qué

| Área | Archivos |
|---|---|
| Formatos (`.cg`, `.pal`, `.pat`, `.ha6`) | `src/formats/`; añada pruebas unitarias y actualice `docs/FORMAT_SUPPORT.md` y los datos de `knowledge` |
| Reglas de proyecto/edición/importación | `src/project/`, `src/reconstruction/`; pruebas en `tests/unit`, `tests/integration` |
| Codificación/vista previa de imágenes | `src/image/` (envoltorio de lodepng) |
| Modelo/interfaces del editor | `src/editor/` (`EditorModel` más las interfaces GTK/Win32; mantenga la lógica en el modelo) |
| CLI | `src/cli/main.cpp`, `src/cli/audit.cpp`; conserve los códigos de salida 0/1/2 y `--json` |
| MCP | `src/mcp/src/*Tools.cpp`; luego `uni2-mcp --dump-schemas mcp/schemas`, `tools/generate_docs.py` y las pruebas |
| Paquetes de variación | `src/integration/`; `docs/PROJECT_FORMAT.md` |
| Bundles editables e importación de la carpeta del juego | `src/bundles/`; `docs/BUNDLE_TRANSFER.md`; pruebas en `tests/unit`, `tests/integration`, `tests/integration/mcp_tests.cpp` |
| Add-on de UNI2-IM | `src/addon/` (`ModSpritesAddon`, `AddonEntry`, `menu.lua`, `addon.ini`), `tools/verify_addon.py`; manténgase en la API pública de add-on v7 y la API de UI Lua; actualice los contratos unitarios `addon_*` al cambiar catálogo/menú |
| Ensamblaje del mod | `tools/assemble_mod.py`, `tools/build_mod.ps1`, `CMakeLists.txt`, `.github/workflows/` |
| Documentación de conocimiento/Skills/personajes | `tools/generate_knowledge.py`, `tools/generate_skills.py`; las fuentes son datos, no ediciones manuales |
| Documentación localizada | `docs/pt-BR/`, `docs/es/`, `README.pt-BR.md`, `README.es.md` |

## Cómo añadir una herramienta MCP

1. Implemente el manejador en el archivo `src/mcp/src/*Tools.cpp` correspondiente usando el núcleo compartido; nunca ejecute comandos externos de shell.
2. Defina un `ToolSpec` con título, descripción, esquemas JSON de entrada/salida, anotaciones (`readOnlyHint`, `destructiveHint`, `idempotentHint`, `openWorldHint`) y una función auxiliar de resultado generada.
3. Añada pruebas en `tests/integration/mcp_tests.cpp` para casos de éxito, errores de validación y protecciones de escritura.
4. Ejecute `./build/uni2-mcp --dump-schemas mcp/schemas` y luego `python3 tools/generate_docs.py --repo . --report <audit-report.json>`, `tools/generate_mcp_notes.py` y `tools/generate_skills.py` para actualizar referencias/notas (también en pt-BR/es), y actualice `docs/AI_WORKFLOWS.md` y las Skills correspondientes. Actualice los recuentos en `tools/check_repo.py` si cambiaron herramientas/dominios.

## Cómo añadir una Skill

Cree `skills/<group>/<name>/SKILL.md` con las secciones requeridas (Objective, Prerequisites, Knowledge, MCP tools, Procedure, Examples, Cautions, Limitations, Error handling, Validation, References). Ejecute `python3 tools/validate_skills.py`. Las Skills de personajes se generan a partir de datos reales de auditoría; no invente animaciones, dimensiones ni hashes.

## Cómo añadir compatibilidad con personajes

1. Ejecute `uni2-sprite-audit --assets <folder> --work <tmp> --report <file.json>` (nunca escriba en la carpeta de activos).
2. Revise el informe; añada cualquier nuevo dato técnico a `tools/generate_knowledge.py` con su clasificación (`Confirmed by code`, `Confirmed by automated test`, `Confirmed inside the game`, `Partially investigated`, `Hypothesis`, `Unknown`) y su fuente.
3. Regenere: `python3 tools/generate_knowledge.py --report <file.json>`, `python3 tools/generate_docs.py --repo . --report <file.json>`, `python3 tools/generate_skills.py`.
4. La validación dentro del juego es un paso humano independiente; solo entonces cambie la columna «dentro del juego» y la clasificación.

## Pull requests y commits

- Mantenga los commits centrados y concretos; explique qué se probó y qué no.
- No incluya binarios generados, `.AppImage`, archivos ZIP, archivos `.cg` empaquetados ni contenido ignorado por `.git`.
- Use mensajes de commit en inglés. Identidad de autor para este repositorio: `MrWest`.
- La CI (`.github/workflows/ci.yml`) debe superar las pruebas de Linux, las comprobaciones del repositorio y la compilación para Windows.

## Seguridad y licencias

Consulte [SECURITY.md](SECURITY.md) y [AI_SECURITY.md](AI_SECURITY.md). Al contribuir, usted acepta que su código tenga licencia MIT (consulte [LICENSE](../../LICENSE)); no añada código con una licencia incompatible. Los componentes de terceros se enumeran en [THIRD_PARTY_NOTICES.md](../../THIRD_PARTY_NOTICES.md).
