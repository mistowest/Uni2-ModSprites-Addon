> Documento en español (es). La versión canónica en inglés está en [../../README.md](../../README.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Documentación — Español (es)

Documentación de **Uni2-ModSprites-Addon** (autor: **MrWest**) en español. Cada documento es una traducción
completa de la versión canónica en inglés; si hay una discrepancia de detalle técnico, prevalece la versión en
inglés.

Idiomas: [English](../../README.md) · [Português (pt-BR)](../pt-BR/README.md) · [Español](README.md)

## Primeros pasos

| Documento | Contenido |
|---|---|
| [Visión general del repositorio](../../README.es.md) | características, descargas, inicio rápido y estructura |
| [EDITOR_GUIDE.md](EDITOR_GUIDE.md) | guía del editor de escritorio (GTK 3 / Win32) e idioma de la interfaz |
| [BUILDING.md](BUILDING.md) | builds Linux y Windows, pruebas, AppImage y cross-build MinGW |
| [MOD_BUILDING.md](MOD_BUILDING.md) | ensamblado del Mod, flujo `inbox/`, add-on híbrido de UNI2-IM y release |
| [PROJECT_FORMAT.md](PROJECT_FORMAT.md) | formato del directorio de proyecto y archivos generados |
| [BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md) | descubrimiento/importación de la carpeta del juego, bundles PNG editables y validación de solo lectura |
| [DIAGNOSTICS_EXPORT.md](DIAGNOSTICS_EXPORT.md) | exportación genérica de diagnósticos de índices de paleta (CLI, MCP, menú del add-on) |

## Formatos y pipeline de sprites

| Documento | Contenido |
|---|---|
| [ARCHITECTURE.md](ARCHITECTURE.md) | capas, flujo de datos y mapa de módulos |
| [TECHNICAL_DECISIONS.md](TECHNICAL_DECISIONS.md) | decisiones técnicas y alternativas rechazadas |
| [FORMAT_SUPPORT.md](FORMAT_SUPPORT.md) | matriz de soporte de `.cg`, `.pal`, `.pat` y `.ha6` |
| [SPRITE_EXTRACTION.md](SPRITE_EXTRACTION.md) | pipeline de extracción de sprites |
| [SPRITE_RECONSTRUCTION.md](SPRITE_RECONSTRUCTION.md) | reconstrucción in-place y reglas de seguridad |
| [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md) | formatos de paleta, paletas generadas, shadow owners de batalla e integración con UNI2-IM |
| [PALETTE_STUDIO.md](PALETTE_STUDIO.md) | especificación de PAL Color Studio (planificado) y brechas actuales |
| [CHARACTER_COMPATIBILITY.md](CHARACTER_COMPATIBILITY.md) | matriz de compatibilidad de los 28 personajes (generado) |

## IA, MCP y Skills

| Documento | Contenido |
|---|---|
| [AI_INTEGRATION.md](AI_INTEGRATION.md) | visión general de la capa de IA |
| [MCP_ARCHITECTURE.md](MCP_ARCHITECTURE.md) | servidor MCP, transporte, validación y protecciones de escritura |
| [MCP_INSTALLATION.md](MCP_INSTALLATION.md) | instalación y configuración de clientes MCP |
| [MCP_TOOLS_REFERENCE.md](MCP_TOOLS_REFERENCE.md) | referencia de las 51 herramientas MCP (generado) |
| [SKILLS_GUIDE.md](SKILLS_GUIDE.md) | biblioteca de Skills y cómo usar/crear Skills |
| [AI_WORKFLOWS.md](AI_WORKFLOWS.md) | flujos de trabajo de extremo a extremo para agentes |
| [AI_SECURITY.md](AI_SECURITY.md) | modelo de amenazas y protecciones de IA/MCP |

## Proyecto, seguridad e historial

| Documento | Contenido |
|---|---|
| [CONTRIBUTING.md](CONTRIBUTING.md) | reglas de contribución y estilo |
| [SECURITY.md](SECURITY.md) | invariantes de seguridad del núcleo |
| [ROADMAP.md](ROADMAP.md) | estado honesto por área (implementado, validado, experimental, planificado, bloqueado) |
| [CHANGELOG.md](CHANGELOG.md) | historial de versiones |

## Recursos relacionados

- [Configuraciones de clientes MCP](../mcp/README.md) (ejemplos en JSON/TOML)
- [Base de conocimiento](../../knowledge/index.json) (hechos clasificados; identificadores en inglés)
- [Documentación por personaje](../../characters/) (7 documentos por personaje en en, pt-BR y es)
- [Biblioteca de Skills](../../skills/README.md)
