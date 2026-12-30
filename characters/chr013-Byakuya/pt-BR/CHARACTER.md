# Byakuya (chr013)

- Pasta de assets: `data/chr013/` (as cópias da auditoria ficam fora do repositório).
- Nome interno da pasta no catálogo: `Byakuya`.
- Status automatizado: **Suportado (automatizado)** — extração, edição, importação, reconstrução e pacote validados por teste automatizado (`uni2-sprite-audit`).
- Status dentro do jogo: **Em investigação** — não executado dentro do jogo neste ambiente; veja `VALIDATION_REPORT.md`.

## Arquivos originais

| Arquivo | Tamanho (bytes) | SHA-256 |
|---|---:|---|
| `chr013.cg` | 32503840 | `fbbb5f7f15abbfb2f7812d7517fcb8f7d9f25fbb39cf2049e2e8114ab3f7bf79` |
| `chr013.pal` | 133136 | `ec2e8682a3684fddb3f9f50ff22b326799648b0539de08f7cedba5b8efe43c08` |
| `chr013.pat` | 4867785 | `9cbfeba79ef1b1cd8344b23484c20cd5b1e8f1bb58fc1a4c3758375352af1afc` |
| `chr013.ha6` | 486295 | `4a83b6d9655cfc77b9f907422c1c912c2de994c90fd546d9611681982801bf49` |

## Resumo técnico

- Imagens `.cg`: 650 (650 editáveis, 0 não suportadas, 0 não usadas).
- Sequências `.ha6`: 1000; usos de camadas `.pat`: 3009.
- Linhas da `.pal` stock: 130.
- Bytes de píxeis: 32222208; tamanho do `.cg`: 32503840 bytes.
- `inPlaceSafe`: true (spans sobrepostos: 0, fora dos limites: 0).

Fontes: `knowledge/index.json` (fato `character-chr013`), relatório da auditoria gerado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
