> Documento en español (es). La versión canónica en inglés está en [../ROADMAP.md](../ROADMAP.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Hoja de ruta y estado honesto

Etiquetas de estado: **Implementado** (el código existe), **Validado** (cubierto por pruebas automatizadas / comprobado según se indica),
**Experimental** (implementado pero no verificado por completo), **Planificado** (no implementado), **Bloqueado** (no se puede
ejecutar en este entorno).

## Fase 1 — pipeline de sprites, editor, CLI y empaquetado

| Área | Estado | Evidencia / notas |
|---|---|---|
| Análisis/lectura/escritura de `.cg` (spans inline 8bpp typeId 0) | Implementado, Validado | pruebas unitarias + de integración; 28/28 personajes stock auditados |
| Análisis de `.pal` stock/UNI2-IM y escritura de paleta única personalizada | Implementado, Validado | `PalFile.cpp`; ida y vuelta de la paleta del proyecto; reescritura conservando bytes de datos desconocidos no implementada |
| Analizadores de solo lectura `.pat` / `.ha6` | Implementado, Validado | estadísticas estructurales, mapeo de secuencia/fotograma/capa |
| Crear/extraer/importar/revertir/validar proyecto | Implementado, Validado | pruebas sintéticas + auditoría de 28 personajes |
| Ida y vuelta de reconstrucción | Implementado, Validado (automatizado) | sin ediciones idéntico byte a byte, edición de 2 píxeles → 2 bytes, dimensiones/spans aplicados |
| Construcción/validación/instalación de paquete de variación Tipo B | Implementado, Validado (automatizado) | manifiesto formato 2 (formato heredado 1 legible), activos derivados opcionales `csel`/`ava`, hashes/indicadores de seguridad del manifiesto, pruebas del validador, paquetes de variación validados |
| Editor de escritorio GTK 3 (Linux) | Implementado, Experimental | compila y enlaza con GTK 3; GUI interactiva no ejercida en este entorno; `EditorModel` compartido cubierto por pruebas unitarias |
| Editor de escritorio Win32/GDI | Implementado, Experimental | las builds MSVC/MinGW compilan; no se ejecutó en Windows en este entorno (CI lo compila) |
| CLI (`uni2-sprite`, `uni2-sprite-audit`) | Implementado, Validado | pruebas de integración + ejecución de auditoría |
| Automatización Lua en sandbox | Implementado, Validado | pruebas unitarias + MCP (escapes de sandbox rechazados, presupuesto aplicado) |
| Importación de la carpeta del juego + bundles de sprites editables (directorio/ZIP/TAR/TGZ) | Implementado, Validado | pruebas unitarias, de integración y MCP para descubrimiento, exportación, validación de solo lectura de bundles, inspección, importación transaccional, captura de paleta y seguridad de archivos |
| Captura de paleta en bundle + paletas seleccionables generadas + exportación de diagnósticos | Implementado, Validado (automatizado) | pre-pasada de paleta/`palette_mismatch`/`palette_inconsistent`, `Palettes/<Character>/<Variation>.pal` generada de 1176 bytes por paquete válido con protección de colisiones, exportación de diagnósticos vía CLI/MCP/add-on; captura de paleta en el juego y hooks pendientes de verificación manual |
| Servidores MCP (11 dominios, 51 herramientas) | Implementado, Validado | comprobaciones de integración MCP en la ejecución de pruebas Linux |
| Build de Windows (flujo MSVC / cross MinGW) | Flujo preparado; el cross-build PE32 de MinGW enlaza | binarios MinGW no ejecutados; el trabajo MSVC se ejecuta en GitHub Actions |
| CI/release de GitHub Actions (Linux + Windows + AppImage + Mod) | Implementado (flujo de trabajo) | Aún no ejecutado en GitHub desde este entorno; la etiqueta `v*` publica los recursos del release |
| Empaquetado AppImage | Implementado (script) | `packaging/build_appimage.sh`; construido por el flujo de CI/release |
| Build del Mod (`uni2-mod`, `tools/build_mod.ps1`, `inbox/`) | Implementado, Parcialmente validado | ensamblado local probado con un paquete de variación validado + add-on preparado; add-on híbrido compilado por el flujo de Windows |
| Add-on híbrido de UNI2-IM (`src/addon/`, API v7 + UI Lua) | Implementado, Experimental | comprobaciones unitarias `addon_apply_variation`, `addon_catalog_and_none_selector`, `addon_palette_override`, `addon_palette_collisions_and_adoption`, `addon_legacy_state_migration_and_cleanup`, `addon_diagnostics_export`, `variant_csel_ava_assets`, `addon_menu_lua_contract`, comprobación de sintaxis Lua 5.4, prueba de humo en diseño desechable, verificación PE/exportaciones MinGW i686; hilo de trabajo, propietarios de paleta sombra de batalla (P1/P2 por lado), hooks de paleta, supresión en línea y carga en host/juego real pendientes de verificación manual |
| Validación dentro del juego (carga del add-on, capacidad de respuesta del trabajador, hooks de paleta/wear, creación del propietario de paleta sombra y renderizado en batalla, variantes P1/P2 por lado, renderizado original en selección/lobby, supresión en línea, recarga, botón Diagnostics) | Pendiente de prueba manual | lista de comprobación en `MOD_BUILDING.md`; no se ejecutó ninguna instancia del juego aquí |

## Fase 2 — compatibilidad, capa de IA y colaboración

| Área | Estado | Notas |
|---|---|---|
| Auditoría automatizada por personaje (28 personajes) | Implementado, Validado | `uni2-sprite-audit`; informe fuera del repositorio |
| Matriz central de compatibilidad con etapas separadas | Implementado, Validado | generada en en, pt-BR, es; columna dentro del juego honestamente `Under investigation` |
| Documentación por personaje (`characters/`) | Implementado, Validado | 7 documentos por personaje + traducciones pt-BR/es |
| Base de conocimiento compartida (`knowledge/index.json`) | Implementado, Validado | 80 hechos con clasificación y fuentes |
| Herramientas MCP + esquemas + documentación | Implementado, Validado | `mcp/schemas/`, `docs/MCP_TOOLS_REFERENCE.md` (en/pt-BR/es), `mcp/servers`, `mcp/tools` |
| Biblioteca de Skills (`skills/`) | Implementado, Validado por `validate_skills.py` | 47 Skills: 3 generales, 8 flujos de trabajo, 8 de paletas, 28 Skills de personajes generadas |
| Flujos de trabajo de agentes y documentación de seguridad | Implementado (documentación) | `AI_WORKFLOWS.md`, `AI_SECURITY.md`, `AI_INTEGRATION.md`; ejecutados manualmente mediante pruebas/scripts MCP |
| Configs de cliente MCP (`docs/mcp/`) | Implementado | ejemplos para clientes comunes |
| Comprobaciones del repositorio, CI, documentación multilingüe | Implementado | `tools/check_repo.py`, `tools/validate_skills.py`, `docs/pt-BR`, `docs/es`, variable de idioma de UI |
| Ejecuciones reales de extremo a extremo impulsadas por agentes (clientes LLM externos) | No realizadas aquí | los flujos están documentados y las llamadas MCP subyacentes están cubiertas por pruebas/scripts |

## Planificado — PAL Color Studio

El estudio de paletas completo solicitado para la próxima fase está **planificado, no implementado** más allá de las
primitivas actuales de paleta de proyecto (`uni2-sprite palette set/reset/info`, analizador/escritor `PalFile`, 4 herramientas MCP de paleta).
Vea [PALETTE_STUDIO.md](PALETTE_STUDIO.md) para la especificación y las brechas actuales:

- Biblioteca de paletas, inspector/editor de `.pal`, grupos de colores, vista previa de sprite en vivo, variaciones, historial/deshacer-rehacer.
- CLI `palette list|inspect|create|import|export|compare|validate|preview|build` y 15 herramientas MCP de paleta.
- Skills de paletas en `skills/palettes/` (Skills semilla creadas; describen honestamente las primitivas actuales y las API planificadas).
- Reescritura conservando bytes de secciones desconocidas de `.pal`.
- Análisis de mapeo paleta-personaje con resultados explícitos de "indeterminado".

## Limitaciones conocidas / elementos bloqueados

- La **validación dentro del juego** no se puede completar en el entorno de compilación Linux sin el juego en ejecución; requiere un
  host Windows con el juego y UNI2-IM. Lista de comprobación proporcionada.
- La **compilación MSVC del add-on** no se puede ejecutar aquí (sin Visual Studio); los flujos de CI/release construyen el add-on Win32 en
  Windows y la compilación cruzada MinGW i686 se verifica estáticamente aquí.
- Los **binarios de Windows** compilados de forma cruzada con MinGW no se ejecutan aquí (sin Wine de 32 bits); CI ejecuta pruebas en Windows.
- Los **nombres Shift-JIS/CP932 de `.ha6`** se muestran como vistas previas ASCII; la semántica de `PPTP` (partes 992+) es desconocida.
- La **geometría de spans** es fija: el arte no puede exceder las dimensiones de la imagen ni los spans de alineación almacenados.
- **Intercambio solo en batalla**: el add-on renderiza variaciones solo en batalla mediante un propietario de paleta sombra en memoria;
  selección, selección de personaje, lobby y vistas previas del selector siempre muestran sprites originales, y los archivos
  `csel`/`ava` del paquete se validan pero no se usan en tiempo de ejecución. Una partida ya en curso conserva el propietario con el que
  se construyó; salga y vuelva a entrar después de cambiar la selección.
- **`uni2-mathrecorder-addon`** (solicitado antes) no se encontró en este entorno; no existe integración.
- **No se realiza push/publish** desde el entorno de desarrollo; los releases los crea GitHub Actions cuando el
  mantenedor hace push de una etiqueta.
