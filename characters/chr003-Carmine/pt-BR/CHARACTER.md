# Carmine (chr003)

- Pasta de assets: `data/chr003/` (as cópias da auditoria ficam fora do repositório).
- Nome interno da pasta no catálogo: `Carmine`.
- Status automatizado: **Suportado (automatizado)** — extração, edição, importação, reconstrução e pacote validados por teste automatizado (`uni2-sprite-audit`).
- Status dentro do jogo: **Em investigação** — não executado dentro do jogo neste ambiente; veja `VALIDATION_REPORT.md`.

## Arquivos originais

| Arquivo | Tamanho (bytes) | SHA-256 |
|---|---:|---|
| `chr003.cg` | 39100136 | `00687ea9ac266fc7d0c2de9e03acfedadc0a5c1fbd5944d29247dbc611eecba2` |
| `chr003.pal` | 133136 | `381d9bd19158a0082ebb46b1515e4fd909989e53d1e759cb06af64b6bb1d1b56` |
| `chr003.pat` | 4112173 | `6d683e538098696db9a81c0aa3516d589bca4d7e55b3062ce9bff33dfbf4b170` |
| `chr003.ha6` | 505199 | `67f218c474ee82131e1f1ffd225f463a0e9d220779d614c55315cba73245e55a` |

## Resumo técnico

- Imagens `.cg`: 667 (667 editáveis, 0 não suportadas, 0 não usadas).
- Sequências `.ha6`: 1000; usos de camadas `.pat`: 1272.
- Linhas da `.pal` stock: 130.
- Bytes de píxeis: 38781952; tamanho do `.cg`: 39100136 bytes.
- `inPlaceSafe`: true (spans sobrepostos: 0, fora dos limites: 0).

Fontes: `knowledge/index.json` (fato `character-chr003`), relatório da auditoria gerado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
