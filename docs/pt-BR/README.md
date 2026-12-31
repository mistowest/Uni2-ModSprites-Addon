> Documento em português (pt-BR). A versão canônica em inglês está em [../../README.md](../../README.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Documentação — Português (pt-BR)

Documentação do **Uni2-ModSprites-Addon** (autor: **MrWest**) em português do Brasil. Cada documento é uma
tradução completa da versão canônica em inglês; quando houver divergência de detalhe técnico, a versão em inglês
prevalece.

Idiomas: [English](../../README.md) · [Português (pt-BR)](README.md) · [Español](../es/README.md)

## Começando

| Documento | Conteúdo |
|---|---|
| [Visão geral do repositório](../../README.pt-BR.md) | recursos, downloads, início rápido e estrutura |
| [EDITOR_GUIDE.md](EDITOR_GUIDE.md) | guia do editor desktop (GTK 3 / Win32) e idioma da interface |
| [BUILDING.md](BUILDING.md) | builds Linux e Windows, testes, AppImage e cross-build MinGW |
| [MOD_BUILDING.md](MOD_BUILDING.md) | montagem do Mod, fluxo `inbox/`, add-on híbrido do UNI2-IM e release |
| [PROJECT_FORMAT.md](PROJECT_FORMAT.md) | formato do diretório de projeto e arquivos gerados |
| [BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md) | descoberta/importação da pasta do jogo, bundles PNG editáveis e validação somente leitura |
| [DIAGNOSTICS_EXPORT.md](DIAGNOSTICS_EXPORT.md) | exportação genérica de diagnósticos de índices de paleta (CLI, MCP, menu do add-on) |

## Formatos e pipeline de sprites

| Documento | Conteúdo |
|---|---|
| [ARCHITECTURE.md](ARCHITECTURE.md) | camadas, fluxo de dados e mapa de módulos |
| [TECHNICAL_DECISIONS.md](TECHNICAL_DECISIONS.md) | decisões técnicas e alternativas rejeitadas |
| [FORMAT_SUPPORT.md](FORMAT_SUPPORT.md) | matriz de suporte de `.cg`, `.pal`, `.pat` e `.ha6` |
| [SPRITE_EXTRACTION.md](SPRITE_EXTRACTION.md) | pipeline de extração de sprites |
| [SPRITE_RECONSTRUCTION.md](SPRITE_RECONSTRUCTION.md) | reconstrução in-place e regras de segurança |
| [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md) | formatos de paleta, paletas geradas, shadow owners de batalha e integração com o UNI2-IM |
| [PALETTE_STUDIO.md](PALETTE_STUDIO.md) | especificação do PAL Color Studio (planejado) e lacunas atuais |
| [CHARACTER_COMPATIBILITY.md](CHARACTER_COMPATIBILITY.md) | matriz de compatibilidade dos 28 personagens (gerado) |

## IA, MCP e Skills

| Documento | Conteúdo |
|---|---|
| [AI_INTEGRATION.md](AI_INTEGRATION.md) | visão geral da camada de IA |
| [MCP_ARCHITECTURE.md](MCP_ARCHITECTURE.md) | servidor MCP, transporte, validação e proteções de gravação |
| [MCP_INSTALLATION.md](MCP_INSTALLATION.md) | instalação e configuração de clientes MCP |
| [MCP_TOOLS_REFERENCE.md](MCP_TOOLS_REFERENCE.md) | referência das 51 ferramentas MCP (gerado) |
| [SKILLS_GUIDE.md](SKILLS_GUIDE.md) | biblioteca de Skills e como usar/criar Skills |
| [AI_WORKFLOWS.md](AI_WORKFLOWS.md) | fluxos de trabalho ponta a ponta para agentes |
| [AI_SECURITY.md](AI_SECURITY.md) | modelo de ameaças e proteções de IA/MCP |

## Projeto, segurança e histórico

| Documento | Conteúdo |
|---|---|
| [CONTRIBUTING.md](CONTRIBUTING.md) | regras de contribuição e estilo |
| [SECURITY.md](SECURITY.md) | invariantes de segurança do núcleo |
| [ROADMAP.md](ROADMAP.md) | estado honesto por área (implementado, validado, experimental, planejado, bloqueado) |
| [CHANGELOG.md](CHANGELOG.md) | histórico de versões |

## Recursos relacionados

- [Configurações de clientes MCP](../mcp/README.md) (exemplos em JSON/TOML)
- [Base de conhecimento](../../knowledge/index.json) (fatos classificados; identificadores em inglês)
- [Documentação por personagem](../../characters/) (7 documentos por personagem em en, pt-BR e es)
- [Biblioteca de Skills](../../skills/README.md)
