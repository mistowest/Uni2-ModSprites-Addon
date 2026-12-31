# Mika — formatos de arquivo

| Formato | Arquivo | Leitura | Escrita | Observação |
|---|---|---|---|---|
| `.cg` (BMP Cutter3) | `chr021.cg` | completa | somente bytes de píxeis de imagens editadas | 8bpp, `typeId=0`, spans inline, `copyFlag=0`; 603 imagens |
| `.pal` stock | `chr021.pal` | completa (linhas de 1024 bytes) | nunca | 130 linhas; a linha 0 é a paleta ativa padrão |
| `.pat` | `chr021.pat` | estrutural/estatística | nunca | atlas true-colour DXT5; 542 usos de camada |
| `.ha6` | `chr021.ha6` | sequências, quadros, durações, referências | nunca | 1000 sequências; nomes Shift-JIS não decodificados |

Formatos de saída: PNG indexado de 8 bits (sprites de trabalho) e pacote de variação Tipo B com manifesto formato 2 (`manifest.json` + `sprites/chr021.cg` + `sprites/csel_chr021.cg`/`sprites/ava_chr021.cg` derivados opcionais + `palette.pal` opcional).
