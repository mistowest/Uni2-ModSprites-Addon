# Eltnum (chr011)

- Pasta de assets: `data/chr011/` (as cópias da auditoria ficam fora do repositório).
- Nome interno da pasta no catálogo: `Eltnum`.
- Status automatizado: **Suportado (automatizado)** — extração, edição, importação, reconstrução e pacote validados por teste automatizado (`uni2-sprite-audit`).
- Status dentro do jogo: **Em investigação** — não executado dentro do jogo neste ambiente; veja `VALIDATION_REPORT.md`.

## Arquivos originais

| Arquivo | Tamanho (bytes) | SHA-256 |
|---|---:|---|
| `chr011.cg` | 34342992 | `b945e9d47f5763a9fac610cf6bfdd0022521b29a0b46910f70472320dc8459a6` |
| `chr011.pal` | 133136 | `21be7353a94b73afb3e4ca9c2a4bd832bc8dd3513c034064b8d5befbcaab35f9` |
| `chr011.pat` | 2303159 | `67831e9999c8237d3b830af2fdeefaaf00e63c19e3f7e93023cb8c6d9ebbbb03` |
| `chr011.ha6` | 487346 | `da962e5804815cb6039c97187a7ab454002e863167c82d2288a28b675dc6f214` |

## Resumo técnico

- Imagens `.cg`: 654 (654 editáveis, 0 não suportadas, 0 não usadas).
- Sequências `.ha6`: 1000; usos de camadas `.pat`: 774.
- Linhas da `.pal` stock: 130.
- Bytes de píxeis: 34039808; tamanho do `.cg`: 34342992 bytes.
- `inPlaceSafe`: true (spans sobrepostos: 0, fora dos limites: 0).

Fontes: `knowledge/index.json` (fato `character-chr011`), relatório da auditoria gerado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
