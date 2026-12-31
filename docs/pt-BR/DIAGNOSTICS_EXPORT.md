> Documento em português (pt-BR). A versão canônica em inglês está em [../DIAGNOSTICS_EXPORT.md](../DIAGNOSTICS_EXPORT.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Exportação de diagnósticos

O `Uni2-ModSprites-Addon` inclui um exportador genérico de diagnósticos orientado a IA para todos os
28 personagens stock. Ele lê os dados indexados dos sprites e uma fonte de paleta opcional e grava
um relatório visual e legível por máquina sobre quais índices de paleta cada sprite usa. Não há
tabela nem ramificação por personagem, nenhum recurso do jogo é embutido no repositório e os
diagnósticos nunca modificam o projeto, o pacote, arquivos do jogo ou dados de gameplay.

## Pontos de entrada

- **CLI**:
  `uni2-sprite diagnostics export (--project DIR | --package DIR) --out DIR [--source working|original] [--palette original|active|embedded|custom] [--palette-file FILE.pal] [--label NAME] [--lang en|pt-BR|es] [--zip] [--force] [--json]`
- **MCP**: `diagnostics_export` no domínio `bundles` (também disponível pelo binário unificado
  `uni2-mcp`). Entradas: `output_dir` (obrigatória), exatamente um entre `project_dir` ou
  `package_dir`, e opcionais `source`, `palette_mode`, `palette_file`, `label`, `language`,
  `create_zip`, `zip_path`, `overwrite`, `confirm_overwrite`.
- **Menu do add-on**: cada variação válida na janela **Sprite Variations — Status** tem um botão
  **Diagnostics** (rótulo localizado). O botão grava `<selector>|<language>` em
  `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics.request`; o handler nativo em `OnFrame` consome o
  arquivo e inicia uma thread de trabalho em segundo plano de baixa prioridade, então o loop de frames do
  jogo nunca é bloqueado enquanto os artefatos são gerados. A thread exporta somente pasta com
  `paletteMode=original` para
  `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`; o `OnFrame` recolhe o
  resultado concluído na thread do jogo para registrá-lo no log e mostrar um toast. Uma requisição feita
  enquanto uma exportação já está em andamento é consumida e ignorada com um aviso, e o pacote nunca é
  modificado. O clique no menu, a capacidade de resposta durante a exportação e a coleta dos arquivos
  dentro do jogo estão **em investigação** (a exportação síncrona foi substituída pela thread em segundo
  plano; ainda não verificada no jogo em execução aqui).

## Fontes

- **Projeto** (`--project` / `project_dir`): lê todos os sprites editáveis. `source=working` (padrão)
  usa as edições salvas nos PNGs de trabalho; `source=original` lê os sprites originais do `.cg`.
  `working` e `original` são os únicos valores aceitos.
- **Pacote Tipo B** (`--package` / `package_dir`): o pacote é validado primeiro com as mesmas regras
  de `variation_validate` (manifesto, hashes, caminhos seguros, restrições de alvo, paleta). Os
  sprites vêm do `.cg` reconstruído validado dentro do pacote; `source` é aceito, mas um pacote
  sempre usa seu `.cg`.

O destino (`output_dir` e `zip_path`, quando informado) deve ficar fora da pasta do projeto ou
pacote de origem e não pode parecer um caminho de dados `data/chrNNN` do jogo. A saída é somente
pasta por padrão; `--zip` / `create_zip=true` também arquiva a pasta de saída em `zip_path` ou
`<output_dir>.zip`.

## Modos de paleta

| Modo | Fonte da linha 0 usada nas cores originais do CSV, diagnósticos e máscaras |
|---|---|
| `original` (padrão) | Linha 0 stock/original. Para um pacote é a linha 0 de `palette.pal` do pacote quando presente, senão a paleta validada/fallback embutido descrito por `palette_description` no resultado |
| `active` | Paleta personalizada do projeto quando anexada, senão stock/original; para um pacote, linha 0 de `palette.pal` quando declarada, senão a paleta embutida no `.cg` |
| `embedded` | Paleta embutida no `.cg` no offset `0x14`, alfa forçado para 255 |
| `custom` | Arquivo `.pal` passado em `--palette-file` / `palette_file`; a opção é rejeitada em qualquer outro modo |

O modo de paleta apenas seleciona a linha 0 de referência exibida nos artefatos (cores originais do
CSV e rótulos descritivos). Ele nunca altera a paleta do projeto, o pacote ou qualquer `.cg`.

## Saídas

`label` tem como padrão o nome do personagem sanitizado e prefixa os nomes dos artefatos.
`language` seleciona o idioma de `README.txt` (`en` padrão, `pt-BR` ou `es`).

| Arquivo | Conteúdo |
|---|---|
| `<label>_Diagnostic.pal` | `.pal` contado válido do UNI2-IM (cabeçalho de 16 bytes + uma linha de 1024 bytes + trailer `UNI2IMPL`, 1176 bytes). Índices usados recebem cores artificiais vivas distintas, índices não usados ficam cinza-escuro e o índice 0 é preto. É ferramenta de diagnóstico, não um esquema de cores pronto para o jogo |
| `<label>_UsedIndices.png` | Mapa 16×16 dos 256 índices; células usadas mostram contagem de pixels/sprites e cor hexadecimal artificial |
| `<label>_DiagnosticSprites.png` | Visão geral de 2048px de largura com todos os sprites recortados para a caixa não transparente a 50% (vizinho mais próximo) com as cores artificiais |
| `masks/index_NNN.png` | Uma folha de máscara 1-bit por índice não zero usado (`001..254`), 4096px de largura e altura compartilhada, preto = o pixel não usa o índice, branco = usa; todos os sprites compartilham um layout de recorte |
| `<label>_IndexCounts.csv` | Uma linha por índice (256 linhas): `index`, `used`, `original_r/g/b/a`, `original_hex`, `pixels`, `sprites_with_index`, `diagnostic_r/g/b`, `diagnostic_hex`; o índice 0 inclui o preenchimento transparente |
| `layout.json` | Layout exato de cada sprite em todas as máscaras (`id`, `file`, `x`, `y`, `width`, `height`, `sourceCrop`) |
| `manifest.json` | Hashes e tamanhos dos arquivos, informações da paleta de origem, id/nome do personagem, contagem de sprites, totais de pixels opacos/transparentes, índices usados e lista de arquivos |
| `README.txt` | Explicação localizada de cada artefato e suas colunas |

O resultado estruturado do CLI `--json` e do MCP informa `output_dir`, `label`, `language`,
`source_kind`, `source_name`, `character_id`, `character_name`, `palette_mode`, `palette_file`,
`palette_sha256`, `palette_rows`, `palette_used_row`, `palette_description`, caminhos relativos dos
artefatos, `manifest_sha256`, `manifest_bytes`, totais de sprites/pixels, `used_index_count`,
`used_index_list`, `mask_count`, `mask_files`, `mask_sheet_width`, `mask_sheet_height`,
`overview_width`, `overview_height`, `files`, `total_bytes` e campos de zip quando solicitado.

## Segurança e regras de sobrescrita

- Os diagnósticos são somente leitura em relação à origem: nenhum `.cg`, `.pat`, `.ha6`, arquivo de
  projeto, arquivo de pacote ou dado de gameplay é alterado. `writes_performed` (MCP) é `true`
  apenas porque a pasta/zip de saída é criada fora da origem.
- O exportador recusa gravar dentro do projeto/pacote, dentro de `original/` ou em caminho que
  pareça dados `data/chrNNN` do jogo.
- Uma pasta de saída não vazia ou zip existente é rejeitado a menos que `overwrite=true` e
  `confirm_overwrite=true` sejam passados no MCP, ou `--force` no CLI. Trate a sobrescrita como
  destrutiva e pergunte ao usuário antes.
- Entrada inválida (ambas ou nenhuma origem, paleta/origem/idioma desconhecidos, `palette_file`
  fora de `custom`, `.pal` inválido, pacote inválido) falha com erro explícito e não grava nada.

## Protocolo de requisição do add-on

`menu.lua` grava o texto `<selector>|<language>` (por exemplo `Vatista/MyVariation|pt-BR`) em
`UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics.request`. O add-on nativo consulta as requisições a
cada ~400 ms, consome o arquivo, resolve o seletor para um pacote válido e chama a mesma implementação
`exportPackageDiagnostics` com `paletteMode=original` em uma thread de trabalho em segundo plano de baixa
prioridade (a thread nunca chama APIs do host), gravando em
`diagnostics/<Character>_<Variation>/` do add-on. O callback nativo `OnFrame` recolhe a conclusão na
thread do jogo, registra o resultado ou erro no log e mostra um toast; só uma exportação roda por vez e
uma requisição recebida durante uma exportação em andamento é consumida e ignorada com um aviso. A thread
é aguardada no encerramento do add-on. Testes unitários cobrem leitura/consumo da requisição, seletores
desconhecidos, nomes dos artefatos e idioma do README; o comportamento real do menu dentro do jogo e a
capacidade de resposta do loop do jogo **não foram verificados** aqui.

## Relacionados

- [BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md) — bundles editáveis e regras de validação
- [MOD_BUILDING.md](MOD_BUILDING.md) — menu do add-on e checklist de verificação manual
- [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md) — paletas e comportamento do override `.pal`
- [MCP_TOOLS_REFERENCE.md](MCP_TOOLS_REFERENCE.md) — esquema completo de `diagnostics_export`
- [Skill export-diagnostics](../../skills/workflows/export-diagnostics/SKILL.md)
