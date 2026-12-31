# Waldstein — relatório de validação

Execução: `uni2-sprite-audit` (headless, projeto descartável por personagem, nunca escreve nos arquivos originais). Os valores abaixo vêm do relatório da auditoria.

| Verificação | Resultado |
|---|---|
| Criar projeto + copiar/hash dos originais | `create_ok=true` |
| Extração | `extract_ok=true` — 644 extraídos, 0 já presentes, 0 não suportados |
| Integridade do projeto | `integrity_ok=true` |
| Round-trip sem edição | `no_edit_round_trip=true`, idêntico byte a byte `true` |
| Importação sem alterações | `unchanged_import_ok=true`, alterado `false` |
| Edição representativa (2 píxeis) | sprite 151 (`203_002.bmp`): `edit_import_ok=true`, píxeis alterados 2, `edits_index_ok=true` |
| Reconstrução | `reconstruct_ok=true`, `validate_rebuilt_ok=true`, round-trip `true`, bytes alterados 2 |
| Rejeição de mudança de dimensão | `dimension_change_rejected=true` |
| Reversão | `revert_ok=true`, limpo `true` |
| Pacote Tipo B | `package_built=true`, `package_valid=true`, manifesto formato 2, sprites 1 |
| SHA-256 do `.cg` reconstruído | `0eb2a4ad6284a3d9f125e49bfeba45505601dc1852bd880c2e876e312a01705b` |

## Matriz de compatibilidade (este personagem)

| Etapa | Estado |
|---|---|
| Descoberta de arquivos | Confirmado por teste automatizado |
| Extração | Confirmado por teste automatizado |
| Edição | Confirmado por teste automatizado |
| Importação | Confirmado por teste automatizado |
| Reconstrução | Reconstrução validada |
| Integração via add-on do UNI2-IM | Em investigação (testes unitários/smoke; não carregado dentro do jogo aqui) |
| Validação dentro do jogo | Em investigação |

Teste manual pendente: instalar o add-on e uma variação, abrir o jogo, selecionar a paleta gerada do personagem, confirmar em `status.json`/no menu a variação de batalha ativa e um shadow owner pré-carregado, e então verificar a renderização em batalha, as prévias originais de seleção/lobby, animações, transparência e sair/entrar novamente na partida. Checklist em `docs/MOD_BUILDING.md`.
