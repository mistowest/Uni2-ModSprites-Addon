> Documento em português (pt-BR). A versão canônica em inglês está em [../SPRITE_RECONSTRUCTION.md](../SPRITE_RECONSTRUCTION.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Reconstrução de Sprites

## Garantias

- Apenas bytes de píxel dentro dos spans de alinhamento das imagens 8bpp `typeId == 0` editadas são alterados.
- Cabeçalhos, tabelas, nomes, bytes não utilizados, paletas embutidas, todas as imagens não editadas e todos os outros arquivos (`.ha6`, `.pat`,
  `.pal`, salvo quando anexados explicitamente como paleta do pacote) permanecem intactos.
- **Sem edições**, o `.cg` reconstruído é idêntico byte a byte a `original/chrNNN.cg` (verificado para todos os 28
  personagens pela auditoria).
- Com uma edição de 2 píxeis, a auditoria observou exatamente **2 bytes alterados** no `.cg` reconstruído para cada personagem.
- As dimensões da imagem não podem ser alteradas; importar um PNG com dimensões diferentes é rejeitado.
- Píxeis fora dos spans armazenados são implicitamente transparentes e rejeitados se forem diferentes de zero.
- O arquivo reconstruído é analisado novamente e cada campo de imagem/metadados é validado antes de o resultado ser aceito.

## Algoritmo

```
reconstructProjectCg(project):
  load original/chrNNN.cg into CgFile
  require inPlaceSafe
  for each edited sprite id -> bitmap from edits/sprites/NNNN.png:
      decode indexed PNG (require exact width/height)
      CgFile.writeImage(id, bitmap)      # rejects or fails if spans are not writable
  write result to memory
  Reconstructor.validateRebuiltCg(original, rebuilt, edits)
  return rebuilt bytes + sha256 + stats
```

`Project::importSpriteImage` já executa a mesma verificação de `CgFile::writeImage` sobre os bytes originais antes de registrar
uma edição, portanto uma edição não representável nunca entra em `edits/`.

## Validação (`validateRebuiltCg` / `verifyRoundTrip`)

- Analisar o `.cg` reconstruído com o mesmo analisador estrito.
- Contagem de imagens, nomes, dimensões e tipos inalterados.
- Para cada imagem editada, os píxeis decodificados são iguais ao bitmap importado.
- Para imagens não editadas, os spans de píxeis são idênticos byte a byte aos originais.
- Nenhum span sobreposto/fora dos limites introduzido; comprimento do arquivo inalterado.
- `verifyProgramRoundTrip`: reconstruir a partir dos originais sem edições e comparar o hash com o arquivo original.

## Casos de rejeição

| Caso | Comportamento |
|---|---|
| codificação de imagem não suportada | catalogada, não editável; a reconstrução se recusa se for o alvo |
| spans sobrepostos / fora dos limites | `inPlaceSafe=false`; escrita recusada |
| alinhamento `copyFlag != 0` | escrita recusada |
| alteração de dimensão | importação rejeitada |
| índice diferente de zero fora dos spans | importação rejeitada |
| importação com RGBA de paleta incorreta | rejeitada, a menos que cada cor mapeie unicamente para um índice da paleta ativa |

## Comandos

- CLI: `uni2-sprite validate --project DIR [--json]`, `uni2-sprite import`, `uni2-sprite revert`.
- MCP: `reconstruct_validate` (validação do projeto, sem escritas nas fontes), `reconstruct_verify` (verificação de round-trip),
  `reconstruct_build` (grava um `.cg` reconstruído em um caminho de saída explícito; recusa `data/chrNNN`, `original/`, `.ha6`,
  `.pat`; sobrescrever exige `overwrite` + `confirm_overwrite`).
- Build do pacote: `variation_build` produz o `.cg` reconstruído dentro de um pacote Tipo B validado
  (`sprites/chrNNN.cg`), `variation_validate` o verifica novamente.

## Resultado da auditoria dos 28 personagens

Para todos os personagens (`chr000`–`chr027`): `create_ok`, `extract_ok`, `integrity_ok`, `no_edit_round_trip`,
`no_edit_byte_identical`, `unchanged_import_ok`, `edit_import_ok`, `reconstruct_ok`, `validate_rebuilt_ok`,
`reconstruct_round_trip_ok`, `dimension_change_rejected`, `revert_ok` e `package_valid` são todos verdadeiros. Hashes e contagens por
personagem estão em [CHARACTER_COMPATIBILITY.md](CHARACTER_COMPATIBILITY.md) e
`characters/<chrNNN>-<Name>/VALIDATION_REPORT.md`.
