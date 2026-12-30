> Documento em português (pt-BR). A versão canônica em inglês está em [../MCP_ARCHITECTURE.md](../MCP_ARCHITECTURE.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Arquitetura MCP

## Visão geral

`uni2-mcp` é um servidor C++17 JSON-RPC 2.0 headless sobre stdio que expõe 51 ferramentas agrupadas em 11 domínios. Onze binários adicionais (`uni2-mcp-<domain>`) são pontos de entrada finos que pré-selecionam um domínio. Todos os binários linkam as mesmas bibliotecas de núcleo que a CLI e o editor desktop; não há chamadas a subprocessos via shell, nem acesso à rede, nem acesso direto à memória do processo do jogo.

```
MCP client (stdio)
   │  JSON-RPC 2.0: newline-delimited or Content-Length framed
   ▼
uni2-mcp [--domain D] [--list-tools] [--dump-schemas DIR] [--no-audit]
   ├── ToolRegistry (51 ToolSpec: title, description, schemas, annotations)
   ├── Argument validation (input schema) → handler → result validation (output schema)
   ├── Audit log (JSONL; script_text redacted)
   └── Handlers → core libraries (projects, formats, sprites, animation, palettes,
                  reconstruction, characters, variations, bundles, scripts/Lua, knowledge)
```

## Domínios e ferramentas

| Domínio | Ferramentas | Destaques |
|---|---|---|
| `projects` | 5 | criar, informações, extrair, integridade, cauda da auditoria |
| `formats` | 5 | inspecionar `.cg`, uma imagem `.cg`, `.pal`, `.pat`, `.ha6` |
| `sprites` | 8 | listar, informações, renderizar, comparar, exportar PNG, importar PNG, editar píxeis, reverter |
| `animations` | 4 | listar, informações, referências de sprite, verificação de consistência |
| `palettes` | 4 | informações da paleta do projeto, definir, limpar, escritor de paleta personalizada |
| `reconstruction` | 3 | validar, verificar em memória com round-trip, construir para alvo |
| `characters` | 4 | listar, inspecionar, descobrir, resumo do relatório de auditoria |
| `variations` | 5 | construir, validar, instalar, listar, restaurar backup |
| `bundles` | 7 | descoberta na pasta do jogo, importação do jogo, exportação, validação somente leitura, inspeção, importação de bundles e exportação de diagnósticos |
| `scripts` | 2 | capacidades Lua, executar Lua em sandbox somente leitura |
| `knowledge` | 4 | buscar fatos, obter fatos de formato, obter fatos de personagem, obter limitações |

A referência gerada com todos os campos de entrada/saída está em [MCP_TOOLS_REFERENCE.md](MCP_TOOLS_REFERENCE.md); os schemas legíveis por máquina estão em [mcp/schemas/](../../mcp/schemas/index.json).

## Transporte e enquadramento

- **JSON delimitado por quebras de linha**: uma mensagem JSON-RPC por linha (usada pela maioria dos clientes MCP e testes).
- **Enquadramento `Content-Length`**: `Content-Length: N\r\n\r\n<N bytes>` (estilo LSP), aceito no mesmo stream.
- Métodos suportados: `initialize`, `notifications/initialized`, `ping`, `tools/list`, `tools/call`.
- Resultados de ferramentas são retornados como conteúdo MCP (`text` com JSON, mais um bloco `image` para PNGs renderizados) e `structuredContent` quando o resultado é um objeto.
- Erros de protocolo (método desconhecido, JSON inválido) retornam objetos de erro JSON-RPC; falhas de execução de ferramenta retornam `isError: true` com um payload estruturado (`ok:false`, `error`, `details` opcional).

## Validação e anotações

Todo `ToolSpec` declara:

- `title`, `description`, `inputSchema`, `outputSchema`;
- anotações: `readOnlyHint`, `destructiveHint`, `idempotentHint`, `openWorldHint=false` (sempre local).

Handlers validam os argumentos (campos obrigatórios, tipos, enums, faixas, restrições de slug/caminho) antes de tocar no sistema de arquivos; depois que o handler executa, `McpServer.cpp` valida o resultado estruturado contra o schema de saída da ferramenta. `mcp/schemas/` é gerado por `uni2-mcp --dump-schemas mcp/schemas` e formatado por `tools/generate_docs.py`.

## Guardas de gravação

- `reconstruct_build`: recusa saídas dentro de `original/`, `data/chrNNN` ou com extensões `.ha6`/`.pat`; substituir um arquivo existente exige `overwrite=true` mais `confirm_overwrite=true`.
- `variation_build`: valida o pacote após a gravação e informa o hash do manifesto.
- `sprite_export_png`: substituir um arquivo existente exige `allow_overwrite=true` mais `confirm_overwrite=true`.
- `variation_install` / `variation_restore_backup`: exigem `confirm=true`; operam apenas sob `<UNI2-IM>/Palettes/`; a sobrescrita cria um backup com carimbo de data/hora no diretório de estado.
- `project_create`: recusa pastas de projeto não vazias; copia os originais e calcula seus hashes.
- `palette_write_custom` / `palette_set_project`: gravam apenas arquivos de paleta do projeto ou caminhos de saída explícitos; `palette_write_custom` respeita `overwrite` / `confirm_overwrite`.
- `game_list_characters` / `game_import_character`: somente leitura para arquivos do jogo; a criação de projeto exige pasta nova/vazia fora da raiz do jogo, `data/chrNNN` e `UNI2-IM`.
- `bundle_validate`: somente leitura (`writes_performed=false`); verifica cada regra de contêiner, manifesto,
  paleta e sprite contra o `.cg` do projeto, relata todos os problemas e medições (diagnósticos RGBA, coordenadas
  fora dos spans, `changed_pixels`, teste de escrita) sem gravar arquivos do projeto, bundle ou jogo.
- `bundle_export` / `bundle_import`: recusam caminhos do jogo e `original/`, validam arquivos (traversal, duplicatas, symlinks, criptografia, ZIP64, CRC, gzip, limites de tamanho/entradas), suportam `dry_run` na importação e exigem `overwrite`/`allow_overwrite` mais `confirm_overwrite` antes de substituir saídas ou edições existentes; a importação aplica ao projeto uma paleta declarada ou capturada (`palette_applied`) e rejeita divergências de paleta.
- `diagnostics_export`: exige exatamente um entre `project_dir`/`package_dir`, grava artefatos apenas em `output_dir` (e zip opcional) fora da origem e de caminhos `data/chrNNN` do jogo; uma saída/zip existente e não vazio exige `overwrite=true` e `confirm_overwrite=true`.

## Sandbox Lua

`script_lua_run` executa Lua 5.4 somente leitura com acessores `app.*`, `log`, `fail`, limites de memória e um orçamento de instruções. Globais perigosos (`os`, `io`, `package`, `debug`, `require`, `load`, `dofile`, `loadstring`) são removidos. O log de auditoria armazena o comprimento do script e o SHA-256 em vez de `script_text`.

## Log de auditoria

Cada chamada anexa uma linha JSON com carimbo de data/hora, nome da ferramenta, flag ok, resumo dos argumentos e campos redigidos. Caminhos padrão: `$UNI2_SPRITE_STATE_DIR/mcp-audit.jsonl`, senão `~/.local/state/Uni2-ModSprites-Addon/mcp-audit.jsonl` no Linux/macOS e `%LOCALAPPDATA%/Uni2-ModSprites-Addon/mcp-audit.jsonl` no Windows. Substitua com `UNI2_MCP_AUDIT_LOG`; desative com `--no-audit`.

## Ferramentas de conhecimento

As ferramentas `knowledge_*` leem `knowledge/index.json` de `UNI2_SPRITE_KNOWLEDGE_ROOT` (ou de um argumento `knowledge_root` explícito), ou o descobrem subindo a partir do diretório de trabalho e depois a partir do local do executável (`knowledge/` irmão, `knowledge/` pai, ou o caminho de documentação do AppImage `../share/doc/uni2-modsprites-addon/knowledge`). São somente leitura e nunca modificam a base de conhecimento.

## Testes

`tests/integration/mcp_tests.cpp` cobre enquadramento (ambos os estilos), presença de schemas em `tools/list`, caminhos de sucesso e erro para todas as 51 ferramentas, guardas de gravação, redação do log de auditoria, escapes da sandbox Lua, backup/restauração de instalação, segurança de arquivos de bundle/importação do jogo, validação somente leitura de bundles, exportação de diagnósticos e consultas de conhecimento. Os schemas também são verificados contra os arquivos gerados, para que a CI detecte desvios.
