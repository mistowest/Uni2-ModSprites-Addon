# Londrekia — paletas

- `.pal` stock: 133136 bytes, 130 linhas de 256 cores RGBA (1024 bytes por linha) após um cabeçalho de 16 bytes.
- Paleta ativa padrão do projeto: linha 0 da `.pal` stock (fallback: paleta embutida do `.cg` com alpha opaco).
- O `.cg` contém oito paletas embutidas de 1024 bytes em `0x14`; a primeira é lida como referência.
- Transparência é sempre o índice 0, nunca o byte alpha da paleta.
- Paleta customizada: `uni2-sprite palette set --project DIR --pal FILE.pal` (`.pal` customizado do UNI2-IM) ou MCP `palette_write_custom` + `palette_set_project`.
- Um pacote de variação pode incluir `palette.pal` (opcional). Para cada pacote válido em `Packs/ModSprites/<Character>/<Variation>/`, o add-on nativo gera uma paleta selecionável de linha única de 1176 bytes em `Palettes/<Character>/<Variation>.pal` a partir de `palette.pal` (preferido) ou da paleta embutida do `.cg` (índice 0 normalizado para o stock, alpha opaco); arquivos `.pal` existentes não relacionados nunca são sobrescritos. Selecionar essa paleta no jogo ativa a variação correspondente para aquele lado; em batalha o add-on troca o `.cg` do pacote em memória por meio de um shadow palette owner (nenhum `.cg` é gravado em `Mods/`), enquanto seleções stock/estrangeiras e telas fora da batalha mantêm os sprites originais. A captura da `.pal` e a renderização do shadow owner ainda não foram verificadas aqui.

A autoria detalhada de paletas pertence ao PAL Color Studio; veja `docs/PALETTE_STUDIO.md`.
