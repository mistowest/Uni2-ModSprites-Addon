# Gordeau — formatos de arquivo

| Formato | Arquivo | Leitura | Escrita | Observação |
|---|---|---|---|---|
| `.cg` (BMP Cutter3) | `chr005.cg` | completa | somente bytes de píxeis de imagens editadas | 8bpp, `typeId=0`, spans inline, `copyFlag=0`; 807 imagens |
| `.pal` stock | `chr005.pal` | completa (linhas de 1024 bytes) | nunca | 130 linhas; a linha 0 é a paleta ativa padrão |
| `.pat` | `chr005.pat` | estrutural/estatística | nunca | atlas true-colour DXT5; 556 usos de camada |
| `.ha6` | `chr005.ha6` | sequências, quadros, durações, referências | nunca | 1000 sequências; nomes Shift-JIS não decodificados |

Formatos de saída: PNG indexado de 8 bits (sprites de trabalho) e pacote de variação Tipo B com manifesto formato 2 (`manifest.json` + `sprites/chr005.cg` + `sprites/csel_chr005.cg`/`sprites/ava_chr005.cg` derivados opcionais + `palette.pal` opcional).
