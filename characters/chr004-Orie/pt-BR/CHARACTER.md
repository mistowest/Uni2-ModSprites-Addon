# Orie (chr004)

- Pasta de assets: `data/chr004/` (as cópias da auditoria ficam fora do repositório).
- Nome interno da pasta no catálogo: `Orie`.
- Status automatizado: **Suportado (automatizado)** — extração, edição, importação, reconstrução e pacote validados por teste automatizado (`uni2-sprite-audit`).
- Status dentro do jogo: **Em investigação** — não executado dentro do jogo neste ambiente; veja `VALIDATION_REPORT.md`.

## Arquivos originais

| Arquivo | Tamanho (bytes) | SHA-256 |
|---|---:|---|
| `chr004.cg` | 62868624 | `d0a521a30ad3372d80c0752095145cc12495db4cc28620306cc71d52312da8a5` |
| `chr004.pal` | 133136 | `a1c8b42ed23b795369a3122bc128f47c9beb0f3d817c05f6a854c6afb9b1c92e` |
| `chr004.pat` | 1712244 | `41e6dc6b10f1bc4988dd36c7c8e7d4905b7d3fd021d20cfec0f488bfe9f510a7` |
| `chr004.ha6` | 448203 | `d1acc9ce6ce56d8be920dd286a9a0b8e98c23686f38325a9d0e51dbaf4dd5619` |

## Resumo técnico

- Imagens `.cg`: 759 (759 editáveis, 0 não suportadas, 0 não usadas).
- Sequências `.ha6`: 1000; usos de camadas `.pat`: 513.
- Linhas da `.pal` stock: 130.
- Bytes de píxeis: 62388224; tamanho do `.cg`: 62868624 bytes.
- `inPlaceSafe`: true (spans sobrepostos: 0, fora dos limites: 0).

Fontes: `knowledge/index.json` (fato `character-chr004`), relatório da auditoria gerado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
