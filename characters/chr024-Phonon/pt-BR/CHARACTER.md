# Phonon (chr024)

- Pasta de assets: `data/chr024/` (as cópias da auditoria ficam fora do repositório).
- Nome interno da pasta no catálogo: `Phonon`.
- Status automatizado: **Suportado (automatizado)** — extração, edição, importação, reconstrução e pacote validados por teste automatizado (`uni2-sprite-audit`).
- Status dentro do jogo: **Em investigação** — não executado dentro do jogo neste ambiente; veja `VALIDATION_REPORT.md`.

## Arquivos originais

| Arquivo | Tamanho (bytes) | SHA-256 |
|---|---:|---|
| `chr024.cg` | 32705048 | `42f05b13135e93e968a8850d6b8fbf52ae5e103640ce965e6a1fc47d818b6740` |
| `chr024.pal` | 133136 | `4018b12ba32e4024e5b55d6e88ae3e37eceb3c6945fd15db7813907b540c2df0` |
| `chr024.pat` | 2024321 | `bae97eaf9f12cd8503cc4f7922d090a7062ec139e9cb500f401a366a2154a095` |
| `chr024.ha6` | 514039 | `33d263046e20ed6813ca6b10b443ad365539388edf2c77e44c24d41ee6e8f67d` |

## Resumo técnico

- Imagens `.cg`: 652 (652 editáveis, 0 não suportadas, 0 não usadas).
- Sequências `.ha6`: 1000; usos de camadas `.pat`: 1392.
- Linhas da `.pal` stock: 130.
- Bytes de píxeis: 32419840; tamanho do `.cg`: 32705048 bytes.
- `inPlaceSafe`: true (spans sobrepostos: 0, fora dos limites: 0).

Fontes: `knowledge/index.json` (fato `character-chr024`), relatório da auditoria gerado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
