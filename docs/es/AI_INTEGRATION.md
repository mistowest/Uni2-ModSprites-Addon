> Documento en español (es). La versión canónica en inglés está en [../AI_INTEGRATION.md](../AI_INTEGRATION.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Integración de IA

Uni2-ModSprites-Addon expone el mismo núcleo C++ utilizado por el editor de escritorio y la CLI a los agentes de IA mediante servidores **MCP (Model Context Protocol)** sin interfaz gráfica, una base de conocimiento compartida, Skills documentadas y flujos de trabajo de extremo a extremo. Nada en la capa de IA omite las reglas de seguridad del núcleo: cada herramienta valida sus argumentos y resultados contra esquemas JSON, escribe solo en destinos explícitos y registra una entrada en el registro de auditoría.

## Bloques de construcción

| Capa | Ubicación | Propósito |
|---|---|---|
| Bibliotecas del núcleo | `src/{core,formats,image,extraction,reconstruction,project,integration,bundles,diagnostics}` | Analizar/editar/reconstruir sprites, paquetes y auxiliares de importación del juego, bundles y diagnósticos |
| Servidor MCP | `src/mcp/` → `uni2-mcp` + 11 binarios de dominio | 51 herramientas validadas por esquema sobre JSON-RPC 2.0 stdio |
| Esquemas | `mcp/schemas/` | Esquemas JSON de entrada/salida generados para cada herramienta |
| Notas de servidores | `mcp/servers/` | Una nota por binario de servidor y su dominio |
| Notas de herramientas | `mcp/tools/` | Una nota por herramienta con anotaciones de seguridad |
| Base de conocimiento | `knowledge/index.json` | 80 hechos con clasificación y fuente |
| Documentación de personajes | `characters/chrNNN-Name/` | 7 documentos por personaje (en, pt-BR, es) |
| Skills | `skills/` | Skills generales, de flujo de trabajo, de personajes y de paletas |
| Configuraciones de cliente | `docs/mcp/` | Ejemplos de configuración de cliente MCP listos para editar |
| Registro de auditoría | `$UNI2_SPRITE_STATE_DIR/mcp-audit.jsonl` | Historial de llamadas a herramientas redactado |

## Modelo de confianza y honestidad

Cada hecho de conocimiento lleva una clasificación del vocabulario compartido:

- `Confirmed by code`
- `Confirmed by automated test`
- `Confirmed inside the game`
- `Partially investigated`
- `Hypothesis`
- `Unknown`

Ningún hecho está clasificado como `Confirmed inside the game` en el estado actual del repositorio: el juego no se
ejecutó en el entorno de desarrollo. Las rutas de código de la integración mediante el add-on híbrido de UNI2-IM
están `Confirmed by automated test` (pruebas unitarias/de humo incluido el contrato del menú Lua y verificación PE
estática con MinGW; el flujo de build de CI en Windows está preparado), mientras que la carga del add-on en el
host/juego real no se verificó aquí y el hecho `limitation-ingame-validation` sigue como `Partially investigated`.
Los 28 personajes de stock están `Confirmed by automated test` para extracción, edición, importación,
reconstrucción, empaquetado, captura/validación de paleta en bundles, exportación de diagnósticos y validación de
paquetes Tipo B.

## Lo que los agentes pueden hacer

- Crear e inspeccionar proyectos, extraer sprites, leer metadatos, referencias de animación y formatos; descubrir
  carpetas de personaje en una instalación local del juego (`game_list_characters`) e importarlas a un proyecto
  nuevo (`game_import_character`) sin modificar archivos del juego.
- Renderizar vistas previas, comparar original vs editado, exportar PNG de trabajo e importar PNG indexados de forma segura.
- Exportar bundles de PNG editables (`directory`, `.zip`, `.tar`, `.tar.gz`/`.tgz`), validar en modo solo lectura
  cada regla de bundle, manifiesto, paleta y sprite (`bundle_validate`, informando todos los problemas, diagnósticos
  RGBA, coordenadas fuera de los spans y la prueba de escritura `.cg`), inspeccionarlos y reimportar PNG editados de
  forma transaccional con avisos de hash del manifiesto, vista previa dry-run y protecciones de sobrescritura. La
  importación captura un `palette/palette.pal` declarado o una paleta consistente de los PNG indexados
  (`palette_applied`) y rechaza discrepancias (`palette_mismatch` / `palette_inconsistent`).
- Exportar diagnósticos genéricos de índices de paleta para cualquier personaje desde un proyecto o paquete
  validado (`diagnostics_export`; CLI `uni2-sprite diagnostics export`; botón **Diagnostics** del add-on): `.pal`
  de diagnóstico contado, mapa de índices usados, vista general de sprites, máscaras 1-bit por índice, CSV,
  `layout.json`, `manifest.json` y README localizado, escritos fuera del origen y de rutas de datos del juego.
- Reconstruir archivos `.cg` en memoria, validar la integridad y el round-trip.
- Construir, validar e (con confirmación explícita) instalar paquetes de variación Tipo B.
- Ejecutar scripts de automatización Lua en sandbox de solo lectura sobre los datos del proyecto.
- Consultar la base de conocimiento y leer la documentación de personajes.

## Lo que los agentes no pueden hacer

- Modificar datos de juego, `.ha6`, `.pat`, scripts o archivos `.pal` de stock (formatos de solo lectura; los destinos de paquete están en lista blanca).
- Ejecutar comandos de shell, solicitudes de red o código arbitrario a través de MCP o del sandbox de Lua.
- Sobrescribir archivos en la carpeta `data/` del juego o en `original/`; crear proyectos de importación del juego
  dentro de la raíz del juego, `data/chrNNN` o `UNI2-IM`.
- Reemplazar salidas de bundle existentes o ediciones guardadas del proyecto sin indicadores explícitos de
  sobrescritura más confirmación.
- Instalar paquetes sin `confirm=true`.
- Afirmar una verificación dentro del juego que no se haya realizado.

## Documentación relacionada

- [MCP_ARCHITECTURE.md](MCP_ARCHITECTURE.md) — servidor, transporte, validación, protecciones de escritura
- [MCP_INSTALLATION.md](MCP_INSTALLATION.md) — configuración del cliente
- [MCP_TOOLS_REFERENCE.md](MCP_TOOLS_REFERENCE.md) — las 51 herramientas
- [BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md) — descubrimiento/importación de la carpeta del juego, bundles de sprites editables, captura de paleta y validación de solo lectura
- [DIAGNOSTICS_EXPORT.md](DIAGNOSTICS_EXPORT.md) — exportación genérica de diagnósticos de índices de paleta (CLI, MCP, menú del add-on)
- [SKILLS_GUIDE.md](SKILLS_GUIDE.md) — uso y creación de Skills
- [AI_WORKFLOWS.md](AI_WORKFLOWS.md) — procedimientos de extremo a extremo
- [AI_SECURITY.md](AI_SECURITY.md) — modelo de amenazas y barreras de seguridad
- [SECURITY.md](SECURITY.md) — invariantes de seguridad del núcleo
