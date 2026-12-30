> Documento em português (pt-BR). A versão canônica em inglês está em [../SPRITE_EXTRACTION.md](../SPRITE_EXTRACTION.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Extração de Sprites

## Entradas

Arquivos originais de personagem dentro de uma pasta de dados do jogo, por exemplo `data/chr007/chr007.{cg,pal,pat,ha6}`. Este
repositório não distribui nenhum arquivo do jogo. As pastas de personagem são descobertas por `character_discover` (pastas
chamadas `chrNNN` contendo `chrNNN.cg`), ou fornecidas explicitamente à CLI/editor.

## Pipeline

1. `project create` copia o `.cg` fornecido (obrigatório) e `.pal`, `.pat`, `.ha6` (opcionais) para
   `<project>/original/` e registra tamanhos + SHA-256 em `project.json`. A extração é executada imediatamente, a menos que
   `--no-extract` seja usado.
2. **CgFile::parse** valida toda a tabela antes de qualquer outra coisa: cabeçalho, tabela de imagens, registros de
   alinhamento, offsets/comprimentos dos spans. Estatísticas: páginas, contagem de alinhamentos, contagem de imagens,
   imagens não usadas/não suportadas, bytes de píxeis, spans sobrepostos/fora dos limites, `inPlaceSafe`.
3. **PatFile::parse** (se presente) e **Ha6File::parse** (se presente) coletam informações de camada/sequência/quadro.
4. **Catálogo** liga sprites a sequências `.ha6` e camadas `.pat` e grava `extracted/catalog.json`:
   - `character`, `source` (tamanhos/hashes), estatísticas de `cg`/`pat`/`ha6`
   - `sprites`: id, name, file, dimensões, flag de editabilidade, flag de não uso, problema, contagem de referências
   - `sequences`: id, name (prévia ASCII), frameCount, totalDuration, cgLayerCount, patLayerCount, ids de sprites
5. Para cada imagem suportada:
   - `CgFile::readImage` produz o bitmap 8bpp do tamanho dos limites (índices de paleta, 0 = transparente). Píxeis fora dos
     spans dentro dos limites permanecem 0.
   - O bitmap é codificado como PNG indexado de 8 bits (`extracted/sprites/NNNN.png`) com a paleta ativa de prévia, sem
     quantização e sem conversão para RGBA. O índice 0 é marcado como transparente.
   - `extracted/metadata/NNNN.json` armazena dimensões, limites, tipo, bpp, uso (`animations`, `uses`).
6. Imagens não suportadas nunca são gravadas como sprites; elas permanecem listadas no catálogo com `editable: false` e uma
   descrição de `issue`. Personagens originais não têm nenhuma.

## Paleta ativa usada para prévias

A renderização da prévia resolve a paleta ativa nesta ordem:

1. Paleta personalizada anexada ao projeto (`palette/palette.pal`, 1024 bytes), senão
2. Linha 0 do `.pal` original copiado para o projeto, senão
3. A paleta embutida no `.cg` (alfa forçado como opaco).

O índice 0 é sempre transparente independentemente do alfa da paleta.

## Determinismo e integridade

- A extração é determinística para as mesmas entradas.
- `extract --force` extrai novamente; sem `--force`, os arquivos existentes são mantidos e relatados como `already_present`.
- A integridade do projeto (`validate` / `project_integrity`) recalcula os hashes de `original/` contra `project.json` e
  relata arquivos ausentes/alterados.

## Estatísticas de personagens grandes (auditoria, build instalada)

Todo personagem original tem 1000 sequências `.ha6` e 130 linhas `.pal`; as contagens de imagens `.cg` variam de 603 (Mika)
a 1598 (Izumi), e os tamanhos de arquivo de ~31.5 MB (Linne) a ~143.2 MB (Waldstein). Veja
[CHARACTER_COMPATIBILITY.md](CHARACTER_COMPATIBILITY.md).

## Ferramentas

- CLI: `uni2-sprite extract --project DIR [--id N] [--force] [--json]`, `uni2-sprite inspect cg FILE [--json]`.
- MCP: `project_extract`, `format_inspect_cg`, `format_inspect_cg_image`, `format_inspect_palette`,
  `format_inspect_pat`, `format_inspect_ha6`, `animation_list`, `animation_info`, `animation_sprites`,
  `sprite_list`, `sprite_info`.
