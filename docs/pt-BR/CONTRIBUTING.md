> Documento em português (pt-BR). A versão canônica em inglês está em [../CONTRIBUTING.md](../CONTRIBUTING.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Contribuindo

Contribuições são bem-vindas. O projeto é mantido por **MrWest** e se identifica como **Uni2-ModSprites-Addon**.

## Regras fundamentais

1. **O inglês é o idioma padrão.** Código, identificadores, comentários, saída da CLI, campos JSON, schemas, testes, `README.md` e todos os arquivos sob `docs/`, `mcp/`, `knowledge/`, `skills/`, `characters/` são escritos em inglês. Traduções para português e espanhol ficam em cópias localizadas (`README.pt-BR.md`, `README.es.md`, `docs/pt-BR/`, `docs/es/`; documentos de personagem gerados incluem pastas `pt-BR/` e `es/`). Mantenha nomes de comandos, caminhos, nomes de campos JSON e links Markdown inalterados nas traduções.
2. **Nunca faça commit de arquivos do jogo ou ativos proprietários.** Isso inclui `.cg`, `.pat`, `.ha6`, `.pal` originais, sprites extraídos ou editados do jogo real, capturas de tela contendo arte do jogo, DLLs, EXEs, arquivos ou pacotes. Os testes usam os fixtures sintéticos em `tests/fixtures/synthetic/`.
3. **Somente píxeis reais de sprites.** As edições são píxeis de índice de paleta gravados nos intervalos do `.cg`; `.ha6`, `.pat` e dados de jogabilidade permanecem intocados.
4. **Status honesto.** Não afirme validação dentro do jogo, verificação no MSVC ou teste de runtime no Windows que não tenham ocorrido. Use os estados de compatibilidade de forma consistente.
5. **Segurança em primeiro lugar.** Valide antes de gravar; mantenha os originais imutáveis; rejeite codificações não suportadas; preserve dados desconhecidos em vez de adivinhar.

## Fluxo de desenvolvimento

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
python3 tools/check_repo.py
python3 tools/validate_skills.py
```

Cross-build opcional do add-on nativo Win32 (toolchain MinGW i686) e verificação estática do PE:

```bash
cmake -S . -B build-addon -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=/path/to/mingw-i686.cmake \
  -DUNI2_SPRITE_BUILD_GUI=OFF -DUNI2_SPRITE_BUILD_TESTS=OFF -DUNI2_SPRITE_ENABLE_LUA=OFF
cmake --build build-addon --target uni2_modsprites_addon
python3 tools/verify_addon.py build-addon/dist/Uni2-ModSprites-Addon/Uni2ModSpritesAddon.dll
```

## Onde alterar o quê

| Área | Arquivos |
|---|---|
| Formatos (`.cg`, `.pal`, `.pat`, `.ha6`) | `src/formats/`; adicione testes unitários e atualize `docs/FORMAT_SUPPORT.md` e os fatos em `knowledge` |
| Regras de projeto/edição/importação | `src/project/`, `src/reconstruction/`; testes em `tests/unit`, `tests/integration` |
| Codificação/pré-visualização de imagem | `src/image/` (wrapper lodepng) |
| Modelo/frontends do editor | `src/editor/` (`EditorModel` mais frontends GTK/Win32; mantenha a lógica no modelo) |
| CLI | `src/cli/main.cpp`, `src/cli/audit.cpp`; mantenha os códigos de saída 0/1/2 e `--json` |
| MCP | `src/mcp/src/*Tools.cpp`; depois `uni2-mcp --dump-schemas mcp/schemas`, `tools/generate_docs.py`, testes |
| Pacotes de variação | `src/integration/`; `docs/PROJECT_FORMAT.md` |
| Bundles editáveis e importação da pasta do jogo | `src/bundles/`; `docs/BUNDLE_TRANSFER.md`; testes em `tests/unit`, `tests/integration`, `tests/integration/mcp_tests.cpp` |
| Add-on UNI2-IM | `src/addon/` (`ModSpritesAddon`, `AddonEntry`, `menu.lua`, `addon.ini`), `tools/verify_addon.py`; mantenha-se na API pública de add-on v7 e na API de UI Lua; atualize os contratos unitários `addon_*` ao mudar catálogo/menu |
| Montagem do Mod | `tools/assemble_mod.py`, `tools/build_mod.ps1`, `CMakeLists.txt`, `.github/workflows/` |
| Documentos de conhecimento/skills/personagens | `tools/generate_knowledge.py`, `tools/generate_skills.py`; as fontes são fatos, não edições manuais |
| Documentos localizados | `docs/pt-BR/`, `docs/es/`, `README.pt-BR.md`, `README.es.md` |

## Adicionando uma ferramenta MCP

1. Implemente o handler no `src/mcp/src/*Tools.cpp` apropriado usando o núcleo compartilhado; nunca invoque shell.
2. Defina um `ToolSpec` com título, descrição, schemas JSON de entrada/saída, anotações (`readOnlyHint`, `destructiveHint`, `idempotentHint`, `openWorldHint`) e helper de resultado gerado.
3. Adicione testes em `tests/integration/mcp_tests.cpp` para sucesso, erros de validação e guardas de gravação.
4. Execute `./build/uni2-mcp --dump-schemas mcp/schemas`, depois `python3 tools/generate_docs.py --repo . --report <audit-report.json>`, `tools/generate_mcp_notes.py` e `tools/generate_skills.py` para atualizar referências/notas (também em pt-BR/es), e atualize `docs/AI_WORKFLOWS.md` e as Skills relevantes. Atualize as contagens em `tools/check_repo.py` se ferramentas/domínios mudaram.

## Adicionando uma Skill

Crie `skills/<group>/<name>/SKILL.md` com as seções obrigatórias (Objective, Prerequisites, Knowledge, MCP tools, Procedure, Examples, Cautions, Limitations, Error handling, Validation, References). Execute `python3 tools/validate_skills.py`. Skills de personagens são geradas a partir de fatos reais da auditoria; não invente animações, dimensões ou hashes.

## Adicionando suporte a personagens

1. Execute `uni2-sprite-audit --assets <folder> --work <tmp> --report <file.json>` (nunca grave na pasta de ativos).
2. Revise o relatório; adicione qualquer novo fato técnico a `tools/generate_knowledge.py` com sua classificação (`Confirmed by code`, `Confirmed by automated test`, `Confirmed inside the game`, `Partially investigated`, `Hypothesis`, `Unknown`) e fonte.
3. Regenere: `python3 tools/generate_knowledge.py --report <file.json>`, `python3 tools/generate_docs.py --repo . --report <file.json>`, `python3 tools/generate_skills.py`.
4. A validação dentro do jogo é uma etapa humana separada; só então altere a coluna e a classificação de dentro do jogo.

## Pull requests e commits

- Mantenha os commits focados; explique o que foi testado e o que não foi.
- Não inclua binários gerados, `.AppImage`, zips, arquivos `.cg` empacotados ou conteúdo ignorado pelo `.git`.
- Use mensagens de commit em inglês. Identidade de autor para este repositório: `MrWest`.
- A CI (`.github/workflows/ci.yml`) deve passar nos testes Linux, nas verificações do repositório e na build do Windows.

## Segurança e licenciamento

Veja [SECURITY.md](SECURITY.md) e [AI_SECURITY.md](AI_SECURITY.md). Ao contribuir, você concorda que seu código é licenciado sob MIT (veja [LICENSE](../../LICENSE)); não adicione código com licenciamento incompatível. Componentes de terceiros estão listados em [THIRD_PARTY_NOTICES.md](../../THIRD_PARTY_NOTICES.md).
