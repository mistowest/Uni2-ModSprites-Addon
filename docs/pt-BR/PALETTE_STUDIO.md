> Documento em português (pt-BR). A versão canônica em inglês está em [../PALETTE_STUDIO.md](../PALETTE_STUDIO.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# PAL Color Studio

> **Status: planejado (não implementado) além das primitivas existentes de paleta de projeto.** Este documento especifica
> o módulo pretendido e registra exatamente o que existe hoje para que o status permaneça honesto.

## O que existe hoje (primitivas validadas)

- Analisador/gravador `PalFile` (`src/formats/src/PalFile.cpp`): `.pal` oficial (cabeçalho de 16 bytes + 130 linhas × 1024 bytes,
  ordem BGRA) e contêineres de paleta personalizada UNI2-IM (1024 bytes brutos, `UIPL` legado, contêiner com contagem com
  bloco/rodapé opcional `UI2E`), mais serialização de um contêiner de paleta única personalizado (cabeçalho contado de 16 bytes
  + linha RGBA de 1024 bytes + rodapé `UNI2IMPL` de 136 bytes com nome/criador/descrição).
- Fluxo de paleta do projeto: `uni2-sprite palette set|reset|info`; MCP `palette_project_info`,
  `palette_set_project`, `palette_clear_project`, `palette_write_custom`; menu do editor **Choose .pal** / **Reset**.
- Ordem de resolução da paleta: `palette/palette.pal` personalizada do projeto → linha 0 do `.pal` oficial → paleta embutida
  no `.cg` (alpha forçado opaco). O índice 0 é sempre transparente (o alpha da paleta nunca é transparência do sprite).
- `palette.pal` opcional dentro de pacotes de variação Tipo B para fluxos de projeto/paleta e para o add-on do
  UNI2-IM (DLL nativa + janela de status/diagnósticos `menu.lua`). Para cada pacote válido em
  `Packs/ModSprites/<Character>/<Variation>/`, o add-on gera uma paleta contada selecionável do UNI2-IM de 1176
  bytes em `Palettes/<Character>/<Variation>.pal` a partir do `palette.pal` (preferido) ou da paleta embutida do
  `.cg` (índice 0 normalizado para stock, alpha forçado opaco); colisões com `.pal` não relacionados ou
  modificados bloqueiam aquele pacote e são preservadas. Selecionar a paleta gerada no menu normal de paletas do
  jogo ativa a variação correspondente para aquele lado; em batalha o add-on troca o `chrNNN.cg` do pacote em
  memória através de um proprietário de paleta sombra (nenhum `.cg` é gravado em `Mods/`), enquanto seleções
  stock/estrangeiras/vazias mantêm o arquivo original e prévias de seleção/lobby permanecem originais. Paletas geradas
  são suprimidas do compartilhamento online de paleta/lobby. A janela de status também oferece uma exportação
  **Diagnostics** por variação válida (veja [DIAGNOSTICS_EXPORT.md](DIAGNOSTICS_EXPORT.md)).

## Lacunas conhecidas (ainda não implementadas)

1. **Round-trip byte a byte de dados desconhecidos**: reescrever contêineres `.pal` personalizados atualmente regenera o
   contêiner a partir dos campos analisados; seções desconhecidas/dados finais dentro de arquivos personalizados existentes não são preservados
   byte a byte. O plano é reter blocos brutos e reescrever apenas a linha de paleta de 1024 bytes.
2. **Sem biblioteca de paletas, editor de cores, pré-visualização ao vivo, amostras agrupadas, variações ou histórico de desfazer/refazer** na
   UI desktop. O editor tem apenas o painel de paleta do projeto e o seletor/redefinição de `.pal`.
3. **Sem CLI de paleta completa**: apenas `palette set|reset|info` existem (sem `list|inspect|create|import|export|compare|
   validate|preview|build`).
4. **Sem domínio MCP de paletas expandido**: apenas as 4 ferramentas de paleta de projeto existem (o conjunto planejado é de ~15 ferramentas).
5. **Skills de paleta** existem como 8 Skills semente em `skills/palettes/`; elas descrevem explicitamente as primitivas atuais e
   as APIs planejadas do estúdio.
6. **Sem análise de mapeamento paleta ↔ personagem** (requer pesquisa de corpus real de `.pal`; resultados devem ser marcados
   como indeterminados quando não comprovados).

## Arquitetura planejada

### Área de UI

Seções de nível superior do editor: **Sprinter Editor** (espaço de trabalho atual de sprites), **PAL Color Studio**, **Character
Browser**, **Projects**, **Tools**. O PAL Color Studio está planejado para conter:

- Biblioteca de paletas (`.pal` oficial, `.pal` personalizado, paletas de projeto, paletas embutidas em `.cg`) com metadados.
- Editor de tabela de cores indexadas de 256 slots com campos hex/RGB(A), navegação por teclado, grupos de seleção múltipla.
- Pré-visualizações de exportação/importação PNG (tiras de paleta), busca de cores e detecção de duplicatas.
- Pré-visualização ao vivo sobre o sprite atual com alternância para a paleta original e transparência em xadrez.
- Variações (salvar como novo `.pal`, comparar, renomear metadados), histórico/desfazer-refazer e validação explícita.
- Modo de preservação em round-trip para dados desconhecidos de `.pal`.

### Núcleo

- `PaletteDocument` que mantém os bytes originais do arquivo mais a estrutura analisada; `write()` aplica patch apenas na carga útil
  de paleta conhecida e preserva blocos/rodapés desconhecidos byte a byte.
- Validadores para linhas oficiais, contêineres de paleta personalizada, referências de bloco de efeito e tamanhos declarados.
- Auxiliares de análise de paleta com resultados explícitos `indeterminate` quando o mapeamento não pode ser comprovado.

### CLI (planejado)

`uni2-sprite palette list|inspect|create|import|export|compare|validate|preview|build` mais comandos de projeto,
todos com `--json` e regras de saída seguras.

### MCP (planejado)

Domínio `palettes` expandido (~15 ferramentas): inspecionar/listar/criar/definir/renomear slots de cor, importar/exportar,
validar, renderizar pré-visualização, construir pacote de variação somente de paleta (`palette.pal` sem `.cg`), instalar/redefinir,
backup/restauração, todos com schemas de entrada/saída e registro de auditoria.

### Segurança

- Nunca modificar arquivos `.pal` oficiais na pasta do jogo.
- Preservar dados desconhecidos ao editar contêineres `.pal` personalizados existentes (assim que a preservação em round-trip for implementada).
- O alpha da paleta é metadado; a transparência continua no índice 0.
- Variações somente de paleta nunca devem alterar `.cg`, `.ha6`, `.pat` ou arquivos de jogabilidade.

## Referências

- [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md) — formatos e integração com Palettes do UNI2-IM
- [FORMAT_SUPPORT.md](FORMAT_SUPPORT.md) — suporte atual de leitura/escrita de `.pal`
- [ROADMAP.md](ROADMAP.md) — tabela de status
- `src/formats/include/sprite/PalFile.h`, `src/formats/src/PalFile.cpp`
- `skills/palettes/`
