# Akatsuki (chr014)

- Pasta de assets: `data/chr014/` (as cópias da auditoria ficam fora do repositório).
- Nome interno da pasta no catálogo: `Akatsuki`.
- Status automatizado: **Suportado (automatizado)** — extração, edição, importação, reconstrução e pacote validados por teste automatizado (`uni2-sprite-audit`).
- Status dentro do jogo: **Em investigação** — não executado dentro do jogo neste ambiente; veja `VALIDATION_REPORT.md`.

## Arquivos originais

| Arquivo | Tamanho (bytes) | SHA-256 |
|---|---:|---|
| `chr014.cg` | 38389200 | `ee0653b2e2ac07c96d8780375d442e1e6bf4a67571b3cc655e37ce41ed84e5ba` |
| `chr014.pal` | 133136 | `69ceb82fd964e4177af896065ae6d23fc8a17d37e8226a6462286fa2a6efc9d6` |
| `chr014.pat` | 3813381 | `6a170152c596850942f73025e6d86109290ac4f4f84934d7294f4a4b176c520f` |
| `chr014.ha6` | 444332 | `03de06e4656f8028359afcb64e037c6345e33c080952eecec2b9404bc258e76b` |

## Resumo técnico

- Imagens `.cg`: 623 (623 editáveis, 0 não suportadas, 0 não usadas).
- Sequências `.ha6`: 1000; usos de camadas `.pat`: 1059.
- Linhas da `.pal` stock: 130.
- Bytes de píxeis: 38070272; tamanho do `.cg`: 38389200 bytes.
- `inPlaceSafe`: true (spans sobrepostos: 0, fora dos limites: 0).

Fontes: `knowledge/index.json` (fato `character-chr014`), relatório da auditoria gerado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
