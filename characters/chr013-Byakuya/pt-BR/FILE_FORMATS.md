# Byakuya — formatos de arquivo

| Formato | Arquivo | Leitura | Escrita | Observação |
|---|---|---|---|---|
| `.cg` (BMP Cutter3) | `chr013.cg` | completa | somente bytes de píxeis de imagens editadas | 8bpp, `typeId=0`, spans inline, `copyFlag=0`; 650 imagens |
| `.pal` stock | `chr013.pal` | completa (linhas de 1024 bytes) | nunca | 130 linhas; a linha 0 é a paleta ativa padrão |
| `.pat` | `chr013.pat` | estrutural/estatística | nunca | atlas true-colour DXT5; 3009 usos de camada |
| `.ha6` | `chr013.ha6` | sequências, quadros, durações, referências | nunca | 1000 sequências; nomes Shift-JIS não decodificados |

Formatos de saída: PNG indexado de 8 bits (sprites de trabalho) e pacote de variação Tipo B com manifesto formato 2 (`manifest.json` + `sprites/chr013.cg` + `sprites/csel_chr013.cg`/`sprites/ava_chr013.cg` derivados opcionais + `palette.pal` opcional).
