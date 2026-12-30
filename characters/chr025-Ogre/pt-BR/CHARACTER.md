# Ogre (chr025)

- Pasta de assets: `data/chr025/` (as cópias da auditoria ficam fora do repositório).
- Nome interno da pasta no catálogo: `Ogre`.
- Status automatizado: **Suportado (automatizado)** — extração, edição, importação, reconstrução e pacote validados por teste automatizado (`uni2-sprite-audit`).
- Status dentro do jogo: **Em investigação** — não executado dentro do jogo neste ambiente; veja `VALIDATION_REPORT.md`.

## Arquivos originais

| Arquivo | Tamanho (bytes) | SHA-256 |
|---|---:|---|
| `chr025.cg` | 66358928 | `727833bc82cba774d4d472e4b0e46e14229bfbd9c18cbd996c98949c4ade58be` |
| `chr025.pal` | 133136 | `58feb2888c826ae2e82f6def71c20b68fdfadf5ae42b006ff55ca9e7565e1c97` |
| `chr025.pat` | 3605528 | `0aa48155688c3c3ba75aa0a72911527b5ee02fc4834bccfad8f548fcc3399967` |
| `chr025.ha6` | 505215 | `5b899c59576f9f3d65805fea0b574a1943a80f5b275bdc189f1a069e5c7a2801` |

## Resumo técnico

- Imagens `.cg`: 755 (755 editáveis, 0 não suportadas, 0 não usadas).
- Sequências `.ha6`: 1000; usos de camadas `.pat`: 925.
- Linhas da `.pal` stock: 130.
- Bytes de píxeis: 65873920; tamanho do `.cg`: 66358928 bytes.
- `inPlaceSafe`: true (spans sobrepostos: 0, fora dos limites: 0).

Fontes: `knowledge/index.json` (fato `character-chr025`), relatório da auditoria gerado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
