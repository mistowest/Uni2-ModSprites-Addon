> Documento em português (pt-BR). A versão canônica em inglês está em [../ARCHITECTURE.md](../ARCHITECTURE.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Arquitetura

## Objetivos

1. Editar píxeis reais de sprites dos arquivos `.cg` do UNI2 e reconstruir arquivos `.cg` válidos sem tocar nos dados de jogabilidade.
2. Compartilhar um único núcleo em C++ entre o editor desktop, a CLI, a ferramenta de auditoria e os servidores MCP.
3. Manter toda operação inspecionável, reversível e segura por padrão (os originais são copiados e recebem hash; as gravações vão para pastas de projeto ou pastas de pacote confirmadas explicitamente).
4. Expor as mesmas capacidades a agentes de IA por meio de ferramentas MCP estruturadas e de uma base de conhecimento compartilhada.

## Camadas

```
        +----------------+   +----------------+   +----------------+   +----------------+
        | GTK 3 editor   |   | Win32/GDI      |   | uni2-sprite    |   | uni2-mcp       |
        | (Linux)        |   | editor         |   | CLI + audit    |   | (+ 11 domains) |
        +-------+--------+   +-------+--------+   +-------+--------+   +-------+--------+
                |                    |                    |                    |
                +--------------------+---------+----------+--------------------+
                                                     v
                                          EditorModel / Project
                                                     |
          +------------------+--------------+--------+--------+------------------+
          v                  v              v                 v                  v
   sprite_formats     sprite_extraction  sprite_image   sprite_reconstruction  sprite_lua
   (.cg .pal .pat .ha6) (catalog, .ha6)   (PNG, preview)  (in-place rebuild)     (sandbox)
                                                     |
                                          sprite_integration (VariantPackage)
                                                     |
                                          sprite_bundles (bundles, game import)
                                                     |
                                          sprite_core (Fs, Sha256, Json)
```

Diretórios:

| Diretório | Responsabilidade | Observações |
|---|---|---|
| `src/core` | auxiliares de sistema de arquivos, SHA-256, leitor/escritor JSON, versão | nenhuma dependência de UI/plataforma |
| `src/formats` | `CgFile`, `PalFile`, `PatFile`, `Ha6File` | o escritor de `.cg` valida antes de qualquer gravação |
| `src/image` | wrappers lodepng: PNG indexado de 8 bits, PNG RGBA estrito, composição de pré-visualização, escala nearest-neighbour, lado a lado | |
| `src/extraction` | monta o catálogo de sprites/animações e estatísticas por personagem | liga sprites `.cg` a sequências `.ha6` e camadas `.pat` |
| `src/reconstruction` | `Reconstructor`: reconstrói um `.cg` a partir das edições, valida, verifica o round-trip | |
| `src/project` | criação/abertura/gravação de projeto, extração, importação, reversão, anexação de paleta, validação | API de domínio central |
| `src/integration` | construção/validação/instalação/listagem de pacote de variação Tipo B | manifesto + hashes + flags de segurança |
| `src/addon` | add-on híbrido do UNI2-IM API v7: `addon.ini`, menu Lua `menu.lua`, `Uni2ModSpritesAddon.dll` nativa | varre `UNI2-IM/Packs/ModSprites/`, grava `catalog.json`/`status.json`, valida pacotes, gera paletas selecionáveis `Palettes/<Character>/<Variation>.pal`, liga a escolha local de paleta ao `chrNNN.cg` correspondente em `UNI2-IM/Mods/data/` com rastreamento de arquivos gerenciados e supressão online de paleta/lobby |
| `src/bundles` | exportação/inspeção/importação de bundles PNG editáveis (`directory`, `.zip`, `.tar`, `.tar.gz`/`.tgz`), descoberta/importação somente leitura da pasta do jogo e captura/validação de paleta | leitura segura de arquivos com limites de entradas/tamanho, hashes do manifesto, edições transacionais |
| `src/diagnostics` | exportação genérica de diagnósticos de índices de paleta orientada a IA para qualquer personagem (projeto ou pacote validado) | `.pal` de diagnóstico contado, gráficos, máscaras 1-bit por índice, CSV, layout/manifesto/README |
| `src/editor` | `EditorModel` (estado de edição independente de UI) e dois frontends | GTK 3 (Linux), Win32/GDI (Windows) |
| `src/lua` | sandbox opcional de Lua 5.4 que expõe visões de projeto somente leitura | `UNI2_SPRITE_ENABLE_LUA` |
| `src/mcp` | servidor stdio JSON-RPC 2.0, validação de schemas, registro de ferramentas, 51 ferramentas em 11 domínios, log de auditoria | cada domínio pode ser executado como seu próprio executável |
| `src/cli` | `uni2-sprite` e `uni2-sprite-audit` | códigos de saída 0/1/2 |

## Fluxo de dados: edição e reconstrução

1. **Criar projeto** (`Project::create`): copia `chrNNN.cg/.pal/.pat/.ha6` para `original/`, registra tamanhos e SHA-256 em `project.json`. Alternativamente, `game_import` descobre pastas de personagem sob uma raiz do jogo ou árvore `UNI2-IM` (somente leitura, apenas pastas com `.cg`) e cria o mesmo projeto a partir do candidato selecionado.
2. **Extrair** (`catalog`): interpreta `.cg` (imagens, alinhamentos, intervalos de píxeis), `.pat` (estatísticas), `.ha6` (sequências, quadros, referências de camadas). Grava `extracted/catalog.json`, PNG indexado por sprite suportado e JSON de metadados.
3. **Editar**: altera píxeis no PNG indexado (editor, `sprite_edit_pixels` ou importação de PNG). Na importação, o núcleo verifica dimensões, índices e restrições de intervalos usando `CgFile::writeImage` em uma cópia em memória antes de registrar o PNG e `edits/edits.json`.
4. **Validar/reconstruir**: `Reconstructor` copia `original/chrNNN.cg`, regrava apenas os bytes de píxeis das imagens editadas dentro de seus intervalos, reinterpreta o resultado e compara cada imagem e campo de metadados com o bitmap esperado. Sem edições, o resultado é idêntico byte a byte.
5. **Empacotar** (`VariantPackage::build`): grava o pacote formato 2 em `<outputRoot>/<CharacterFolder>/<VariantName>/` com `manifest.json` (hash/tamanho do `.cg`, metadados de sprites editados `{id,width,height}`, informações opcionais de paleta e flags de segurança), `sprites/chrNNN.cg` e `palette.pal` opcional; `validate` verifica novamente todos os hashes, caminhos seguros, alvos, parse do `.cg` e metadados de sprites (o formato legado 1 também verifica hash/decode/round-trip de píxeis dos PNGs).
6. **Integrar** (opcional): a instalação em uma raiz do UNI2-IM (`install`) copia `manifest.json`, o `.cg` do pacote e o `palette.pal` opcional para `Packs/ModSprites/<Character>/<Variant>/` (`tools/assemble_mod.py` compila entradas legadas formato 1 para o formato 2, recusa arquivos PNG em `Packs/ModSprites` e `Palettes` e nunca sobrescreve `.pal` não relacionados). O add-on híbrido (`src/addon/`, `menu.lua` + `Uni2ModSpritesAddon.dll`, API de add-on v7 + API de UI Lua) varre pacotes válidos, grava `catalog.json`/`status.json` e gera uma `Palettes/<Character>/<Variant>.pal` selecionável por pacote válido (do `palette.pal` do pacote, senão da paleta embutida do `.cg`; paleta contada UNI2-IM de 1176 bytes; colisões preservam arquivos não relacionados). Hooks em `PaletteChoice::Apply`/`RememberFor`/`ForgetFor` (mais polling de INI/worn) ligam a seleção local de paleta no jogo ao `sprites/chrNNN.cg` correspondente copiado para `Mods/data/chrNNN/chrNNN.cg`, onde a camada de overrides de arquivos já existente do UNI2-IM o carrega; seleções stock/estrangeiras/vazias removem o `.cg` gerenciado. Hooks em `BuildLocal`/lobby suprimem paletas geradas do compartilhamento online de paleta/lobby e somente o lado local pode ativar um `.cg` online. O menu Lua (`F1 -> Mod -> Sprite Variations — Status`) é uma visão de status/diagnósticos que grava `Enabled`, `apply.request` / `rescan.request` / `diagnostics.request`; o callback nativo `OnFrame` os aplica ao vivo sem reiniciar e despacha exportações de diagnósticos para variações válidas a uma thread de trabalho em segundo plano de baixa prioridade (a conclusão é registrada em log/toast a partir de `OnFrame`, uma exportação por vez). Overrides gerenciados e registros de paletas geradas ficam em `state.json` formato 2 (estado formato 1 migra com limpeza hash-verificada de `.cg`/`.pal` legados em `Mods`); arquivos `.cg`/`.pal` não gerenciados nunca são sobrescritos.

## Fluxo de dados: bundles editáveis

`bundle export` grava `manifest.json` (identidade do personagem, ids/nomes/dimensões dos sprites, tamanhos e hashes SHA-256 dos PNGs, metadados da paleta opcional), `sprites/NNNN.png` indexados e `palette/palette.pal` opcional como diretório, ZIP, TAR ustar ou TAR gzip de membro único. `bundle inspect` é somente leitura e valida contêiner, manifesto e estrutura de PNG/paleta, relatando divergências de hash do manifesto para PNGs editados externamente. `bundle import` valida cada entrada e testa cada PNG com `CgFile::writeImage` antes de tocar em `edits/`, compara o character id do manifesto com o do projeto, ignora sprites inalterados, reverte sprites iguais ao original e grava edições alteradas transacionalmente (com rollback em falha). Edições salvas existentes que mudariam exigem flags explícitas de sobrescrita mais confirmação. A resolução de paleta ocorre antes do mapeamento RGBA: um `palette/palette.pal` declarado é autoritativo; senão, diferenças em índices usados nas tabelas PLTE dos PNGs indexados são capturadas quando o projeto é stock e devem concordar entre os sprites; uma paleta declarada ou capturada troca a paleta do projeto (`paletteApplied` / `palette_applied`), enquanto divergências são rejeitadas (`palette_mismatch`, `palette_inconsistent`). A exportação de diagnósticos lê sprites do projeto/pacote somente leitura e grava apenas fora da origem.

## Fluxo de dados: MCP

`uni2-mcp` (ou um binário de domínio) lê JSON-RPC 2.0 delimitado por quebras de linha ou com enquadramento `Content-Length` da entrada padrão. Um `ToolRegistry` contém `ToolSpec`s com schemas JSON de entrada e saída. `tools/call` valida os argumentos contra o schema de entrada, executa o handler (as mesmas funções do núcleo que a CLI), valida o resultado contra o schema de saída e retorna `content` (resumo em texto + JSON quando pequeno, mais `image/png` para `sprite_render`) e `structuredContent`. Falhas de ferramenta retornam `isError: true`; erros de protocolo usam códigos de erro JSON-RPC padrão (`-32700`, `-32600`, `-32601`, `-32602`). As chamadas são anexadas a um log de auditoria JSONL, a menos que esteja desativado.

## Limites de segurança

- A pasta do jogo nunca é alvo de gravação do núcleo. Os escritores aceitam caminhos explícitos de projeto/saída; guardas rejeitam caminhos sob `data/chrNNN` ou `original/` para saídas `.cg` reconstruídas, e saídas `.ha6`/`.pat` em qualquer lugar. Projetos de importação do jogo são recusados dentro da raiz do jogo, `data/chrNNN` ou `UNI2-IM`; exportação/importação de bundle recusa caminhos do jogo e `original/`.
- Arquivos de bundle são analisados em memória com limites de entradas/tamanho e rejeitam traversal, caminhos absolutos/com unidade, duplicatas, symlinks, criptografia, compressão não suportada, ZIP64, CRCs inválidos e gzip malformado/multi-membro.
- `variation_install` e `variation_restore_backup` exigem `confirm=true`; instalar sobre arquivos existentes exige `overwrite=true` e cria um backup no diretório de estado.
- Gravações em `.cg` são limitadas a `typeId == 0` de 8bpp, intervalos inline, `copyFlag == 0`, sem sobreposições/fora dos limites; caso contrário, o arquivo é reportado como não suportado e nunca é gravado.
- A sandbox Lua é somente leitura e limitada em recursos.

## Pontos de extensão

- Novas codificações de imagem: estenda `CgFile` somente após documentar as garantias; imagens não suportadas são catalogadas.
- Novos fluxos de paleta (PAL Color Studio) devem ficar em um módulo de núcleo dedicado que compartilhe `PalFile` e as camadas de projeto/pacote; veja `ROADMAP.md`.
- Novas ferramentas MCP: adicione um `ToolSpec` + handler em `src/mcp/src/*Tools.cpp`, adicione testes em `tests/integration/mcp_tests.cpp`, regenere `mcp/schemas/` e `docs/MCP_TOOLS_REFERENCE.md`.
