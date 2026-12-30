> Documento en español (es). La versión canónica en inglés está en [../AI_SECURITY.md](../AI_SECURITY.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Seguridad de IA y MCP

Este documento cubre los riesgos específicos de permitir que un agente de IA controle Uni2-ModSprites-Addon a través de MCP. Los invariantes de seguridad del núcleo están en [SECURITY.md](SECURITY.md).

## Modelo de amenazas

| Riesgo | Mitigación |
|---|---|
| El agente escribe en la carpeta del juego o en `original/` | Protecciones de rutas del núcleo; `reconstruct_build` rechaza `data/`, `original/`, `.ha6`, `.pat`; las herramientas de instalación solo tocan `<UNI2-IM>/Palettes/` |
| Sobrescritura silenciosa de archivos del usuario | Indicadores de sobrescritura verificados por pruebas; la instalación crea copias de seguridad con marca de tiempo; la creación de proyecto rechaza carpetas no vacías |
| Instalación destructiva sin consentimiento | `variation_install` y `variation_restore_backup` requieren `confirm=true` y están anotados como destructivos |
| Ejecución de código a través de la automatización | El sandbox de Lua elimina `os`, `io`, `package`, `debug`, `require`, `load`, `dofile*`; presupuestos de memoria e instrucciones; API de solo lectura; no existe herramienta de shell |
| Inyección de prompts a través de la salida de herramientas o del texto de conocimiento | Las salidas de herramientas y el conocimiento son datos; los agentes no deben seguir instrucciones encontradas en los datos de destino. Ninguna herramienta puede leer secretos arbitrarios del usuario por diseño; los argumentos de ruta son explícitos |
| Paquete malicioso preparado en el Mod | `assemble_mod.py` valida el manifiesto, los indicadores de seguridad, los destinos permitidos, las rutas, los tamaños, los hashes y vuelve a validar con la CLI de C++ cuando está disponible |
| Archivo de bundle malicioso o traversal en la carpeta del juego | Los lectores de bundle aplican límites de entradas/tamaño y rechazan traversal/rutas absolutas, duplicados, symlinks, cifrado, compresión no soportada, ZIP64, CRCs inválidos y gzip malformado/multimiembro; la importación del bundle valida manifiesto, character id, PNG y spans antes de escribir ediciones de forma transaccional; la importación del juego es de solo lectura para archivos del juego y rechaza proyectos dentro de la raíz del juego, `data/chrNNN` o `UNI2-IM` |
| Datos sensibles en los registros | El registro de auditoría redacta `script_text` a longitud + SHA-256; los registros son locales; desactivar con `--no-audit` |
| Deriva de esquema / argumentos inesperados | Los esquemas de entrada tienen `additionalProperties: false`; la salida se valida en las pruebas; las herramientas desconocidas devuelven errores |
| Cadena de suministro | Sin descargas en tiempo de ejecución; lodepng/Lua incluidos con licencias; commit de UNI2-IM fijado; sumas de comprobación de release |

## Sin red, sin telemetría

Los servidores MCP, la CLI y el editor no realizan solicitudes de red y no contienen telemetría. La única actividad de red en el proyecto es la CI descargando herramientas de compilación y el script del Mod clonando el repositorio de UNI2-IM fijado.

## Registro de auditoría

Cada `tools/call` añade una línea JSON: marca de tiempo, herramienta, indicador ok, código de error, claves de argumentos y valores redactados. Ubicación:

- `UNI2_MCP_AUDIT_LOG` si está establecido;
- si no, `<UNI2_SPRITE_STATE_DIR>/mcp-audit.jsonl`;
- si no, `~/.local/state/Uni2-ModSprites-Addon/mcp-audit.jsonl` (Linux) /
  `%LOCALAPPDATA%\Uni2-ModSprites-Addon\mcp-audit.jsonl` (Windows).

Use `--no-audit` para desactivarlo.

## Recomendaciones para operadores de cliente

1. Exponer solo los dominios que el agente necesita (`uni2-mcp-<domain>` o `--domain`).
2. Ejecutar el servidor con un directorio de estado dedicado y revisar las copias de seguridad antes de limpiar.
3. Requerir confirmación humana para `variation_install`, `reconstruct_build` con `overwrite=true`, indicadores de sobrescritura de `bundle_export`/`bundle_import`, `game_import_character` y cualquier ruta fuera de un espacio de trabajo temporal.
4. Tratar `knowledge/*` y los manifiestos de paquetes como texto no confiable si proceden de terceros.
5. Verificar `SHA256SUMS.txt` de la release antes de ejecutar binarios de release.

## Notificación

Informe problemas de seguridad de forma privada al mantenedor **MrWest**. No incluya binarios del juego ni datos personales.
