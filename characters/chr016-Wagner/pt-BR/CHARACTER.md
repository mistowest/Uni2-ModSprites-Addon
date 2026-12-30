# Wagner (chr016)

- Pasta de assets: `data/chr016/` (as cópias da auditoria ficam fora do repositório).
- Nome interno da pasta no catálogo: `Wagner`.
- Status automatizado: **Suportado (automatizado)** — extração, edição, importação, reconstrução e pacote validados por teste automatizado (`uni2-sprite-audit`).
- Status dentro do jogo: **Em investigação** — não executado dentro do jogo neste ambiente; veja `VALIDATION_REPORT.md`.

## Arquivos originais

| Arquivo | Tamanho (bytes) | SHA-256 |
|---|---:|---|
| `chr016.cg` | 57445256 | `7ae701bdf90d725fc410e7a04e578735e251c928289624c0c2f9e524faa9fabd` |
| `chr016.pal` | 133136 | `7ce7f3ce0c69bbfacdbcb50bbf1c4a241caa26c8d92b7f7737665dc8739367f7` |
| `chr016.pat` | 3949224 | `54ffe8bccec010fd9f8d362e89ecc4883e840788846b3b48c22c73106adf0b76` |
| `chr016.ha6` | 636393 | `e797604f5b93211aea1a5dce147aff832d4e663427ef81e6477f10cf5902d9c2` |

## Resumo técnico

- Imagens `.cg`: 714 (714 editáveis, 0 não suportadas, 0 não usadas).
- Sequências `.ha6`: 1000; usos de camadas `.pat`: 1713.
- Linhas da `.pal` stock: 130.
- Bytes de píxeis: 57020416; tamanho do `.cg`: 57445256 bytes.
- `inPlaceSafe`: true (spans sobrepostos: 0, fora dos limites: 0).

Fontes: `knowledge/index.json` (fato `character-chr016`), relatório da auditoria gerado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
