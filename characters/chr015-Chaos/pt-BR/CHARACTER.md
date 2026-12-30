# Chaos (chr015)

- Pasta de assets: `data/chr015/` (as cópias da auditoria ficam fora do repositório).
- Nome interno da pasta no catálogo: `Chaos`.
- Status automatizado: **Suportado (automatizado)** — extração, edição, importação, reconstrução e pacote validados por teste automatizado (`uni2-sprite-audit`).
- Status dentro do jogo: **Em investigação** — não executado dentro do jogo neste ambiente; veja `VALIDATION_REPORT.md`.

## Arquivos originais

| Arquivo | Tamanho (bytes) | SHA-256 |
|---|---:|---|
| `chr015.cg` | 51940832 | `f5b3fbd4c8f57cefae8e75f2f755b08e84358f7a83f3876e2d3a4c4f7c090024` |
| `chr015.pal` | 133136 | `7faba9332d56df6d038323a02449f793300feb6fbfa30fc265cd37b5d1f72804` |
| `chr015.pat` | 3619869 | `9302a7c35f3824e780321662b638ab70fb10e8da671023744634c464a3fcad4f` |
| `chr015.ha6` | 576706 | `f00c103c73d2e601ad77382f1ba01adc368cb835a68eb5b08c797a59f2ccbf14` |

## Resumo técnico

- Imagens `.cg`: 732 (732 editáveis, 0 não suportadas, 0 não usadas).
- Sequências `.ha6`: 1000; usos de camadas `.pat`: 840.
- Linhas da `.pal` stock: 130.
- Bytes de píxeis: 51527680; tamanho do `.cg`: 51940832 bytes.
- `inPlaceSafe`: true (spans sobrepostos: 0, fora dos limites: 0).

Fontes: `knowledge/index.json` (fato `character-chr015`), relatório da auditoria gerado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
