# Mika (chr021)

- Pasta de assets: `data/chr021/` (as cópias da auditoria ficam fora do repositório).
- Nome interno da pasta no catálogo: `Mika`.
- Status automatizado: **Suportado (automatizado)** — extração, edição, importação, reconstrução e pacote validados por teste automatizado (`uni2-sprite-audit`).
- Status dentro do jogo: **Em investigação** — não executado dentro do jogo neste ambiente; veja `VALIDATION_REPORT.md`.

## Arquivos originais

| Arquivo | Tamanho (bytes) | SHA-256 |
|---|---:|---|
| `chr021.cg` | 53220944 | `fe7941e5a6a3aa6ef3dee38d4debf4e6186e0cc88b8f1150ad559041eee245f6` |
| `chr021.pal` | 133136 | `89666e938d98c95398e0c68441c4e9ee88033ac566888eef5888b03076341735` |
| `chr021.pat` | 3157923 | `1a0839fabbfa9f9f684576530c06d59c4e1a0c90c4ebb18d1d83aa837f907545` |
| `chr021.ha6` | 491972 | `6de76a8b76562244b3e736d0cb7cdb7c074da663e32390f90844c3349a805cc7` |

## Resumo técnico

- Imagens `.cg`: 603 (603 editáveis, 0 não suportadas, 0 não usadas).
- Sequências `.ha6`: 1000; usos de camadas `.pat`: 542.
- Linhas da `.pal` stock: 130.
- Bytes de píxeis: 52839424; tamanho do `.cg`: 53220944 bytes.
- `inPlaceSafe`: true (spans sobrepostos: 0, fora dos limites: 0).

Fontes: `knowledge/index.json` (fato `character-chr021`), relatório da auditoria gerado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
