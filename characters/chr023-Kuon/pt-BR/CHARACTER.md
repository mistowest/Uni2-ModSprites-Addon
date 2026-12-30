# Kuon (chr023)

- Pasta de assets: `data/chr023/` (as cópias da auditoria ficam fora do repositório).
- Nome interno da pasta no catálogo: `Kuon`.
- Status automatizado: **Suportado (automatizado)** — extração, edição, importação, reconstrução e pacote validados por teste automatizado (`uni2-sprite-audit`).
- Status dentro do jogo: **Em investigação** — não executado dentro do jogo neste ambiente; veja `VALIDATION_REPORT.md`.

## Arquivos originais

| Arquivo | Tamanho (bytes) | SHA-256 |
|---|---:|---|
| `chr023.cg` | 77664736 | `d14a1e56333e49cd4c0fabfc10549983c579500400c4321016946c54e1c11809` |
| `chr023.pal` | 133136 | `dc1d0834592707693e9beeee2bcd67f0b8653159722a1c99fa2accdda53bfede` |
| `chr023.pat` | 7771754 | `bac3aa7b720251c779360582e4ed939148ea81e361ea6f37fd2f87af15aa59d8` |
| `chr023.ha6` | 576914 | `1618bb176f7228993a1df1811d7370b9a66398ab5dc67473bb52cae3ff2292af` |

## Resumo técnico

- Imagens `.cg`: 670 (670 editáveis, 0 não suportadas, 0 não usadas).
- Sequências `.ha6`: 1000; usos de camadas `.pat`: 2858.
- Linhas da `.pal` stock: 130.
- Bytes de píxeis: 77144064; tamanho do `.cg`: 77664736 bytes.
- `inPlaceSafe`: true (spans sobrepostos: 0, fora dos limites: 0).

Fontes: `knowledge/index.json` (fato `character-chr023`), relatório da auditoria gerado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
