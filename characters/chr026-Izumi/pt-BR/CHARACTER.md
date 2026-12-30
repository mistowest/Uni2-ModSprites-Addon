# Izumi (chr026)

- Pasta de assets: `data/chr026/` (as cópias da auditoria ficam fora do repositório).
- Nome interno da pasta no catálogo: `Izumi`.
- Status automatizado: **Suportado (automatizado)** — extração, edição, importação, reconstrução e pacote validados por teste automatizado (`uni2-sprite-audit`).
- Status dentro do jogo: **Em investigação** — não executado dentro do jogo neste ambiente; veja `VALIDATION_REPORT.md`.

## Arquivos originais

| Arquivo | Tamanho (bytes) | SHA-256 |
|---|---:|---|
| `chr026.cg` | 60718328 | `fb42a09e743e14771d72943f6871456a8ee2a08e57f1c6b7f9bd81589910a182` |
| `chr026.pal` | 133136 | `c9021cd62394e7d383ab9dc3a9ca167e8e75f24ec1d2d7457498a8446088e1b2` |
| `chr026.pat` | 3543866 | `66a715f5db5b99aaf2458139ef3a0574fd0a9e2d107da7168a094ea5d46a2062` |
| `chr026.ha6` | 512744 | `a73a128101bbbfef67615cc1f9646359a01122c4f9c1ec9a9f623239d6365961` |

## Resumo técnico

- Imagens `.cg`: 1598 (1598 editáveis, 0 não suportadas, 0 não usadas).
- Sequências `.ha6`: 1000; usos de camadas `.pat`: 726.
- Linhas da `.pal` stock: 130.
- Bytes de píxeis: 60132352; tamanho do `.cg`: 60718328 bytes.
- `inPlaceSafe`: true (spans sobrepostos: 0, fora dos limites: 0).

Fontes: `knowledge/index.json` (fato `character-chr026`), relatório da auditoria gerado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
