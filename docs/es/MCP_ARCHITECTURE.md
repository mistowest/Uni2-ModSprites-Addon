> Documento en español (es). La versión canónica en inglés está en [../MCP_ARCHITECTURE.md](../MCP_ARCHITECTURE.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Arquitectura de MCP

## Descripción general

`uni2-mcp` es un servidor JSON-RPC 2.0 sin interfaz gráfica escrito en C++17 que funciona sobre stdio y expone 51 herramientas agrupadas en 11 dominios. Once binarios adicionales (`uni2-mcp-<domain>`) son puntos de entrada ligeros que preseleccionan un dominio. Todos los binarios enlazan las mismas bibliotecas del núcleo que la CLI y el editor de escritorio; no se invocan subprocesos de shell, no hay acceso a la red ni acceso directo a la memoria del proceso del juego.

```
MCP client (stdio)
   │  JSON-RPC 2.0: newline-delimited or Content-Length framed
   ▼
uni2-mcp [--domain D] [--list-tools] [--dump-schemas DIR] [--no-audit]
   ├── ToolRegistry (51 ToolSpec: title, description, schemas, annotations)
   ├── Argument validation (input schema) → handler → result validation (output schema)
   ├── Audit log (JSONL; script_text redacted)
   └── Handlers → core libraries (projects, formats, sprites, animation, palettes,
                  reconstruction, characters, variations, bundles, scripts/Lua, knowledge)
```

## Dominios y herramientas

| Dominio | Herramientas | Aspectos destacados |
|---|---|---|
| `projects` | 5 | crear, información, extraer, integridad, últimas entradas de auditoría |
| `formats` | 5 | inspeccionar `.cg`, una imagen de `.cg`, `.pal`, `.pat`, `.ha6` |
| `sprites` | 8 | listar, información, renderizar, comparar, exportar PNG, importar PNG, editar píxeles, revertir |
| `animations` | 4 | listar, información, referencias de sprites, comprobación de consistencia |
| `palettes` | 4 | información de la paleta del proyecto, establecer, limpiar, escritor de paleta personalizada |
| `reconstruction` | 3 | validar, verificar en memoria con round-trip, construir en el destino |
| `characters` | 4 | listar, inspeccionar, descubrir, resumen del informe de auditoría |
| `variations` | 5 | construir, validar, instalar, listar, restaurar copia de seguridad |
| `bundles` | 7 | descubrimiento en la carpeta del juego, importación del juego, exportación, validación de solo lectura, inspección, importación de bundles y exportación de diagnósticos |
| `scripts` | 2 | capacidades de Lua, ejecutar Lua aislado y de solo lectura |
| `knowledge` | 4 | buscar datos, obtener datos de formato, obtener datos de personaje, obtener limitaciones |

La referencia generada con todos los campos de entrada/salida está en [MCP_TOOLS_REFERENCE.md](MCP_TOOLS_REFERENCE.md); los esquemas legibles por máquina están en [mcp/schemas/](../../mcp/schemas/index.json).

## Transporte y enmarcado

- **JSON delimitado por saltos de línea**: un mensaje JSON-RPC por línea (lo usan la mayoría de los clientes MCP y las pruebas).
- **Enmarcado con `Content-Length`**: `Content-Length: N\r\n\r\n<N bytes>` (estilo LSP), aceptado en el mismo flujo.
- Métodos admitidos: `initialize`, `notifications/initialized`, `ping`, `tools/list`, `tools/call`.
- Los resultados de las herramientas se devuelven como contenido MCP (`text` con JSON, además de un bloque `image` para los PNG renderizados) y `structuredContent` cuando el resultado es un objeto.
- Los errores de protocolo (método desconocido, JSON no válido) devuelven objetos de error JSON-RPC; los fallos de ejecución de una herramienta devuelven `isError: true` con una carga útil estructurada (`ok:false`, `error`, `details` opcional).

## Validación y anotaciones

Cada `ToolSpec` declara:

- `title`, `description`, `inputSchema`, `outputSchema`;
- anotaciones: `readOnlyHint`, `destructiveHint`, `idempotentHint`, `openWorldHint=false` (siempre local).

Los manejadores validan los argumentos (campos obligatorios, tipos, enumeraciones, rangos, restricciones de slug/ruta) antes de tocar el sistema de archivos; después de que se ejecuta el manejador, `McpServer.cpp` valida el resultado estructurado contra el esquema de salida de la herramienta. `mcp/schemas/` se genera con `uni2-mcp --dump-schemas mcp/schemas` y se formatea con `tools/generate_docs.py`.

## Protecciones de escritura

- `reconstruct_build`: rechaza salidas dentro de `original/`, `data/chrNNN` o con extensiones `.ha6`/`.pat`; reemplazar un archivo existente requiere `overwrite=true` y `confirm_overwrite=true`.
- `variation_build`: valida el paquete después de escribirlo e informa el hash del manifiesto.
- `sprite_export_png`: reemplazar un archivo existente requiere `allow_overwrite=true` y `confirm_overwrite=true`.
- `variation_install` / `variation_restore_backup`: requieren `confirm=true`; solo operan dentro de `<UNI2-IM>/Palettes/`; al sobrescribir se crea una copia de seguridad con marca de tiempo en el directorio de estado.
- `project_create`: rechaza carpetas de proyecto no vacías; copia los originales y calcula sus hashes.
- `palette_write_custom` / `palette_set_project`: solo escriben archivos de paleta del proyecto o rutas de salida explícitas; `palette_write_custom` respeta `overwrite` / `confirm_overwrite`.
- `game_list_characters` / `game_import_character`: solo lectura para archivos del juego; la creación de proyecto exige una carpeta nueva/vacía fuera de la raíz del juego, `data/chrNNN` y `UNI2-IM`.
- `bundle_validate`: de solo lectura (`writes_performed=false`); comprueba cada regla de contenedor, manifiesto,
  paleta y sprite contra el `.cg` del proyecto, informa todos los problemas y mediciones (diagnósticos RGBA,
  coordenadas fuera de los spans, `changed_pixels`, prueba de escritura) sin escribir archivos del proyecto, bundle
  o juego.
- `bundle_export` / `bundle_import`: rechazan rutas del juego y `original/`, validan archivos (traversal, duplicados, symlinks, cifrado, ZIP64, CRC, gzip, límites de tamaño/entradas), admiten `dry_run` en la importación y exigen `overwrite`/`allow_overwrite` más `confirm_overwrite` antes de reemplazar salidas o ediciones existentes; la importación aplica al proyecto una paleta declarada o capturada (`palette_applied`) y rechaza discrepancias de paleta.
- `diagnostics_export`: exige exactamente uno de `project_dir`/`package_dir`, escribe artefactos solo en `output_dir` (y zip opcional) fuera del origen y de rutas `data/chrNNN` del juego; una salida/zip existente y no vacía exige `overwrite=true` y `confirm_overwrite=true`.

## Sandbox de Lua

`script_lua_run` ejecuta Lua 5.4 de solo lectura con accesores `app.*`, `log`, `fail`, límites de memoria y un presupuesto de instrucciones. Se eliminan los globales peligrosos (`os`, `io`, `package`, `debug`, `require`, `load`, `dofile`, `loadstring`). El registro de auditoría almacena la longitud del script y su SHA-256 en lugar de `script_text`.

## Registro de auditoría

Cada llamada añade una línea JSON con marca de tiempo, nombre de la herramienta, indicador ok, resumen de argumentos y campos enmascarados. Rutas predeterminadas: `$UNI2_SPRITE_STATE_DIR/mcp-audit.jsonl`; en caso contrario, `~/.local/state/Uni2-ModSprites-Addon/mcp-audit.jsonl` en Linux/macOS y `%LOCALAPPDATA%/Uni2-ModSprites-Addon/mcp-audit.jsonl` en Windows. Se puede sobrescribir con `UNI2_MCP_AUDIT_LOG`; se desactiva con `--no-audit`.

## Herramientas de conocimiento

Las herramientas `knowledge_*` leen `knowledge/index.json` desde `UNI2_SPRITE_KNOWLEDGE_ROOT` (o desde un argumento `knowledge_root` explícito), o lo descubren ascendiendo desde el directorio de trabajo y luego desde la ubicación del ejecutable (`knowledge/` hermano, `knowledge/` en el directorio padre, o la ruta de documentación de AppImage `../share/doc/uni2-modsprites-addon/knowledge`). Son de solo lectura y nunca modifican la base de conocimiento.

## Pruebas

`tests/integration/mcp_tests.cpp` cubre el enmarcado (ambos estilos), la presencia de esquemas en `tools/list`, las rutas de éxito y error de las 51 herramientas, las protecciones de escritura, el enmascaramiento del registro de auditoría, los intentos de escape del sandbox de Lua, la copia de seguridad/restauración de la instalación, la seguridad de archivos de bundle/importación del juego, la validación de solo lectura de bundles, la exportación de diagnósticos y las consultas de conocimiento. Los esquemas también se verifican contra los archivos generados para que la CI detecte desviaciones.
