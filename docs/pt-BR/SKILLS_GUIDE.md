> Documento em português (pt-BR). A versão canônica em inglês está em [../SKILLS_GUIDE.md](../SKILLS_GUIDE.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Guia de Skills

Skills são instruções concisas e auditáveis que dizem a um agente de IA (ou a uma pessoa) como atingir um objetivo com as
ferramentas deste projeto. Elas ficam em `skills/` e são validadas por `tools/validate_skills.py`.

## Estrutura

```
skills/
  general/      reusable fundamentals (project workflow, safety rules, indexed editing)
  workflows/    end-to-end procedures (variation package, Mod inbox, batch edits, bundle validation/transfer, game import, diagnostics export)
  characters/   one generated Skill per stock character from real audit facts (chr000–chr027)
  palettes/     palette authoring and UNI2-IM palette operations (8 Skills)
```

Cada skill é uma pasta com `SKILL.md`:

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

`tools/validate_skills.py` verifica o frontmatter YAML, as seções obrigatórias em ordem, se os arquivos referenciados existem,
se os nomes de ferramentas MCP mencionados na seção **MCP Tools** existem em `mcp/schemas/index.json`, se toda Skill
declara seu status no jogo com honestidade e se nenhuma Skill faz uma afirmação de validação no jogo sem fundamento.

## Grupos

- **general** — `sprite-editing-basics`, `safety-and-validation`, `indexed-png-workflow`.
- **workflows** — `extract-and-edit-sprite`, `build-and-install-variation`, `reconstruct-and-validate`,
  `batch-edit-character`, `assemble-mod-inbox`, `bundle-and-game-transfer`, `validate-bundle`, `export-diagnostics`.
- **characters** — geradas por `tools/generate_skills.py` a partir de `knowledge/index.json`: identidade do personagem, contagens
  reais, hashes, resultados documentados do pipeline, ferramentas recomendadas e status honesto dentro do jogo.
- **palettes** — `palette-file-format`, `custom-palette-project`, `palette-variation-package`,
  `palette-reset-and-stock`, `palette-safety`, `palette-import-export`, `palette-troubleshooting`,
  `palette-studio-roadmap` (a última documenta explicitamente o que o PAL Color Studio vai acrescentar; as primitivas
  atuais são apenas paletas de projeto).

## Usando uma Skill com um agente

1. Dê ao agente acesso ao `uni2-mcp` (veja [MCP_INSTALLATION.md](MCP_INSTALLATION.md)).
2. Aponte-o para o `SKILL.md` relevante e para os fatos de conhecimento que ele referencia (`knowledge_search`).
3. Siga o procedimento passo a passo; toda etapa de escrita ou instalação deve ser autorizada.
4. Valide ao final com as ferramentas nomeadas na seção **Validation** da Skill.

## Criando uma Skill

1. Crie `skills/<group>/<slug>/SKILL.md` com todas as seções obrigatórias.
2. Mencione apenas nomes reais de ferramentas MCP (verifique [MCP_TOOLS_REFERENCE.md](MCP_TOOLS_REFERENCE.md)).
3. Vincule arquivos reais; use caminhos relativos a partir da pasta da Skill (`../../../docs/...`).
4. Mantenha as limitações explícitas; nunca afirme resultados no jogo sem evidência.
5. Execute `python3 tools/validate_skills.py` e `python3 tools/check_repo.py`.

As Skills de personagem são geradas; edite `tools/generate_skills.py` em vez dos arquivos gerados.
