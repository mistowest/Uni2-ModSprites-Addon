> Documento em português (pt-BR). A versão canônica em inglês está em [../FORMAT_SUPPORT.md](../FORMAT_SUPPORT.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Suporte a Formatos

Níveis de suporte: **Completo** = analisado e gravado sob regras de segurança definidas; **Somente leitura** = analisado
apenas para informação; **Não suportado** = catalogado/bloqueado.

| Formato | Leitura | Escrita | Observações |
|---|---|---|---|
| `.cg` (banco de sprites de batalha BMP Cutter3) | Completo | Completo para imagens 8bpp `typeId == 0` com spans inline | apenas gravação de píxeis no local; idêntico em bytes quando não há edições |
| `.pal` (paleta original, ex.: `chrNNN.pal`) | Completo | Somente leitura no núcleo; add-on sintetiza um `.pal` contado a partir da paleta do pacote | cabeçalho de 16 bytes + 130 linhas × 1024 bytes |
| `.pal` (paleta personalizada UNI2-IM) | Completo | Via paleta do pacote (1024 bytes) | criada com `palette_write_custom` / `palette set` |
| `.pat` | Estrutural/estatísticas | Nunca | atlas em camadas true-colour DXT5; somente leitura |
| `.ha6` | Sequências/quadros/referências de camadas | Nunca | nomes mantêm apenas uma prévia ASCII (Shift-JIS não decodificado) |
| `.png` | Indexado 8 bits + RGBA 8 bits | Indexado 8 bits + prévia RGBA estrita | indexado mantém os índices de paleta |
| `project.json` | Completo | Completo | formato 1 |
| `manifest.json` (pacote de variação) | Completo | Completo | formato 2, formato legado 1 legível, tipo `uni2-sprite-variant` |

## Detalhes de `.cg`

- Cabeçalho: paletas embutidas em `0x14` (oito paletas de 1024 bytes, B,G,R,A), tabela de imagens em `0x2014`.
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
992+) é contado, mas sua semântica não é decodificada. Nomes brutos não ASCII não são emitidos diretamente em JSON (para
manter UTF-8 válido).

## Não suportado / desconhecido

- Codificações `.cg` diferentes de 8bpp typeId 0 com spans inline.
- Decodificação Shift-JIS/CP932 de nomes `.ha6`.
- Semântica de `PPTP`.
- Edição de `.pat` (fora de escopo; nunca permitida).
- Qualquer arquivo de jogabilidade (`.txt`, scripts, dados de golpes) — nunca lido nem gravado como alvo de edição. Pacotes de
  variação rejeitam qualquer alvo de asset diferente de `data/chrNNN/chrNNN.cg`.

## Layout do pacote (Tipo B)

```
<outputRoot>/<CharacterFolder>/<VariantName>/
  manifest.json
  sprites/<chrNNN>.cg
  palette.pal             (optional, 1024-byte UNI2-IM palette)
```

Os pacotes atuais usam manifesto formato 2 (`manifest.json`, `sprites/<chrNNN>.cg` e `palette.pal` opcional).
Pacotes legados formato 1 (com pré-visualizações `sprites/<NNNN>.png` editadas) continuam legíveis pela validação
e `tools/assemble_mod.py` os compila para o formato 2 antes de preparar em `UNI2-IM/Palettes/`.

Layout instalado do UNI2-IM (quando o usuário confirma a instalação):

```
<UNI2-IM>/Palettes/<CharacterFolder>/<VariantName>/{manifest.json,sprites/...,palette.pal?}
```

O `palette.pal` do pacote é validado pelo add-on e, quando o pacote é selecionado, sintetizado em um `.pal`
contado do jogo com 130 linhas (133136 bytes, alpha 255) instalado atomicamente com o `.cg` em
`Mods/data/<chrNNN>/<chrNNN>.pal`. Apenas a paleta de batalha é sobrescrita; `_csel/<chrNNN>.pal` e
`_coloredit/<chrNNN>.pal` nunca são gravadas, e um `.cg` ou `.pal` não gerenciado pré-existente bloqueia o par.

O add-on híbrido do UNI2-IM (`UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}`)
copia o `sprites/<chrNNN>.cg` selecionado (e o `.pal` sintetizado quando declarado) para
`Mods/data/<chrNNN>/<chrNNN>.cg` / `.pal`, grava `catalog.json` para a janela **Sprite Variations** em `F1 -> Mod`
e registra os overrides gerenciados em `UNI2-IM/Addons/Uni2-ModSprites-Addon/state.json`; arquivos não gerenciados
pré-existentes nunca são sobrescritos. Mudanças de seleção pelo menu ou configurações são aplicadas ao vivo sem
reiniciar o jogo, e cada variação válida tem um botão **Diagnostics** que exporta uma pasta de diagnósticos sob o
diretório do add-on (veja [DIAGNOSTICS_EXPORT.md](DIAGNOSTICS_EXPORT.md)). Veja
[PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md).
