# Yuzuriha (chr009)

- Pasta de assets: `data/chr009/` (as cópias da auditoria ficam fora do repositório).
- Nome interno da pasta no catálogo: `Yuzuriha`.
- Status automatizado: **Suportado (automatizado)** — extração, edição, importação, reconstrução e pacote validados por teste automatizado (`uni2-sprite-audit`).
- Status dentro do jogo: **Em investigação** — não executado dentro do jogo neste ambiente; veja `VALIDATION_REPORT.md`.

## Arquivos originais

| Arquivo | Tamanho (bytes) | SHA-256 |
|---|---:|---|
| `chr009.cg` | 54145888 | `9a0d22c61a1933f6f557661306e6ccc1aefdd73edd450f64e02cc69c4b524384` |
| `chr009.pal` | 133136 | `31d9760c40d0fc7eac6af6d836ae5a4ddbb380a83e6d348acb1f5483618d3f9c` |
| `chr009.pat` | 1980355 | `2143d7575c92f1ab96cc841dc7e78e8c0a68e0f1155cfc8295a27924f78d9b4e` |
| `chr009.ha6` | 518793 | `7c96da451ab83361aeb343a930dacd1a884013e0310e5541bfb0731e46bd985e` |

## Resumo técnico

- Imagens `.cg`: 689 (689 editáveis, 0 não suportadas, 0 não usadas).
- Sequências `.ha6`: 1000; usos de camadas `.pat`: 974.
- Linhas da `.pal` stock: 130.
- Bytes de píxeis: 53707776; tamanho do `.cg`: 54145888 bytes.
- `inPlaceSafe`: true (spans sobrepostos: 0, fora dos limites: 0).

Fontes: `knowledge/index.json` (fato `character-chr009`), relatório da auditoria gerado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
