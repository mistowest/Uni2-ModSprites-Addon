> Documento em português (pt-BR). A versão canônica em inglês está em [../MCP_INSTALLATION.md](../MCP_INSTALLATION.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Instalação do MCP

Os servidores MCP são processos stdio locais. Compile-os (ou use o zip de release / AppImage) e aponte seu cliente MCP
para o executável. Ferramentas somente leitura nunca escrevem; ferramentas de escrita são anotadas e validadas; instalações exigem `confirm=true`.

## 1. Obter os binários

- **AppImage Linux**: baixe `Uni2-ModSprites-Addon-<version>-x86_64.AppImage` e execute o servidor MCP incluído
  diretamente com o argumento `mcp` (`./Uni2-ModSprites-Addon-0.1.0-x86_64.AppImage mcp --list-tools`), ou rode um
  servidor de domínio com `./Uni2-ModSprites-Addon-0.1.0-x86_64.AppImage uni2-mcp-variations --list-tools`. Se seu
  cliente não conseguir executar dentro do AppImage, extraia-o uma vez com `--appimage-extract` e aponte o cliente
  para `squashfs-root/usr/bin/uni2-mcp` (ou compile a partir do código-fonte). Documentação, skills e base de
  conhecimento ficam em `usr/share/doc/uni2-modsprites-addon/` no AppDir extraído e são descobertas automaticamente
  pelo servidor MCP.
- **Zip do Windows**: `Uni2-ModSprites-Addon-<version>-windows-x64.zip` contém `uni2-mcp.exe` e os onze
  servidores `uni2-mcp-<domain>.exe`.
- **A partir do código-fonte**:
  ```bash
  cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
  cmake --build build
  ./build/uni2-mcp --list-tools
  ```

Use o servidor unificado `uni2-mcp` para todas as 51 ferramentas, ou um binário de domínio (`uni2-mcp-projects`,
`uni2-mcp-formats`, …) / `uni2-mcp --domain variations` para expor um conjunto menor de ferramentas a um agente. O
domínio `bundles` expõe descoberta/importação do jogo, exportação/validação/inspeção/importação de bundles de
sprites editáveis e exportação de diagnósticos de índices de paleta (`uni2-mcp-bundles`).

## 2. Variáveis de ambiente

| Variável | Efeito |
|---|---|
| `UNI2_SPRITE_KNOWLEDGE_ROOT` | Pasta contendo `index.json` (`<repo>/knowledge`, caso contrário descoberta automaticamente) |
| `UNI2_SPRITE_STATE_DIR` | Pasta base para o log de auditoria do MCP e backups de instalação |
| `UNI2_MCP_AUDIT_LOG` | Caminho explícito do log de auditoria (string vazia ou `--no-audit` desabilita o log) |

## 3. Configurações de cliente

Exemplos prontos para editar estão em [mcp/](../mcp/):

- [mcp/claude_desktop_config.json](../mcp/claude_desktop_config.json)
- [mcp/vscode_mcp.json](../mcp/vscode_mcp.json)
- [mcp/cursor_mcp.json](../mcp/cursor_mcp.json)
- [mcp/codex_config.toml](../mcp/codex_config.toml)

Substitua o caminho do executável pelo seu local de build/instalação. Exemplo (estilo Claude Desktop):

```json
{
  "mcpServers": {
    "uni2-modsprites-addon": {
      "command": "/home/you/Uni2-ModSprites-Addon/uni2-mcp",
      "args": [],
      "env": {
        "UNI2_SPRITE_KNOWLEDGE_ROOT": "/home/you/Uni2-ModSprites-Addon/knowledge"
      }
    }
  }
}
```

No Windows use `C:\\path\\uni2-mcp.exe` e barras invertidas duplas em JSON. Para um único domínio:

```json
{
  "mcpServers": {
    "uni2-sprites": { "command": "C:\\tools\\uni2-mcp-sprites.exe", "args": [] }
  }
}
```

No AppImage Linux, invoque o despachante com `mcp` (ou o nome de um binário de domínio):

```json
{
  "mcpServers": {
    "uni2-modsprites-addon": {
      "command": "/home/you/Uni2-ModSprites-Addon-0.1.0-x86_64.AppImage",
      "args": ["mcp"]
    }
  }
}
```

O CLI (`cli`, ex.: `...AppImage cli --help`), a ferramenta de auditoria (`audit`) e todos os binários `uni2-*`
incluídos usam o mesmo despachante; `...AppImage --help` lista os pontos de entrada.

## 4. Verificar

```bash
./build/uni2-mcp --list-tools | head
printf '%s\n' '{"jsonrpc":"2.0","id":1,"method":"tools/list"}' | ./build/uni2-mcp
```

Depois, a partir do seu cliente, chame `character_list` (espere 28 personagens) e `knowledge_search` com a consulta
`cg` (espere fatos de formato); `mcp/schemas/index.json` registra as 51 ferramentas e 11 domínios.

## 5. Log de auditoria e privacidade

Chamadas de ferramentas acrescentam linhas JSON a `~/.local/state/Uni2-ModSprites-Addon/mcp-audit.jsonl` (Linux) ou
`%LOCALAPPDATA%\Uni2-ModSprites-Addon\mcp-audit.jsonl` (Windows). Argumentos `script_text` são redigidos para comprimento
e SHA-256. Inicie o servidor com `--no-audit` para desabilitar o log. Veja [AI_SECURITY.md](AI_SECURITY.md).

## 6. Solução de problemas

| Sintoma | Correção |
|---|---|
| Cliente não mostra ferramentas | Execute `uni2-mcp --list-tools` diretamente; verifique o caminho configurado |
| `knowledge_*` retorna "knowledge index not found" | Defina `UNI2_SPRITE_KNOWLEDGE_ROOT` para a pasta `knowledge` (ou raiz de instalação) contendo `index.json` |
| Permissão negada no Linux | `chmod +x uni2-mcp` |
| Cliente não consegue iniciar o AppImage | Extraia-o (`./App.AppImage --appimage-extract`) e aponte para `squashfs-root/usr/bin/uni2-mcp` |
