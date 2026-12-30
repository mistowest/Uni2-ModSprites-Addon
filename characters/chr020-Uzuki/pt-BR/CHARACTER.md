# Uzuki (chr020)

- Pasta de assets: `data/chr020/` (as cópias da auditoria ficam fora do repositório).
- Nome interno da pasta no catálogo: `Uzuki`.
- Status automatizado: **Suportado (automatizado)** — extração, edição, importação, reconstrução e pacote validados por teste automatizado (`uni2-sprite-audit`).
- Status dentro do jogo: **Em investigação** — não executado dentro do jogo neste ambiente; veja `VALIDATION_REPORT.md`.

## Arquivos originais

| Arquivo | Tamanho (bytes) | SHA-256 |
|---|---:|---|
| `chr020.cg` | 65167968 | `a0491bf5de496bcab730f8205d5dd48b571298caaced3cd883bc11bdb22c23fc` |
| `chr020.pal` | 133136 | `7899158934110a8b062e23ce82e0a33127d602612d4a90fe0b6d3d900b25a658` |
| `chr020.pat` | 12728339 | `6f4fa2a1d99bf7b286293f40f1115165089738ff2438de1375e87d5553a9b9b5` |
| `chr020.ha6` | 540747 | `92ba65ebc331061fc223759221d6568c06566469bfc0848b18f62cf08e69d02f` |

## Resumo técnico

- Imagens `.cg`: 807 (807 editáveis, 0 não suportadas, 0 não usadas).
- Sequências `.ha6`: 1000; usos de camadas `.pat`: 1320.
- Linhas da `.pal` stock: 130.
- Bytes de píxeis: 64679936; tamanho do `.cg`: 65167968 bytes.
- `inPlaceSafe`: true (spans sobrepostos: 0, fora dos limites: 0).

Fontes: `knowledge/index.json` (fato `character-chr020`), relatório da auditoria gerado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
