# Hilda (chr010)

- Pasta de assets: `data/chr010/` (as cópias da auditoria ficam fora do repositório).
- Nome interno da pasta no catálogo: `Hilda`.
- Status automatizado: **Suportado (automatizado)** — extração, edição, importação, reconstrução e pacote validados por teste automatizado (`uni2-sprite-audit`).
- Status dentro do jogo: **Em investigação** — não executado dentro do jogo neste ambiente; veja `VALIDATION_REPORT.md`.

## Arquivos originais

| Arquivo | Tamanho (bytes) | SHA-256 |
|---|---:|---|
| `chr010.cg` | 55182192 | `8429e8ef4dc13335b5d68ac3c6046654a8834f59cc5555735ca2f181724368bf` |
| `chr010.pal` | 133136 | `8b2ec00326ef1cded4c4763e1cfeffe12d22773362ef5b75e710a3339a8063ad` |
| `chr010.pat` | 3505467 | `94f512e6a333139f47483eb8694f5e224a995170afb7934b2c7c842d4bec9e9a` |
| `chr010.ha6` | 664080 | `52543b776e7c422c463c968b7b68cd2ab0b4d658e1dd0188dda1b982fc9ec5ef` |

## Resumo técnico

- Imagens `.cg`: 772 (772 editáveis, 0 não suportadas, 0 não usadas).
- Sequências `.ha6`: 1000; usos de camadas `.pat`: 2747.
- Linhas da `.pal` stock: 130.
- Bytes de píxeis: 54781952; tamanho do `.cg`: 55182192 bytes.
- `inPlaceSafe`: true (spans sobrepostos: 0, fora dos limites: 0).

Fontes: `knowledge/index.json` (fato `character-chr010`), relatório da auditoria gerado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
