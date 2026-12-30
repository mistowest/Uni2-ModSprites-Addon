# Londrekia — mapeamento sprite ↔ animação

- Origem: `chr018.ha6`, lido somente para leitura pelo núcleo compartilhado (`src/formats/src/Ha6File.cpp`, `src/extraction/src/Catalog.cpp`).
- Sequências: 1000; cada sequência tem `id`, `name`, `frameCount`, `totalDuration`, `cgLayerCount`, `patLayerCount` e uma lista de ids de sprites em `extracted/catalog.json` (seção `sequences`).
- Cada `extracted/metadata/NNNN.json` lista as sequências que usam o sprite (`animations`) e usos detalhados (`uses`).
- Referências de camada `.pat`: 2909 (não editáveis).
- Nomes de sequência: bytes Shift-JIS aparecem só como prévia ASCII (`?` para não ASCII); o significado de `PPTP` (partes 992+) não foi determinado.
- `.ha6` nunca é modificado; variações de sprite não alteram o mapeamento de animações.

Consulta: MCP `animation_list`, `animation_info`, `animation_sprites`, `animation_check`; CLI `uni2-sprite list/inspect`.
