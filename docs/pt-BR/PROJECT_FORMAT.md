> Documento em português (pt-BR). A versão canônica em inglês está em [../PROJECT_FORMAT.md](../PROJECT_FORMAT.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Formato de Projeto

Um projeto Uni2-ModSprites-Addon é um diretório autossuficiente que contém arquivos originais, saída da extração, edições
e uma paleta personalizada opcional. Nada fora da pasta do projeto é modificado pelas operações de edição.

```
<project>/
  project.json
  original/
    chrNNN.cg            required
    chrNNN.pal           optional (stock palette)
    chrNNN.pat           optional (read-only animation/atlas data)
    chrNNN.ha6           optional (read-only animation sequences)
  extracted/
    catalog.json
    sprites/NNNN.png     8-bit indexed PNG, one per supported .cg image
    metadata/NNNN.json   per-sprite metadata and animation uses
  edits/
    edits.json           index of saved edits (optional; created on first save)
    sprites/NNNN.png     edited indexed PNGs (only modified sprites)
  palette/
    palette.pal          optional custom UNI2-IM palette (1024-byte row)
  automation/            optional Lua scripts (never required by the tool)
```

Os caminhos são fixos; as ferramentas os calculam em relação à raiz do projeto, de modo que um projeto pode ser movido ou copiado.

## `project.json`

Gravado com formato 1, gerador `Uni2-ModSprites-Addon 0.1.0`. Campos importantes:

| Campo | Significado |
|---|---|
| `format` | versão do formato de projeto (`1`) |
| `generator` | nome e versão da ferramenta que gravou o arquivo |
| `name` | nome do projeto visível ao usuário |
| `character.id` / `character.number` / `character.name` / `character.folder` | derivados dos arquivos `chrNNN` fornecidos e da tabela de personagens compartilhada |
| `originals[]` | caminho relativo, tamanho e SHA-256 de cada arquivo original copiado |
| `palette` | modo da paleta (`stock` / `custom`), metadados da paleta anexada |
| `source` | caminhos/tamanhos/hashes originais dos arquivos de entrada (informativo) |

Carregar um projeto recalcula os hashes dos arquivos em `original/` e falha se um original estiver ausente ou alterado. `original/` é
imutável do ponto de vista da ferramenta: a recuperação significa substituir o projeto.

## `extracted/catalog.json`

Contém:

- `character` (`id`, `name`, `folder`), estatísticas de origem para `.cg`, `.pat`, `.ha6`, `.pal`
- `sprites[]`: `id`, `name`, `file` (`sprites/NNNN.png`), `width`, `height`, `editable`, `unused`, `issue`,
  `referenceCount`, `tags`
- `sequences[]`: `id`, `name` (prévia ASCII), `frameCount`, `totalDuration`, `cgLayerCount`, `patLayerCount`,
  `spriteIds`

## `extracted/sprites/NNNN.png`

- PNG indexado de 8 bits (tipo de cor 3), mesma largura/altura dos limites da imagem `.cg`.
- O índice 0 da paleta é transparente; os índices 1..255 vêm da paleta ativa do projeto. A paleta do PNG é
  gravada usando `workingPngPalette(project)`: opacidade forçada para índice > 0, índice 0 totalmente transparente.
- Os valores dos pixels são índices de paleta. A importação preserva os índices e nunca faz quantização.

Projetos mais antigos podem ser regenerados com `uni2-sprite extract --project DIR --force`.

## `extracted/metadata/NNNN.json`

Metadados por sprite: dimensões, retângulo de limites, `typeId`, `bpp`, `supported`, `unused`, `writableSpans`
(retângulos de alinhamento usados para edição), `animations` (referências de sequência) e `uses` (quadros/camadas/deslocamentos).
Use este arquivo, ou o MCP `format_inspect_cg_image`, para planejar a arte dentro dos spans graváveis.

## `edits/edits.json` e `edits/sprites/`

- `edits/edits.json` lista todos os sprites editados (id, dimensões, caminho do PNG, SHA-256, contagem de pixels alterados,
  carimbo de data/hora do modelo) e registra o hash do `.cg` original contra o qual foi validado.
- `edits/sprites/NNNN.png` são PNGs indexados de 8 bits que passaram pela validação de importação (`CgFile::writeImage` nos
  bytes originais, dentro dos spans, mesmas dimensões).
- Reverter um sprite remove seu PNG e sua entrada no índice.
- `reconstructProjectCg` percorre `edits/sprites`, valida cada edição novamente e regrava apenas os bytes de pixels alterados
  em uma cópia de `original/chrNNN.cg`.

## `palette/palette.pal`

Presente apenas quando uma paleta personalizada está anexada (`uni2-sprite palette set`, MCP `palette_write_custom` +
`palette_set_project`). Armazenada como um único contêiner de paleta UNI2-IM (`pal::serializeFile`: cabeçalho contado de 16 bytes
+ linha RGBA de 1024 bytes + trailer `UNI2IMPL` de 136 bytes com nome/criador/descrição). Removê-la (`palette reset`,
`palette_clear_project`) restaura a linha 0 padrão / as prévias de paleta incorporadas. Ao construir um pacote, esta paleta
pode ser incorporada como `palette.pal` (ou fornecer outra diferente com `--palette`).

## Pacote de variação (`manifest.json`)

Construído por `uni2-sprite build` / MCP `variation_build` / pelo editor, validado por `package validate`:

```
<outputRoot>/<CharacterFolder>/<VariantName>/
  manifest.json
  sprites/chrNNN.cg
  palette.pal            (optional)
```

Os pacotes atuais usam **manifesto formato 2** (`kind: "uni2-sprite-variant"`): apenas `manifest.json`,
`sprites/chrNNN.cg` e o `palette.pal` opcional são gravados. Pacotes legados formato 1 (que também carregam
arquivos `sprites/NNNN.png` editados) continuam legíveis pela validação; `tools/assemble_mod.py` compila entradas
formato 1 ou 2 para o formato 2.

| Campo | Conteúdo |
|---|---|
| `format`, `kind`, `generator` | `2`, `uni2-sprite-variant`, `Uni2-ModSprites-Addon 0.1.0` |
| `id`, `name`, `version`, `author`, `description` | identidade da variação; `id` é um slug `[a-z0-9][a-z0-9._-]{0,63}`; `name` também é o nome da pasta e deve ser um nome de pasta seguro para Windows |
| `character` | `{id, name, folder}` |
| `assets[]` | `{target, path, size, sha256}`; o destino deve ser `data/chrNNN/chrNNN.cg` (destinos `.pat` são rejeitados) e o caminho é `sprites/chrNNN.cg` |
| `sprites[]` | entradas somente de metadados `{id, width, height}` para cada sprite editado; `path`, `size` e `sha256` (ou qualquer outro campo) são rejeitados no formato 2. O formato legado 1 usa `{id, path, size, sha256, width, height}` e seus PNGs devem corresponder ao hash e fazer round-trip com os píxeis do `.cg` |
| `palette` | `null` ou `{path: "palette.pal", size, sha256, name}` |
| `safety` | `{gameplayDataModified:false, ha6Modified:false, scriptFilesModified:false, allowedTargetsOnly:true}` |
| `source` | `{tool, originalCgSha256, rebuiltCgSha256, editedSprites}` |

A validação rejeita travessia de caminho, caminhos absolutos, arquivos desconhecidos/inesperados (incluindo qualquer `.png` no
formato 2), tamanhos/hashes incompatíveis, destinos inseguros (qualquer coisa fora de `data/<chr>/<chr>.cg`),
`.ha6`/scripts/dados de jogabilidade e arquivos compactados corrompidos; o formato 2 também verifica `id`/`width`/`height`
de cada sprite contra os slots de imagem do `.cg` analisado. Veja [SPRITE_RECONSTRUCTION.md](SPRITE_RECONSTRUCTION.md) e
[MOD_BUILDING.md](MOD_BUILDING.md).

## Bundles de sprites editáveis (exportação/importação)

Um projeto também pode ser exportado como um **bundle** editável (`uni2-sprite bundle export` / MCP `bundle_export`)
sem reconstruir arquivos `.cg`. Um bundle é um diretório ou arquivo (`zip`, `tar`, `tar.gz`/`tgz`) com
`manifest.json`, `sprites/NNNN.png` (PNGs indexados de 8 bits) e um `palette/palette.pal` opcional carregando a
paleta personalizada do projeto. `bundle import` valida o manifesto e o character id, roda a pré-passagem de
paleta (`palette/palette.pal` declarado é autoritativo; senão, diferenças consistentes de PLTE nos índices usados
são capturadas quando a paleta do projeto é stock), aplica PNGs alterados em `edits/` de forma transacional
(revertendo sprites iguais ao original, deixando sprites não listados intocados), aplica a paleta alvo ao final
(`paletteApplied` / `palette_applied`; os PNGs editados normalizados carregam essa paleta) e rejeita
dimensões/spans incompatíveis ou divergências de paleta (`palette_mismatch` / `palette_inconsistent`) antes de
gravar. Veja [BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md) para o schema do manifesto, limites de arquivo e regras de
sobrescrita.
