# Kaguya (chr022)

- Pasta de assets: `data/chr022/` (as cópias da auditoria ficam fora do repositório).
- Nome interno da pasta no catálogo: `Kaguya`.
- Status automatizado: **Suportado (automatizado)** — extração, edição, importação, reconstrução e pacote validados por teste automatizado (`uni2-sprite-audit`).
- Status dentro do jogo: **Em investigação** — não executado dentro do jogo neste ambiente; veja `VALIDATION_REPORT.md`.

## Arquivos originais

| Arquivo | Tamanho (bytes) | SHA-256 |
|---|---:|---|
| `chr022.cg` | 68038872 | `6b2e399ff5cbefe38462e41602216236c07a2d09ba067bd5787f5e17ef188d5e` |
| `chr022.pal` | 133136 | `03af1c365f931ccb92b7dc7da965549b15515012e1904812474a1da35452c849` |
| `chr022.pat` | 2379338 | `6cc39295d49c20aa2299a4903b19b9785b945edd9e054d29156fd29933220c3f` |
| `chr022.ha6` | 492588 | `ecb80ae6e3adbe77cf220fbd5f9b2aa204245ae2fc8b9235ed24e8a3ca28ada5` |

## Resumo técnico

- Imagens `.cg`: 775 (775 editáveis, 0 não suportadas, 0 não usadas).
- Sequências `.ha6`: 1000; usos de camadas `.pat`: 471.
- Linhas da `.pal` stock: 130.
- Bytes de píxeis: 67555328; tamanho do `.cg`: 68038872 bytes.
- `inPlaceSafe`: true (spans sobrepostos: 0, fora dos limites: 0).

Fontes: `knowledge/index.json` (fato `character-chr022`), relatório da auditoria gerado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
