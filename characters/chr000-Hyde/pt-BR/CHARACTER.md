# Hyde (chr000)

- Pasta de assets: `data/chr000/` (as cópias da auditoria ficam fora do repositório).
- Nome interno da pasta no catálogo: `Hyde`.
- Status automatizado: **Suportado (automatizado)** — extração, edição, importação, reconstrução e pacote validados por teste automatizado (`uni2-sprite-audit`).
- Status dentro do jogo: **Em investigação** — não executado dentro do jogo neste ambiente; veja `VALIDATION_REPORT.md`.

## Arquivos originais

| Arquivo | Tamanho (bytes) | SHA-256 |
|---|---:|---|
| `chr000.cg` | 44380088 | `ad5e18c6c63c92c2ebe41dd3f47ba60e6e23ea7067207fe9fcbe4629fb821ffc` |
| `chr000.pal` | 133136 | `54ff3bba34334bed173e7227751eae0a1e4e48b990ca3b73c8162ded6c4a1541` |
| `chr000.pat` | 2592641 | `0185486654d147001a8171521ec5fdf1acad9f53147288f5872ecbe448928528` |
| `chr000.ha6` | 467452 | `d6e0633b0a50f9520b70352f57febfd41433b879de202173f5761595d15786a8` |

## Resumo técnico

- Imagens `.cg`: 679 (679 editáveis, 0 não suportadas, 0 não usadas).
- Sequências `.ha6`: 1000; usos de camadas `.pat`: 714.
- Linhas da `.pal` stock: 130.
- Bytes de píxeis: 43988992; tamanho do `.cg`: 44380088 bytes.
- `inPlaceSafe`: true (spans sobrepostos: 0, fora dos limites: 0).

Fontes: `knowledge/index.json` (fato `character-chr000`), relatório da auditoria gerado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
