> Documento em português (pt-BR). A versão canônica em inglês está em [../ROADMAP.md](../ROADMAP.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Roadmap e Status Honesto

Rótulos de status: **Implementado** (o código existe), **Validado** (coberto por testes automatizados / verificado conforme indicado),
**Experimental** (implementado, mas não totalmente verificado), **Planejado** (não implementado), **Bloqueado** (não pode ser
executado neste ambiente).

## Fase 1 — pipeline de sprites, editor, CLI e empacotamento

| Área | Status | Evidência / notas |
|---|---|---|
| Análise/leitura/escrita de `.cg` (spans inline 8bpp typeId 0) | Implementado, Validado | testes unitários + de integração; 28/28 personagens stock auditados |
| Análise de `.pal` stock/UNI2-IM e escrita de paleta única personalizada | Implementado, Validado | `PalFile.cpp`; round-trip da paleta do projeto; reescrita preservadora de bytes de dados desconhecidos não implementada |
| Analisadores somente leitura de `.pat` / `.ha6` | Implementado, Validado | estatísticas estruturais, mapeamento de sequência/quadro/camada |
| Criação/extração/importação/reversão/validação de projeto | Implementado, Validado | testes sintéticos + auditoria de 28 personagens |
| Round-trip de reconstrução | Implementado, Validado (automatizado) | sem edição idêntico byte a byte, edição de 2 píxeis → 2 bytes, dimensões/spans impostos |
| Construção/validação/instalação de pacote de variação Tipo B | Implementado, Validado (automatizado) | manifesto formato 2 (formato legado 1 legível), ativos derivados opcionais `csel`/`ava`, hashes/flags de segurança do manifesto, testes do validador, pacotes de variação validados |
| Editor desktop GTK 3 (Linux) | Implementado, Experimental | compila e vincula com GTK 3; GUI interativa não exercitada neste ambiente; `EditorModel` compartilhado coberto por testes unitários |
| Editor desktop Win32/GDI | Implementado, Experimental | builds MSVC/MinGW compilam; não executado no Windows neste ambiente (a CI o compila) |
| CLI (`uni2-sprite`, `uni2-sprite-audit`) | Implementado, Validado | testes de integração + execução da auditoria |
| Automação em sandbox Lua | Implementado, Validado | testes unitários + MCP (escapes do sandbox rejeitados, orçamento imposto) |
| Importação da pasta do jogo + bundles de sprites editáveis (diretório/ZIP/TAR/TGZ) | Implementado, Validado | testes unitários, de integração e MCP para descoberta, exportação, validação somente leitura de bundle, inspeção, importação transacional, captura de paleta e segurança de arquivos |
| Captura de paleta em bundle + paletas selecionáveis geradas + exportação de diagnósticos | Implementado, Validado (automatizado) | pré-passagem de paleta/`palette_mismatch`/`palette_inconsistent`, `Palettes/<Character>/<Variation>.pal` gerada de 1176 bytes por pacote válido com proteção de colisão, diagnósticos via CLI/MCP/add-on; captura de paleta no jogo e hooks pendentes de verificação manual |
| Servidores MCP (11 domínios, 51 ferramentas) | Implementado, Validado | verificações de integração MCP na execução de testes Linux |
| Build do Windows (workflow MSVC / cross-compilação MinGW) | Workflow preparado; cross-build PE32 MinGW vincula | binários MinGW não executados; job MSVC roda no GitHub Actions |
| GitHub Actions CI/release (Linux + Windows + AppImage + Mod) | Implementado (workflow) | Ainda não executado no GitHub a partir deste ambiente; a tag `v*` publica os artefatos de release |
| Empacotamento AppImage | Implementado (script) | `packaging/build_appimage.sh`; construído pela CI/workflow de release |
| Build do Mod (`uni2-mod`, `tools/build_mod.ps1`, `inbox/`) | Implementado, Parcialmente validado | montagem local testada com pacote de variação validado + add-on preparado; add-on híbrido compilado pelo workflow Windows |
| Add-on híbrido do UNI2-IM (`src/addon/`, API v7 + UI Lua) | Implementado, Experimental | verificações unitárias `addon_apply_variation`, `addon_catalog_and_none_selector`, `addon_palette_override`, `addon_palette_collisions_and_adoption`, `addon_legacy_state_migration_and_cleanup`, `addon_diagnostics_export`, `variant_csel_ava_assets`, `addon_menu_lua_contract`, checagem de sintaxe Lua 5.4, teste de fumaça em layout descartável, verificação PE/exportações MinGW i686; thread de trabalho, donos de paleta sombra de batalha (P1/P2 por lado), hooks de paleta, supressão online e carga no host/jogo real pendentes de verificação manual |
| Validação no jogo (carregamento do add-on, capacidade de resposta do worker, hooks/coleta de worn de paleta, criação de dono de paleta sombra e renderização em batalha, variantes P1/P2 por lado, renderização original em seleção/lobby, supressão online, recarga, botão Diagnostics) | Pendente de teste manual | checklist em `MOD_BUILDING.md`; nenhuma instância do jogo exercitada aqui |

## Fase 2 — compatibilidade, camada de IA e colaboração

| Área | Status | Notas |
|---|---|---|
| Auditoria automatizada por personagem (28 personagens) | Implementado, Validado | `uni2-sprite-audit`; relatório fora do repositório |
| Matriz central de compatibilidade com etapas separadas | Implementado, Validado | gerada em en, pt-BR, es; coluna no jogo honestamente `Em investigação` |
| Documentação por personagem (`characters/`) | Implementado, Validado | 7 documentos por personagem + traduções pt-BR/es |
| Base de conhecimento compartilhada (`knowledge/index.json`) | Implementado, Validado | 80 fatos com classificação e fontes |
| Ferramentas MCP + schemas + documentação | Implementado, Validado | `mcp/schemas/`, `docs/MCP_TOOLS_REFERENCE.md` (en/pt-BR/es), `mcp/servers`, `mcp/tools` |
| Biblioteca de Skills (`skills/`) | Implementado, Validado por `validate_skills.py` | 47 Skills: 3 gerais, 8 workflows, 8 de paleta, 28 Skills de personagem geradas |
| Workflows de agentes e documentação de segurança | Implementado (documentação) | `AI_WORKFLOWS.md`, `AI_SECURITY.md`, `AI_INTEGRATION.md`; executados manualmente via testes/scripts MCP |
| Configurações de cliente MCP (`docs/mcp/`) | Implementado | exemplos para clientes comuns |
| Verificações de repositório, CI, documentos multilíngues | Implementado | `tools/check_repo.py`, `tools/validate_skills.py`, `docs/pt-BR`, `docs/es`, variável de idioma da UI |
| Execuções de ponta a ponta reais conduzidas por agentes (clientes LLM externos) | Não realizadas aqui | workflows estão documentados e as chamadas MCP subjacentes são cobertas por testes/scripts |

## Planejado — PAL Color Studio

O estúdio de paletas completo solicitado para a próxima fase está **planejado, não implementado** além das primitivas
existentes de paleta de projeto (`uni2-sprite palette set/reset/info`, analisador/gravador `PalFile`, 4 ferramentas MCP de paleta).
Veja [PALETTE_STUDIO.md](PALETTE_STUDIO.md) para a especificação e as lacunas atuais:

- Biblioteca de paletas, inspetor/editor de `.pal`, grupos de cores, pré-visualização de sprite ao vivo, variações, histórico/desfazer-refazer.
- CLI `palette list|inspect|create|import|export|compare|validate|preview|build` e 15 ferramentas MCP de paleta.
- Skills de paleta em `skills/palettes/` (skills semente criadas; elas descrevem honestamente as primitivas atuais e as
  APIs planejadas).
- Reescrita preservadora de bytes de seções desconhecidas de `.pal`.
- Análise de mapeamento paleta-personagem com resultados explícitos de "indeterminado".

## Limitações conhecidas / itens bloqueados

- **Validação no jogo** não pode ser concluída no ambiente de build Linux sem o jogo em execução; requer um
  host Windows com o jogo e o UNI2-IM. Checklist fornecido.
- **Build MSVC do add-on** não é executável aqui (sem Visual Studio); os workflows de release/CI constroem o
  add-on Win32 no Windows, e o cross-build MinGW i686 é verificado estaticamente aqui.
- **Binários do Windows** compilados de forma cruzada com MinGW não são executados aqui (sem Wine 32 bits); a CI roda testes no Windows.
- **Nomes `.ha6` em Shift-JIS/CP932** são exibidos como pré-visualizações ASCII; a semântica de `PPTP` (partes 992+) é desconhecida.
- **Geometria dos spans** é fixa: a arte não pode exceder as dimensões da imagem nem os spans de alinhamento armazenados.
- **Troca somente em batalha**: o add-on renderiza variações somente em batalha por meio de um dono de paleta sombra em memória;
  seleção, seleção de personagem, lobby e prévias do seletor sempre mostram os sprites originais, e os arquivos
  `csel`/`ava` do pacote são validados mas não usados em runtime. Uma partida já em andamento mantém o dono com que
  foi construída; saia e entre novamente após mudar a seleção.
- **`uni2-mathrecorder-addon`** (solicitado anteriormente) não foi encontrado neste ambiente; não existe integração.
- **Nenhum push/publicação** é realizado a partir do ambiente de desenvolvimento; releases são criados pelo GitHub Actions quando uma
  tag é enviada pelo mantenedor.
