> Documento en español (es). La versión canónica en inglés está en [../SKILLS_GUIDE.md](../SKILLS_GUIDE.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Guía de Skills

Las Skills son instrucciones concisas y auditables que indican a un agente de IA (o a una persona) cómo alcanzar un
objetivo con las herramientas de este proyecto. Viven en `skills/` y son validadas por `tools/validate_skills.py`.

## Estructura

```
skills/
  general/      reusable fundamentals (project workflow, safety rules, indexed editing)
  workflows/    end-to-end procedures (variation package, Mod inbox, batch edits, bundle validation/transfer, game import, diagnostics export)
  characters/   one generated Skill per stock character from real audit facts (chr000–chr027)
  palettes/     palette authoring and UNI2-IM palette operations (8 Skills)
```

Cada Skill es una carpeta con `SKILL.md`:

```
---
name: build-variation-package
description: One-line description used for discovery
---

# Title

## Objective
## Prerequisites
## Knowledge
## MCP Tools
## Procedure
## Examples
## Cautions
## Limitations
## Error Handling
## Validation
## References
```

`tools/validate_skills.py` comprueba el frontmatter YAML, las secciones obligatorias en orden, que los archivos
referenciados existan, que los nombres de herramientas MCP mencionados en la sección **MCP Tools** existan en
`mcp/schemas/index.json`, que cada Skill indique honestamente su estado dentro del juego y que ninguna Skill haga
una afirmación de validación dentro del juego sin fundamento.

## Grupos

- **general** — `sprite-editing-basics`, `safety-and-validation`, `indexed-png-workflow`.
- **workflows** — `extract-and-edit-sprite`, `build-and-install-variation`, `reconstruct-and-validate`,
  `batch-edit-character`, `assemble-mod-inbox`, `bundle-and-game-transfer`, `validate-bundle`, `export-diagnostics`.
- **characters** — generadas por `tools/generate_skills.py` a partir de `knowledge/index.json`: identidad del
  personaje, conteos reales, hashes, resultados documentados del pipeline, herramientas recomendadas y estado
  honesto dentro del juego.
- **palettes** — `palette-file-format`, `custom-palette-project`, `palette-variation-package`,
  `palette-reset-and-stock`, `palette-safety`, `palette-import-export`, `palette-troubleshooting`,
  `palette-studio-roadmap` (la última documenta explícitamente lo que añadirá PAL Color Studio; las primitivas
  actuales son solo paletas de proyecto).

## Uso de una Skill con un agente

1. Dé al agente acceso a `uni2-mcp` (vea [MCP_INSTALLATION.md](MCP_INSTALLATION.md)).
2. Señálele el `SKILL.md` relevante y los hechos de conocimiento a los que hace referencia (`knowledge_search`).
3. Siga el procedimiento paso a paso; cada paso de escritura o instalación debe estar autorizado.
4. Valide al final con las herramientas nombradas en la sección **Validation** de la Skill.

## Creación de una Skill

1. Cree `skills/<group>/<slug>/SKILL.md` con todas las secciones requeridas.
2. Mencione solo nombres reales de herramientas MCP (consulte [MCP_TOOLS_REFERENCE.md](MCP_TOOLS_REFERENCE.md)).
3. Enlace archivos reales; use rutas relativas desde la carpeta de la Skill (`../../../docs/...`).
4. Mantenga las limitaciones explícitas; nunca afirme resultados dentro del juego sin evidencia.
5. Ejecute `python3 tools/validate_skills.py` y `python3 tools/check_repo.py`.

Las Skills de personajes son generadas; edite `tools/generate_skills.py` en lugar de los archivos generados.
