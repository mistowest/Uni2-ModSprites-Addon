# Linne (chr001)

- Pasta de assets: `data/chr001/` (as cópias da auditoria ficam fora do repositório).
- Nome interno da pasta no catálogo: `Linne`.
- Status automatizado: **Suportado (automatizado)** — extração, edição, importação, reconstrução e pacote validados por teste automatizado (`uni2-sprite-audit`).
- Status dentro do jogo: **Em investigação** — não executado dentro do jogo neste ambiente; veja `VALIDATION_REPORT.md`.

## Arquivos originais

| Arquivo | Tamanho (bytes) | SHA-256 |
|---|---:|---|
| `chr001.cg` | 31528584 | `1014a48ea668a0aa1a1b7d48a510f7ad4f1e532f45bc2527d26a3dd15f0b6064` |
| `chr001.pal` | 133136 | `7d1efc20c854328c7c59ed4000d756ca90d9c5126fc68f4b28c6ee515ce70b60` |
| `chr001.pat` | 1585406 | `5fef6ee26f8eca2209f9c075fafb514e9f60ac97f5c3a44b5e8e94caa6557c62` |
| `chr001.ha6` | 458689 | `f1d74cf28999d8eb5c574687db1b1eb2050ede9df100a7b9d35f7d5b671ff84f` |

## Resumo técnico

- Imagens `.cg`: 669 (669 editáveis, 0 não suportadas, 0 não usadas).
- Sequências `.ha6`: 1000; usos de camadas `.pat`: 564.
- Linhas da `.pal` stock: 130.
- Bytes de píxeis: 31216640; tamanho do `.cg`: 31528584 bytes.
- `inPlaceSafe`: true (spans sobrepostos: 0, fora dos limites: 0).

Fontes: `knowledge/index.json` (fato `character-chr001`), relatório da auditoria gerado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
