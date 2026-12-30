> Documento em português (pt-BR). A versão canônica em inglês está em [../AI_INTEGRATION.md](../AI_INTEGRATION.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Integração com IA

O Uni2-ModSprites-Addon expõe o mesmo núcleo C++ usado pelo editor desktop e pela CLI a agentes de IA por meio de
servidores **MCP (Model Context Protocol)** headless, uma base de conhecimento compartilhada, Skills documentadas e
fluxos de trabalho ponta a ponta. Nada na camada de IA contorna as regras de segurança do núcleo: toda ferramenta valida
seus argumentos e resultados contra schemas JSON, grava somente em alvos explícitos e registra uma entrada no log de
auditoria.

## Blocos de construção

| Camada | Localização | Finalidade |
|---|---|---|
| Bibliotecas centrais | `src/{core,formats,image,extraction,reconstruction,project,integration,bundles,diagnostics}` | Analisar/editar/reconstruir sprites, pacotes e auxiliares de importação do jogo, bundles e diagnósticos |
| Servidor MCP | `src/mcp/` → `uni2-mcp` + 11 binários de domínio | 51 ferramentas validadas por schema sobre JSON-RPC 2.0 stdio |
| Schemas | `mcp/schemas/` | Schemas JSON de entrada/saída gerados para cada ferramenta |
| Notas de servidor | `mcp/servers/` | Uma nota por binário de servidor e seu domínio |
| Notas de ferramenta | `mcp/tools/` | Uma nota por ferramenta com anotações de segurança |
| Base de conhecimento | `knowledge/index.json` | 80 fatos com classificação e origem |
| Documentos de personagem | `characters/chrNNN-Name/` | 7 documentos por personagem (en, pt-BR, es) |
| Skills | `skills/` | Skills gerais, de fluxo de trabalho, de personagem e de paleta |
| Configurações de cliente | `docs/mcp/` | Exemplos de configuração de cliente MCP prontos para editar |
| Log de auditoria | `$UNI2_SPRITE_STATE_DIR/mcp-audit.jsonl` | Histórico de chamadas de ferramentas com dados sensíveis ocultados |

## Modelo de confiança e honestidade

Todo fato de conhecimento traz uma classificação do vocabulário compartilhado:

- `Confirmed by code`
- `Confirmed by automated test`
- `Confirmed inside the game`
- `Partially investigated`
- `Hypothesis`
- `Unknown`

Nenhum fato está classificado como `Confirmed inside the game` no estado atual do repositório: o jogo não foi executado
no ambiente de desenvolvimento. Os caminhos de código da integração via add-on híbrido do UNI2-IM estão
`Confirmed by automated test` (testes unitários/smoke incluindo o contrato do menu Lua e verificação PE estática com
MinGW; o workflow de build de CI no Windows está preparado), enquanto o carregamento do add-on no host/jogo real não
foi verificado aqui e o fato `limitation-ingame-validation` permanece `Partially investigated`. Os 28 personagens
originais estão `Confirmed by automated test` para extração, edição, importação, reconstrução, empacotamento,
captura/validação de paleta em bundles, exportação de diagnósticos e validação de pacote Tipo B.

## O que agentes podem fazer

- Criar e inspecionar projetos, extrair sprites, ler metadados, referências de animação e formatos; descobrir pastas
  de personagem em uma instalação local do jogo (`game_list_characters`) e importá-las para um novo projeto
  (`game_import_character`) sem modificar arquivos do jogo.
- Renderizar prévias, comparar original vs editado, exportar PNGs de trabalho e importar PNGs indexados com segurança.
- Exportar bundles de PNGs editáveis (`directory`, `.zip`, `.tar`, `.tar.gz`/`.tgz`), validar somente leitura cada
  regra de bundle, manifesto, paleta e sprite (`bundle_validate`, relatando todos os problemas, diagnósticos RGBA,
  coordenadas fora dos spans e o teste de escrita `.cg`), inspecioná-los e reimportar PNGs editados de forma
  transacional com avisos de hash do manifesto, prévia dry-run e proteções de sobrescrita. A importação captura um
  `palette/palette.pal` declarado ou uma paleta consistente dos PNGs indexados (`palette_applied`) e rejeita
  divergências (`palette_mismatch` / `palette_inconsistent`).
- Exportar diagnósticos genéricos de índices de paleta para qualquer personagem a partir de um projeto ou pacote
  validado (`diagnostics_export`; CLI `uni2-sprite diagnostics export`; botão **Diagnostics** do add-on): `.pal` de
  diagnóstico contado, mapa de índices usados, visão geral dos sprites, máscaras 1-bit por índice, CSV,
  `layout.json`, `manifest.json` e README localizado, gravados fora da origem e de caminhos de dados do jogo.
- Reconstruir arquivos `.cg` em memória, validar integridade e round-trip.
- Construir, validar e (com confirmação explícita) instalar pacotes de variação Tipo B.
- Executar scripts de automação Lua somente leitura em sandbox sobre os dados do projeto.
- Consultar a base de conhecimento e ler a documentação dos personagens.

## O que agentes não podem fazer

- Modificar dados de jogabilidade, `.ha6`, `.pat`, scripts ou arquivos `.pal` originais (formatos somente leitura; alvos
  de pacote estão em lista de permissões).
- Executar comandos de shell, requisições de rede ou código arbitrário por meio do MCP ou da sandbox Lua.
- Sobrescrever arquivos na pasta `data/` do jogo ou em `original/`; criar projetos de importação do jogo dentro da
  raiz do jogo, `data/chrNNN` ou `UNI2-IM`.
- Substituir saídas de bundle existentes ou edições salvas do projeto sem flags explícitas de sobrescrita mais
  confirmação.
- Instalar pacotes sem `confirm=true`.
- Alegar verificação dentro do jogo que não foi realizada.

## Documentação relacionada

- [MCP_ARCHITECTURE.md](MCP_ARCHITECTURE.md) — servidor, transporte, validação, proteções de escrita
- [MCP_INSTALLATION.md](MCP_INSTALLATION.md) — configuração de cliente
- [MCP_TOOLS_REFERENCE.md](MCP_TOOLS_REFERENCE.md) — todas as 51 ferramentas
- [BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md) — descoberta/importação da pasta do jogo, bundles de sprites editáveis, captura de paleta e validação somente leitura
- [DIAGNOSTICS_EXPORT.md](DIAGNOSTICS_EXPORT.md) — exportação genérica de diagnósticos de índices de paleta (CLI, MCP, menu do add-on)
- [SKILLS_GUIDE.md](SKILLS_GUIDE.md) — uso e autoria de Skills
- [AI_WORKFLOWS.md](AI_WORKFLOWS.md) — procedimentos ponta a ponta
- [AI_SECURITY.md](AI_SECURITY.md) — modelo de ameaças e proteções
- [SECURITY.md](SECURITY.md) — invariantes de segurança do núcleo
