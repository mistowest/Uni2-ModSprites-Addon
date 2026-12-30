# Tsurugi (chr019)

- Pasta de assets: `data/chr019/` (as cópias da auditoria ficam fora do repositório).
- Nome interno da pasta no catálogo: `Tsurugi`.
- Status automatizado: **Suportado (automatizado)** — extração, edição, importação, reconstrução e pacote validados por teste automatizado (`uni2-sprite-audit`).
- Status dentro do jogo: **Em investigação** — não executado dentro do jogo neste ambiente; veja `VALIDATION_REPORT.md`.

## Arquivos originais

| Arquivo | Tamanho (bytes) | SHA-256 |
|---|---:|---|
| `chr019.cg` | 75895592 | `55b8d6f4cf3b7471f0241987c7939a5c6605d8daf1c166b20d1abb601ca2b259` |
| `chr019.pal` | 133136 | `3006893ed38d972ff2d317c6b1502b19f7be3de9dbe9727c49a3550e8eb0599a` |
| `chr019.pat` | 4172286 | `8609d8e74e54a93a29d1027b9a544a197ea96834f7032b33d933f3590181b5e2` |
| `chr019.ha6` | 416719 | `b78678ab7cde763c73c1cad78d2fe47395036e8ee999dabb59039f623c731279` |

## Resumo técnico

- Imagens `.cg`: 748 (748 editáveis, 0 não suportadas, 0 não usadas).
- Sequências `.ha6`: 1000; usos de camadas `.pat`: 456.
- Linhas da `.pal` stock: 130.
- Bytes de píxeis: 75381760; tamanho do `.cg`: 75895592 bytes.
- `inPlaceSafe`: true (spans sobrepostos: 0, fora dos limites: 0).

Fontes: `knowledge/index.json` (fato `character-chr019`), relatório da auditoria gerado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
