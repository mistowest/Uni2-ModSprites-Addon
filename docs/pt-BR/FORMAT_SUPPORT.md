> Documento em português (pt-BR). A versão canônica em inglês está em [../FORMAT_SUPPORT.md](../FORMAT_SUPPORT.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Suporte a Formatos

Níveis de suporte: **Completo** = analisado e gravado sob regras de segurança definidas; **Somente leitura** = analisado
apenas para informação; **Não suportado** = catalogado/bloqueado.

| Formato | Leitura | Escrita | Observações |
|---|---|---|---|
| `.cg` (banco de sprites de batalha BMP Cutter3) | Completo | Completo para imagens 8bpp `typeId == 0` com spans inline | apenas gravação de píxeis no local; idêntico em bytes quando não há edições |
| `.pal` (paleta original, ex.: `chrNNN.pal`) | Completo | Somente leitura no núcleo; add-on gera `.pal` selecionáveis do UNI2-IM em `Palettes/` a partir da paleta do pacote ou do fallback embutido do `.cg` | cabeçalho de 16 bytes + 130 linhas × 1024 bytes |
| `.pal` (paleta personalizada UNI2-IM) | Completo | Via paleta do pacote (1024 bytes) | criada com `palette_write_custom` / `palette set` |
| `.pat` | Estrutural/estatísticas | Nunca | atlas em camadas true-colour DXT5; somente leitura |
| `.ha6` | Sequências/quadros/referências de camadas | Nunca | nomes mantêm apenas uma prévia ASCII (Shift-JIS não decodificado) |
| `.png` | Indexado 8 bits + RGBA 8 bits | Indexado 8 bits + prévia RGBA estrita | indexado mantém os índices de paleta |
| `project.json` | Completo | Completo | formato 1 |
| `manifest.json` (pacote de variação) | Completo | Completo | formato 2, formato legado 1 legível, tipo `uni2-sprite-variant` |

## Detalhes de `.cg`

- Cabeçalho: paletas embutidas em `0x14` (oito paletas de 1024 bytes, R,G,B,A), tabela de imagens em `0x2014`.
- Cada imagem: nome, tamanho do canvas, retângulo de limites, id de tipo, bpp, lista de alinhamento (spans).
- Píxeis dentro dos spans são índices brutos de paleta; píxeis fora dos spans são implicitamente transparentes (índice 0)
  e não têm armazenamento. O índice 0 é sempre transparente.
- Gravável somente quando: `bpp == 8`, `typeId == 0`, todos os spans inline, `copyFlag == 0`, sem sobreposições, sem itens
  fora dos limites. Caso contrário, `inPlaceSafe` é false e a reconstrução/empacotamento é recusada.
- Resultado original em todos os 28 personagens: 603–1598 imagens por arquivo, 0 imagens não suportadas, 0 imagens não
  usadas, 0 sobreposições, 0 spans fora dos limites, `inPlaceSafe=true`.

## `.pat` e `.ha6`

Ambos são analisados somente leitura. `.pat` contribui com estatísticas `pat_layer_uses`. `.ha6` contribui com sequências
(`id`, prévia do nome em ASCII, contagem de quadros, duração total, contagens de camadas cg/pat, ids de sprites). Tags
`.ha6` conhecidas: `ATBC`, `ATRF` (carga de 4 bytes), `ATS3`, `ATS5`, `ATS6` (carga de 0 bytes). `PPTP` (visto em partes
992+) é contado, mas sua semântica não é decodificada. Nomes brutos não ASCII não são emitidos diretamente em JSON (para manter UTF-8 válido).

## Não suportado / desconhecido

- Codificações `.cg` diferentes de 8bpp typeId 0 com spans inline.
- Decodificação Shift-JIS/CP932 de nomes `.ha6`.
- Semântica de `PPTP`.
- Edição de `.pat` (fora de escopo; nunca permitida).
- Qualquer arquivo de jogabilidade (`.txt`, scripts, dados de golpes) — nunca lido nem gravado como alvo de edição. Pacotes de
  variação aceitam somente três alvos de ativo pertencentes à batalha: `data/chrNNN/chrNNN.cg` (obrigatório, primeiro ativo),
  `data/_csel/csel_chrNNN.cg` (opcional) e `grpdat/Network/new/avater/ava_chrNNN.cg` (opcional); `.pat`,
  `.ha6` e qualquer outro alvo são rejeitados.

## Layout do pacote (Tipo B)

```
<outputRoot>/<CharacterFolder>/<VariantName>/
  manifest.json
  sprites/<chrNNN>.cg           (required battle archive, target data/chrNNN/chrNNN.cg)
  sprites/csel_chrNNN.cg        (optional, target data/_csel/csel_chrNNN.cg)
  sprites/ava_chrNNN.cg         (optional, target grpdat/Network/new/avater/ava_chrNNN.cg)
  palette.pal                   (optional, UNI2-IM palette)
```

Os pacotes atuais usam manifesto formato 2 (`manifest.json`, ativos `sprites/...` e `palette.pal` opcional). Os
arquivos `csel`/`ava` opcionais são derivados de templates originais opcionais fornecidos quando o projeto foi criado
(`--csel`/`--ava`): edições correspondentes são aplicadas às imagens deles enquanto cada imagem sem correspondência do
template é preservada. Pacotes legados formato 1 (com pré-visualizações editadas `sprites/<NNNN>.png`) continuam
legíveis pela validação e `tools/assemble_mod.py` os compila para o manifesto formato 2 antes de preparar em
`UNI2-IM/Packs/ModSprites/<Character>/<Variation>/`; o formato 1 é somente de batalha. Nenhum arquivo `.png` é aceito em
`Packs/ModSprites` ou `Palettes` na saída.

Layout instalado do UNI2-IM (quando o usuário confirma a instalação):

```
<UNI2-IM>/Packs/ModSprites/<CharacterFolder>/<VariantName>/{manifest.json,sprites/...,palette.pal?}
<UNI2-IM>/Palettes/<CharacterFolder>/<VariantName>.pal    (generated selectable palette, 1176 bytes)
```

Para cada pacote válido o add-on híbrido gera uma paleta contada selecionável do UNI2-IM
`Palettes/<CharacterFolder>/<VariantName>.pal` (cabeçalho de 16 bytes `{0x0000ffff,1,0,1}`, uma linha RGBA de 1024 bytes,
trailer `UNI2IMPL` com nome = pasta da variação). A linha vem do `palette.pal` do pacote quando presente;
senão, da paleta embutida do `.cg` com índice 0 normalizado para `(0,140,74,255)` e alpha forçado opaco.
Paletas existentes idênticas são adotadas, paletas gerenciadas anteriormente são atualizadas somente se inalteradas, e
qualquer colisão com `.pal` não relacionado ou modificado bloqueia aquele pacote e preserva o arquivo. O add-on
atual nunca instala `Mods/data/<chrNNN>/<chrNNN>.pal` ou `.cg`; overrides legados gerenciados em `Mods` de `.pal`/`.cg`
do estado formato 1 (ou estado formato 2 mais antigo) são removidos com verificação de hash durante migração/apply.

O add-on híbrido do UNI2-IM (`UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}`)
captura a seleção local de paleta no jogo (hooks em `PaletteChoice::Apply`/`RememberFor`/`ForgetFor` e
`ColourSlotMemory::Remember` mais polling de INI/worn) e, somente durante batalha, troca o `sprites/<chrNNN>.cg`
validado correspondente em memória através de um proprietário de paleta sombra para o lado que veste aquela paleta
gerada pronta (veja [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md)). Seleções stock, estrangeiras ou vazias,
proprietários que não são jogadores e o lado não local online mantêm o arquivo original; seleção, seleção de
personagem, lobby e prévias do picker sempre permanecem originais, e os arquivos `csel`/`ava` opcionais são validados
mas nunca materializados. P1 e P2 resolvem por slot/proprietário de personagem, então cada lado pode vestir uma
variação diferente do mesmo personagem. Uma única thread de trabalho em segundo plano varre pacotes, verifica SHA-256,
gera paletas, pré-carrega arquivos de batalha selecionados e grava `catalog.json`/`status.json`/`state.json` formato 2
(registros de paleta incluem `battleTarget`, `battleSource`, `battleSha256`, `battleSize`, `active`); arquivos não gerenciados pré-existentes nunca são sobrescritos nem removidos. Paletas geradas são suprimidas do compartilhamento
online de paleta/lobby e somente o lado local pode ativar uma variação online. Cada variação válida tem um botão
**Diagnostics** exportando uma pasta de diagnósticos sob o diretório do add-on (veja
[DIAGNOSTICS_EXPORT.md](DIAGNOSTICS_EXPORT.md)).
