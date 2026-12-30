# Londrekia — paletas

- `.pal` stock: 133136 bytes, 130 linhas de 256 cores RGBA (1024 bytes por linha) após um cabeçalho de 16 bytes.
- Paleta ativa padrão do projeto: linha 0 da `.pal` stock (fallback: paleta embutida do `.cg` com alpha opaco).
- O `.cg` contém oito paletas embutidas de 1024 bytes em `0x14`; a primeira é lida como referência.
- Transparência é sempre o índice 0, nunca o byte alpha da paleta.
- Paleta customizada: `uni2-sprite palette set --project DIR --pal FILE.pal` (`.pal` customizado do UNI2-IM) ou MCP `palette_write_custom` + `palette_set_project`.
- Um pacote de variação pode incluir `palette.pal` (opcional). O add-on nativo o valida, sintetiza a `.pal` de jogo com 130 linhas e a instala atomicamente com o `.cg` em `Mods/data/chrNNN/chrNNN.pal`; arquivos `.cg`/`.pal` não gerenciados bloqueiam o par. A captura da `.pal` dentro do jogo ainda não foi verificada aqui.

A autoria detalhada de paletas pertence ao PAL Color Studio; veja `docs/PALETTE_STUDIO.md`.
