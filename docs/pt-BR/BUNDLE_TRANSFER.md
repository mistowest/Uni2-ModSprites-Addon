> Documento em português (pt-BR). A versão canônica em inglês está em [../BUNDLE_TRANSFER.md](../BUNDLE_TRANSFER.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Transferência por Bundles e Importação do Jogo

O `Uni2-ModSprites-Addon` pode importar arquivos de personagem diretamente de uma instalação local do UNI2 e
transportar sprites editáveis entre máquinas como um **bundle** em diretório ou arquivo. Os bundles contêm
apenas PNGs indexados, metadados e paleta opcional; nunca contêm `.cg`, `.ha6`, `.pat` ou outros binários do jogo.

## Importar um personagem diretamente da pasta do jogo

`uni2-sprite game list --root <GAME_DIR>` / MCP `game_list_characters` faz descoberta somente leitura em:

- `<root>/chrNNN` e `<root>/data/chrNNN` (`data`)
- `<root>/UNI2-IM/Packs/*/data/chrNNN` (`pack:<name>`)

Um `<root>` apontando para a pasta do jogo, a pasta `UNI2-IM`, `Packs/`, uma pasta `data/` ou uma pasta direta
`chrNNN` é aceito. Apenas pastas com `chrNNN.cg` são relatadas; arquivos opcionais `.pal`, `.pat`
e `.ha6` aparecem com flags de disponibilidade e podem faltar.

`uni2-sprite game import --root <GAME_DIR> --character chrNNN --out <PROJECT_DIR>` / MCP
`game_import_character` cria um projeto normal copiando os arquivos do candidato selecionado (sem modificar a
pasta do jogo), aplica opcionalmente `--palette FILE.pal` / `palette_path` e extrai os sprites, a menos que
`--no-extract` / `extract=false` seja passado.

- `--source` / `source` seleciona um candidato pelo rótulo (`data`, `pack:<name>`, `custom`),
  pelo caminho relativo da listagem ou pelo caminho absoluto da pasta. Sem ele, o candidato `data` é preferido;
  caso contrário, o primeiro candidato em ordem.
- A pasta do projeto deve ser nova/vazia e ficar fora da raiz do jogo, de qualquer `data/chrNNN` e de
  `UNI2-IM/`. As ferramentas recusam locais de projeto dentro desses caminhos.
- O relatório de importação registra a origem selecionada, disponibilidade dos arquivos, tamanho/hash do `.cg`
  (quando hashes são pedidos na listagem), contagens de sprites e de extração; os dados do jogo nunca são
  gravados.

## Bundles de sprites editáveis

`uni2-sprite bundle export` / MCP `bundle_export` grava todos os sprites editáveis, `--id` / `sprite_ids`
selecionados ou apenas sprites modificados (`--modified` / `only_modified=true`) como:

```
manifest.json
sprites/0000.png       PNG indexado de 8 bits por sprite exportado (id com 4 dígitos)
sprites/0001.png
palette/palette.pal    paleta personalizada opcional do projeto (desative com --no-palette / include_palette=false)
```

O formato do contêiner é escolhido por `--format` / `format` ou inferido pelo caminho de saída:

| Formato | Valor CLI | Caminho típico | Observações |
|---|---|---|---|
| Diretório | `directory` (aliases `dir`, `folder`) | `<dir>` | Gravado como arquivos separados |
| Arquivo ZIP | `zip` | `<file>.zip` | Entradas armazenadas ou deflate bruto, diretório central padrão |
| Arquivo TAR | `tar` | `<file>.tar` | Cabeçalhos ustar, apenas arquivos regulares |
| TAR com gzip | `tar.gz` (aliases `tgz`, `gzip`) | `<file>.tar.gz`, `<file>.tgz` | gzip de membro único envolvendo um TAR |

A exportação de bundle recusa caminhos dentro da pasta do jogo ou da pasta `original/` do projeto. Arquivos
existentes e diretórios não vazios exigem `--force` / `overwrite=true` (o MCP também exige
`confirm_overwrite=true`). Um diretório não vazio sem `manifest.json` nunca é sobrescrito, mesmo com force.
Exportar um subconjunto sem sprites é erro.

### Manifesto

`manifest.json` é JSON UTF-8 com formato `1` e kind `uni2-sprite-bundle`:

```json
{
  "format": 1,
  "kind": "uni2-sprite-bundle",
  "generator": "Uni2-ModSprites-Addon 0.2.0",
  "character": { "id": "chr000", "name": "Hyde", "folder": "Hyde" },
  "project": "My Project",
  "source": { "cgSha256": "<original .cg sha256>" },
  "palette": { "custom": false, "name": "", "file": "" },
  "sprites": [
    {
      "id": 0,
      "name": "000_idle_a.bmp",
      "width": 8,
      "height": 8,
      "modified": true,
      "file": "sprites/0000.png",
      "size": 887,
      "sha256": "<png sha256>"
    }
  ],
  "safety": {
    "gameplayDataModified": false,
    "ha6Modified": false,
    "patModified": false,
    "containsGameArchives": false
  }
}
```

O manifesto carrega apenas identidade do personagem, hashes/tamanhos/dimensões dos PNGs e metadados da
paleta. Nunca lista payloads `.cg`, `.ha6` ou `.pat`.

### Inspecionar e reimportar um bundle

`uni2-sprite bundle inspect --bundle <PATH> [--format F]` / MCP `bundle_inspect` é somente leitura. Valida o
contêiner, manifesto, caminhos, estrutura dos PNGs e paleta opcional, e relata formato, entradas de sprite,
hashes do resumo de entradas, se a paleta está incluída, avisos e `modified_since_export` quando o SHA-256
atual de um sprite difere do `manifest.json` (por exemplo, após editar o PNG externamente).

`uni2-sprite bundle import --project <DIR> --bundle <PATH>` / MCP `bundle_import` reimporta PNGs editados em um
projeto existente com o mesmo character id:

1. Todas as entradas do arquivo são analisadas e limitadas em memória primeiro: caminhos relativos seguros,
   sem duplicatas, sem entradas criptografadas, sem symlinks, sem compressão não suportada, sem ZIP64, CRCs
   válidos, gzip de membro único sem dados extras, apenas arquivos declarados no manifesto, paleta opcional
   válida.
2. O character id do manifesto deve coincidir com o do projeto; cada sprite listado deve ser editável no
   projeto e ter dimensões iguais. Cada PNG é decodificado (indexado de 8 bits por padrão; RGBA só é aceito com
   `--accept-rgba` / `accept_rgba=true` e mapeamento exato sem perdas para a paleta) e testado pelo escritor
   `.cg` antes de qualquer edição ser registrada.
3. Pré-passagem de paleta antes do mapeamento de píxeis: um `palette/palette.pal` declarado é autoritativo. Sem
   paleta declarada, os valores PLTE dos PNGs indexados nos índices usados são comparados com a paleta do
   projeto; quando a paleta do projeto é stock, diferenças consistentes são capturadas como paleta alvo, enquanto
   divergências entre sprites (ou qualquer diferença quando o projeto já tem paleta personalizada) são rejeitadas
   como `palette_inconsistent` / `palette_mismatch`. O índice `0` e índices não usados são ignorados.
4. Cada PNG é decodificado (indexado de 8 bits por padrão; RGBA só é aceito com `--accept-rgba` /
   `accept_rgba=true` e mapeamento exato sem perdas para a paleta alvo, declarada ou capturada) e testado pelo
   escritor `.cg` antes de qualquer edição ser registrada. PNGs indexados cujas entradas PLTE usadas divergem de
   uma paleta declarada são rejeitados como `palette_mismatch`.
5. PNGs alterados viram edições salvas; PNGs iguais ao original revertem uma edição salva existente; PNGs iguais
   ao sprite atual ficam inalterados. PNGs não listados no bundle permanecem intactos.
6. Se a importação substituiria ou removeria uma edição salva existente, o comando é recusado a menos que
   `--force` (CLI) ou `allow_overwrite=true` e `confirm_overwrite=true` (MCP) sejam fornecidos. `--dry-run` /
   `dry_run=true` valida e relata as contagens planejadas sem gravar (a captura de paleta fica apenas em memória).
7. As gravações usam backup/rollback: uma falha ao gravar uma edição, remover uma edição, atualizar
   `edits/edits.json` ou aplicar a paleta restaura os arquivos e a paleta anteriores. Uma paleta alvo declarada
   ou capturada diferente da paleta do projeto é aplicada ao final (`paletteApplied` / MCP `palette_applied`; os
   PNGs editados normalizados carregam a paleta alvo).
8. Divergências de hash do manifesto geram avisos em `bundle_inspect`; não rejeitam um PNG válido. Um
   `palette/palette.pal` carregado é validado, relatado (`palette_included` / `palette_present`) e usado como
   paleta alvo.

### Limites de segurança

- Bundles de arquivo e diretório são limitados a 10.000 entradas, 128 MiB por entrada, 512 MiB de tamanho total
  descompactado e 256 MiB de arquivo; o JSON do manifesto é limitado a 8 MiB.
- Leitores TAR/Diretório rejeitam caminhos absolutos, `..`, barras invertidas, prefixos de unidade, symlinks e
  arquivos especiais; os leitores permitem apenas os arquivos declarados pelo manifesto (`manifest.json`,
  `sprites/NNNN.png`, `palette/palette.pal`).
- A importação de bundle nunca grava dados do jogo, `.ha6` ou `.pat`, nunca cria projetos e nunca altera originais.

## Validar um bundle antes de importar

`uni2-sprite bundle validate --project <DIR> --bundle <PATH> [--format F] [--accept-rgba] [--json]` / MCP
`bundle_validate` (`project_dir`, `bundle_path`, `format` e `accept_rgba` opcionais) verifica um bundle contra um
projeto existente **somente leitura** e relata **todos** os problemas em vez de parar no primeiro erro.
`writesPerformed` / `writes_performed` é sempre `false`: nunca edita o projeto, o bundle, `original/` ou arquivos
do jogo.

O validador aplica as mesmas regras de `bundle import`; um bundle com `valid=true` (`errorCount=0`) e sem sprites
inválidos é aceito pela importação (avisos não bloqueiam a importação). Regras e códigos de problema:

| Escopo | Requisito | Código(s) de problema |
|---|---|---|
| Contêiner | Diretório ou arquivo `.zip`/`.tar`/`.tar.gz`/`.tgz` legível dentro dos limites de segurança; somente `manifest.json` na raiz, `sprites/NNNN.png` declarados e `palette/palette.pal` opcional declarado; sem duplicatas, traversal, caminhos absolutos, symlinks, criptografia, compressão não suportada, ZIP64, CRCs inválidos ou gzip multi-membro/com dados extras | `archive_invalid`, `duplicate_entry`, `unexpected_entry` |
| Manifesto | JSON UTF-8 até 8 MiB, `format` = `1`, `kind` = `uni2-sprite-bundle`; `character.id` canônico em minúsculas `chrNNN` igual ao do projeto; array `sprites` não vazio | `manifest_missing`, `manifest_invalid`, `character_mismatch`, `no_sprites` |
| Paleta | `palette.file` vazio ou exatamente `palette/palette.pal`; `palette.custom=true` exige arquivo; um arquivo declarado deve existir e analisar como `.pal`; um `palette/palette.pal` não declarado é rejeitado. Um arquivo declarado é autoritativo; senão, diferenças consistentes de PLTE em índices usados são capturadas quando a paleta do projeto é stock | `palette_declaration`, `palette_missing`, `palette_invalid`, `palette_unexpected` |
| Consistência de paleta | Valores PLTE de PNGs indexados nos índices usados `1..255` devem casar com a paleta declarada, ou concordar entre si e (em projetos stock) ser capturáveis; índice `0` e índices não usados são ignorados | `palette_mismatch`, `palette_inconsistent` |
| Entrada de sprite | Id inteiro não negativo único de um sprite editável do projeto; `file` exatamente `sprites/%04d.png` para esse id; `width`/`height` positivos no manifesto iguais aos do sprite do projeto e do cabeçalho PNG | `sprite_id_out_of_range`, `sprite_not_editable`, `dimensions_project_mismatch`, `dimensions_manifest_mismatch`, `missing_file` |
| Píxeis do PNG | PNG válido e decodificável; **indexado com paleta de 8 bits** (tipo de cor 3, profundidade 8 bits) a menos que `--accept-rgba` / `accept_rgba=true` seja usado; somente *índices* de paleta são importados | `png_invalid`, `png_decode_failed`, `not_indexed` |
| Somente RGBA | Alfa `0` é o índice transparente `0`; alfa `1..254` é rejeitado; RGB com alfa opaco `255` deve casar com **exatamente um** índice entre `1..255` da paleta alvo (declarada ou capturada, senão a do projeto; o índice 0 é transparência e nunca é comparado). Diagnósticos (contagens de cores/píxeis distintas e amostras de RGB / coordenadas) são sempre calculados para PNGs não indexados; o mapeamento exato só é aceito com `accept_rgba` | `rgba_semi_transparent`, `rgba_unmatched_colours`, `rgba_ambiguous_colours` |
| Spans de alinhamento | Todo píxel não zero deve ficar dentro de um retângulo de alinhamento armazenado dessa imagem no `.cg` do projeto; píxeis fora dos spans são implicitamente transparentes (índice 0). Dimensões e spans não podem mudar | `outside_alignment_span` |
| Teste `.cg` e original | Os píxeis decodificados são gravados em uma **cópia** do `.cg` do projeto com `CgFile::writeImage` (`representable=true` em caso de sucesso); os píxeis originais são lidos apenas para calcular `changed_pixels` (0 significa que o sprite é igual ao original e a importação reverteria uma edição) | `write_probe_failed`, `original_read_failed` |
| Tamanho/hash do manifesto | Tamanho em bytes e SHA-256 do arquivo são comparados com o manifesto e relatados apenas como **avisos**; a importação ignora o `size` do manifesto e aceita PNGs editados externamente | `manifest_size_mismatch`, `manifest_hash_mismatch` |

Cada problema tem `code`, `severity` (`error` ou `warning`), `scope` (`bundle`, `manifest`, `palette` ou
`sprite`), `spriteId`/`sprite_id` (`-1` para problemas de nível de bundle), `file` e `message`. Falhas estruturais
param cedo com um único problema (`archive_invalid`; senão `manifest_missing`; senão `manifest_invalid`); todas
as outras regras de bundle e sprite são verificadas e todos os problemas são coletados. `valid` é verdadeiro
somente quando `errorCount == 0`; o `valid` de um sprite é verdadeiro quando ele não tem problema de severidade
error, e as contagens do bundle cobrem problemas de bundle e por sprite.

O resultado contém um registro por sprite do manifesto com todas as medições, mesmo quando outra verificação
falhou: `id`, `name`, `file`, `present`, `projectSpriteFound`, `manifestWidth`/`manifestHeight`,
`actualWidth`/`actualHeight`, `projectWidth`/`projectHeight`, `colorType`, `bitDepth`, `indexed`,
`mappedFromRgba`, `sizeMatches`, `hashMatches`, `pixelCount`, `changedPixels`, `outsideSpanNonZero`,
`semiTransparentPixels`, `unmatchedColors`, `unmatchedPixels`, `ambiguousColors`, `ambiguousPixels`,
`representable`, `valid` e `issues[]` (o MCP usa `snake_case`, por exemplo `project_sprite_found`,
`outside_span_nonzero`, `mapped_from_rgba`). Campos de nível de bundle são `valid`,
`characterId`/`character_id`, `projectCharacterId`/`project_character_id`, `acceptRgba`/`accept_rgba`,
`errorCount`/`error_count`, `warningCount`/`warning_count`, `spriteCount`/`sprite_count`,
`validSpriteCount`/`valid_sprite_count`, `invalidSpriteCount`/`invalid_sprite_count`, `issues[]` e
`writesPerformed`/`writes_performed` (`false`).

A CLI retorna `0` quando válido e `1` quando inválido (ou em erros operacionais como caminho ausente, projeto
ilegível ou formato desconhecido, que retornam `{ "ok": false, "error": ... }`); na saída JSON `ok` espelha
`valid`. O MCP retorna um resultado normal com `ok=true` e `valid=false` para um bundle inválido (erros
operacionais retornam `isError: true`). A referência completa de regras por sprite e códigos de problema está na
Skill `validate-bundle` (`skills/workflows/validate-bundle/SKILL.md`).

## Resumo CLI e MCP

| Ação | CLI | MCP |
|---|---|---|
| Listar personagens de uma pasta do jogo | `uni2-sprite game list --root DIR [--hashes]` | `game_list_characters` |
| Criar projeto a partir de arquivos do jogo | `uni2-sprite game import --root DIR --character chrNNN --out PROJECT` | `game_import_character` |
| Exportar bundle editável | `uni2-sprite bundle export --project PROJECT --out PATH [--format F] [--id N ...] [--modified] [--no-palette] [--force]` | `bundle_export` |
| Validar bundle somente leitura | `uni2-sprite bundle validate --project PROJECT --bundle PATH [--format F] [--accept-rgba] [--json]` | `bundle_validate` |
| Inspecionar bundle | `uni2-sprite bundle inspect --bundle PATH [--format F]` | `bundle_inspect` |
| Importar bundle para um projeto | `uni2-sprite bundle import --project PROJECT --bundle PATH [--format F] [--accept-rgba] [--dry-run] [--force]` | `bundle_import` |

## Exemplos

```bash
# Descobrir e importar diretamente de uma instalação do jogo (arquivos do jogo são somente leitura)
uni2-sprite game list --root "/games/UNI2" --hashes
uni2-sprite game import --root "/games/UNI2" --character chr000 --out /work/character

# Exportar, editar em outro local, validar, inspecionar e reimportar
uni2-sprite bundle export --project /work/character --out /work/character-bundle.zip --format zip
uni2-sprite bundle validate --project /work/character --bundle /work/character-bundle.zip --format zip
uni2-sprite bundle validate --project /work/character --bundle /work/character-bundle.zip --json
uni2-sprite bundle inspect --bundle /work/character-bundle.zip
uni2-sprite bundle import --project /work/character --bundle /work/character-bundle.zip --dry-run
uni2-sprite bundle import --project /work/character --bundle /work/character-bundle.zip

# Inspecionar diagnósticos RGBA antes de decidir se o mapeamento RGBA exato é aceitável
uni2-sprite bundle validate --project /work/character --bundle /work/rgba-bundle.zip --accept-rgba --json
```

```json
{"name": "bundle_export", "arguments": {"project_dir": "/work/character",
  "output_path": "/work/character-bundle.tar.gz"}}
```

```json
{"name": "bundle_validate", "arguments": {"project_dir": "/work/character",
  "bundle_path": "/work/character-bundle.tar.gz", "format": "tar.gz"}}
```

```json
{"name": "bundle_import", "arguments": {"project_dir": "/work/character",
  "bundle_path": "/work/character-bundle.tar.gz", "dry_run": true}}
```

## Limitações

- Bundles carregam apenas sprites editáveis 8bpp typeId 0 como PNGs indexados; dimensões e spans de
  alinhamento armazenados continuam imutáveis. PNGs não indexados são rejeitados a menos que o mapeamento RGBA
  exato seja explicitamente permitido.
- Arquivos ZIP não são ZIP64, criptografados ou multi-disco; TAR usa entradas ustar de arquivo regular sem
  hardlinks/symlinks; gzip deve ser membro único sem bytes extras.
- A importação de bundle pode trocar a paleta do projeto uma única vez (arquivo declarado ou diferenças PLTE
  consistentes capturadas em projeto stock); paletas conflitantes entre sprites são rejeitadas em vez de
  parcialmente importadas. Somente índices são importados, então um PNG recolorecido externamente ainda depende
  de sua PLTE/paleta alvo. Paletas exportadas são opcionais (`--no-palette` / `include_palette=false`).
- `bundle validate` / `bundle_validate` é somente leitura e valida contra o `.cg` de um projeto; relata medições
  por sprite e todos os problemas, mas não renderiza nem carrega sprites no jogo. Um relatório válido não é
  validação no jogo (**Em investigação**; veja [MOD_BUILDING.md](MOD_BUILDING.md) e a Skill `validate-bundle`).
- A descoberta varre o layout de pastas documentado; não descompacta arquivos de jogo arbitrários. Sprites
  importados continuam sujeitos à mesma limitação de validação no jogo que o restante do pipeline (renderização
  no jogo está **Em investigação**; veja [MOD_BUILDING.md](MOD_BUILDING.md)).
