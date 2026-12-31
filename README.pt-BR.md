# Uni2-ModSprites-Addon

**Autor: MrWest** · [English](README.md) · [Português (pt-BR)](README.pt-BR.md) · [Español](README.es.md)

Editor desktop de sprites, núcleo C++ headless, CLI, servidores MCP e ferramentas de Mod para UNI2-IM voltados aos
sprites de batalha de **UNDER NIGHT IN-BIRTH II Sys:Celes** (`chrNNN.cg`), com edição real de pixels,
reconstrução sem perdas e pacotes Tipo B de variação de sprites para o
[UNI2-Improvement-Mod](https://github.com/Zanaylo/UNI2-Improvement-Mod) (UNI2-IM).

O projeto edita **pixels indexados reais dentro de arquivos `.cg`**: um chapéu, troca de roupa ou recolorização é
pintado nos próprios pixels do sprite e reconstruído em um pacote `.cg`.

> **Status:** A Fase 1 (formatos, projetos, reconstrução, editor, CLI, pacotes Tipo B), a Fase 2
> (auditoria de 28 personagens, base de conhecimento, servidores MCP, Skills, documentação em inglês/pt-BR/es)
> e os fluxos de transferência (importação direta da pasta do jogo e bundles PNG editáveis) estão implementados
> e cobertos por testes automatizados. Builds MSVC das ferramentas Windows e do Mod são
> produzidos pelo GitHub Actions; **a validação dentro do jogo de variações de sprites/paletas não foi
> realizada** (status *Em investigação*). O PAL Color Studio está especificado e **planejado**, não implementado;
> existem apenas as primitivas de paleta do projeto. Veja [docs/pt-BR/ROADMAP.md](docs/pt-BR/ROADMAP.md) para o
> estado honesto por área.

Nenhum arquivo do jogo, sprite extraído ou binário proprietário está incluído neste repositório.

## Recursos

- **Formatos** (C++17, sem dependência do jogo): parser/escritor `.cg` (BMP Cutter3), leitor de `.pal` stock e
  UNI2-IM e escritor de contêiner personalizado, parsers somente leitura de `.pat` e `.ha6`.
- **Projetos**: copiam os originais com SHA-256, extraem sprites suportados para PNG indexado de 8 bits + metadados
  JSON, guardam edições separadas dos originais e validam a integridade antes de cada gravação/empacotamento.
- **Edição**: fluxo de PNG indexado que preserva índices; a importação rejeita mudanças de dimensão, pixels fora
  dos spans e cores RGBA ambíguas; comparação original/modificado; reversão; ida e volta com editor externo.
- **Reconstrução**: sobrescreve apenas os bytes dos spans de pixels editados em uma cópia do `.cg` original,
  reanalisa e verifica, com ida e volta de segunda passagem; zero edições significa saída idêntica byte a byte.
  Arquivos `.ha6`, `.pat` e dados de gameplay nunca são modificados.
- **Importação do jogo e bundles editáveis**: descobre pastas de personagem em uma instalação local do jogo ou na
  árvore `UNI2-IM/Packs` (somente leitura) e importa para um novo projeto; exporta bundles PNG
  editáveis (`directory`, `.zip`, `.tar`, `.tar.gz`/`.tgz`) com `manifest.json` e hashes, valida cada
  sprite/regra somente leitura (`bundle validate` / `bundle_validate`), inspeciona e reimporta PNGs editados de
  forma transacional com dry-run e proteções de sobrescrita. A importação captura um `palette/palette.pal`
  declarado ou uma paleta consistente dos PNGs indexados e troca a paleta do projeto para ela (`palette_applied`);
  divergências são rejeitadas como `palette_mismatch` / `palette_inconsistent`.
- **Pacotes de variação (Tipo B)**: manifesto formato 2 — `manifest.json` (`uni2-sprite-variant`) + `chrNNN.cg`
  reconstruído + `palette.pal` opcional, com metadados de sprites, flags de segurança, lista de alvos permitidos e
  hashes; validados antes de instalar/estagiar em `UNI2-IM/Packs/ModSprites/<Personagem>/<Variação>/` com a paleta
  gerada em `UNI2-IM/Palettes/<Personagem>/<Variação>.pal`. Pacotes opcionais derivados `csel`/`ava` (quando há
  templates originais) são validados com hash/tamanho. Pacotes legados formato 1 (com PNGs editados) continuam
  legíveis e `tools/assemble_mod.py` os compila para o formato 2.
- **Exportação de diagnósticos**: `uni2-sprite diagnostics export` / MCP `diagnostics_export` (e o botão
  **Diagnostics** do add-on) gravam um pacote genérico de diagnósticos orientado a IA para qualquer personagem:
  `.pal` de diagnóstico contado, mapa de índices usados, visão geral dos sprites, máscaras 1-bit por índice, CSV
  de contagem de índices, `layout.json`, `manifest.json` e um README localizado. Veja
  [docs/pt-BR/DIAGNOSTICS_EXPORT.md](docs/pt-BR/DIAGNOSTICS_EXPORT.md).
- **Editor desktop**: GTK 3 no Linux, Win32/GDI no Windows; inglês por padrão com `UNI2_UI_LANG=en|pt-BR|es`
  (ou fallback pelo locale) e `Exibir -> Modo escuro` / `UNI2_UI_THEME=dark|light` no GTK. Criar/abrir projeto,
  lista de sprites com miniaturas, zoom, fundos, comparação, painel de paleta indexada, ferramentas de pixel, editor
  externo, validar, construir/instalar pacote.
- **CLI**: `uni2-sprite` (comandos de projeto, sprite, paleta, pacote, jogo, bundle, diagnostics e Lua) e
  `uni2-sprite-audit`.
- **Servidores MCP**: `uni2-mcp` mais onze binários por domínio (`uni2-mcp-{projects,formats,sprites,animations,
  palettes,reconstruction,characters,variations,bundles,scripts,knowledge}`), **51 ferramentas validadas por
  schema** em 11 domínios, JSON-RPC 2.0 sobre stdio (framing por nova linha ou `Content-Length`), log de auditoria e
  proteções de gravação.
- **Automação Lua**: Lua 5.4 somente leitura em sandbox (`app.*`, `log`, `fail`, limites; sem
  `os`/`io`/`package`/`debug`).
- **Add-on híbrido do UNI2-IM**: `addon.ini` + `menu.lua` (UI Lua) + `Uni2ModSpritesAddon.dll` (API de add-ons v7)
  varrem `UNI2-IM/Packs/ModSprites/<Personagem>/<Variação>/` em uma thread de trabalho própria, validam pacotes
  Tipo B (arquivo de batalha + `csel`/`ava` opcionais) e geram uma `<Variação>.pal` selecionável por pacote válido
  em `UNI2-IM/Palettes/<Personagem>/` sem sobrescrever paletas não relacionadas. Escolher essa paleta gerada no menu
  normal de paletas do jogo ativa a variação para aquele lado; em batalha o add-on troca o `chrNNN.cg`
  correspondente em memória por meio de um **shadow palette owner** por lado (P1 e P2 podem usar variações diferentes
  do mesmo personagem) e nunca grava `.cg` em `UNI2-IM/Mods/`. Seleção, seleção de personagem, lobby e prévia do
  picker sempre mostram os sprites originais; paletas stock/estrangeiras mantêm o arquivo original, e paletas geradas
  são suprimidas do compartilhamento online de paleta/lobby. A janela **Sprite Variations — Status** (`F1 -> Mod`)
  é uma visão somente leitura de status/diagnósticos de pacotes, estado/colisões de paletas, contadores de hooks e
  batalha, estado de pré-carga/shadow owner por variante, seleção local e último relatório de aplicação; tem toggle
  **Enabled**, **Refresh packages** e um botão **Diagnostics** por variação (`diagnostics.request`) exportado em
  thread de diagnósticos em segundo plano de baixa prioridade. Requisições são aplicadas ao vivo sem reiniciar o
  jogo. Testado por unidade/contrato/smoke e verificado por PE; carregamento no jogo real, hooks de paleta,
  renderização do shadow owner e supressão online pendentes de verificação manual.
- **Build do Mod**: `tools/assemble_mod.py`, alvo CMake `uni2-mod`, `tools/build_mod.ps1` e fluxo `inbox/`:
  coloque pacotes de personagem validados em `inbox/` e construa a pasta/zip do Mod com o add-on híbrido em
  `UNI2-IM/Addons/Uni2-ModSprites-Addon/` sem tocar em `data/` do jogo.
- **Camada de IA**: base de conhecimento (`knowledge/index.json`, 80 fatos classificados), documentação por
  personagem (`characters/`, 28 personagens × 7 documentos × en/pt-BR/es), **47 Skills** (`skills/`), configs de
  cliente MCP (`docs/mcp/`), fluxos de trabalho ponta a ponta.
- **Documentação**: inglês por padrão com versões completas em `pt-BR` e `es` em `docs/pt-BR/` e `docs/es/`.

## Download / releases

O GitHub Actions (`.github/workflows/release.yml`) compila e anexa em tags `v*` (ou execução manual):

- **Pacote Windows `.exe`** (`Uni2-ModSprites-Addon-<version>-windows-x64.zip`): editor, CLI, ferramenta de
  auditoria, servidores MCP e documentação.
- **AppImage Linux** (`Uni2-ModSprites-Addon-<version>-x86_64.AppImage`): editor GTK 3 (escuro por padrão quando a
  área de trabalho não informa preferência de esquema de cores, com `Exibir -> Modo escuro`), além de CLI, auditoria
  e MCP. O despachante os executa sem extrair: `cli`, `audit`, `mcp`, qualquer ferramenta `uni2-*`, ou sem argumento
  para abrir o editor.
- **Pacotes de scripts** (`Uni2-ModSprites-Addon-<version>-scripts-linux.zip` e
  `Uni2-ModSprites-Addon-<version>-scripts-windows.zip`): wrappers Bash/PowerShell prontos para o CLI (importação de
  personagem, paletas, bundles, diagnósticos, pacotes de variação, exemplos de Lua em sandbox), exemplos Lua somente
  leitura, README e LICENSE. Aponte para o AppImage/binário com `UNI2_APPIMAGE`/`UNI2_SPRITE` ou coloque-os na mesma
  pasta; veja [scripts/README.md](scripts/README.md).
- **Mod** (`Uni2-ModSprites-Addon-<version>-mod.zip`): add-on híbrido do UNI2-IM
  (`UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}`) mais pacotes Tipo B
  montados; adicione seus próprios pacotes via `inbox/` ou compile localmente com `tools/build_mod.ps1`.

Os assets do release incluem `SHA256SUMS.txt`. Os workflows rodam no GitHub quando o mantenedor faz push; nada é
publicado a partir do ambiente de desenvolvimento.

## Início rápido (Linux)

```bash
sudo apt-get install build-essential cmake ninja-build pkg-config libgtk-3-dev python3
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure

# CLI
./build/uni2-sprite --help
./build/uni2-sprite project create --name "My Project" \
  --cg /path/to/chr007.cg --pal /path/to/chr007.pal --pat /path/to/chr007.pat \
  --ha6 /path/to/chr007.ha6 --out /tmp/my-project
./build/uni2-sprite extract --project /tmp/my-project
./build/uni2-sprite export --project /tmp/my-project --id 8 --out sprite8.png --indexed
./build/uni2-sprite import --project /tmp/my-project --id 8 --png edited8.png
./build/uni2-sprite validate --project /tmp/my-project

# Descoberta/importação da pasta do jogo e bundles editáveis
./build/uni2-sprite game list --root /path/to/game --hashes
./build/uni2-sprite game import --root /path/to/game --character chr007 --out /tmp/character-project
./build/uni2-sprite bundle export --project /tmp/character-project --out /tmp/character-bundle.zip --format zip
./build/uni2-sprite bundle inspect --bundle /tmp/character-bundle.zip
./build/uni2-sprite bundle import --project /tmp/character-project --bundle /tmp/character-bundle.zip --dry-run

# Exportação de diagnósticos (CLI; também via MCP diagnostics_export e menu do add-on)
./build/uni2-sprite diagnostics export --project /tmp/character-project --out /tmp/character-diagnostics --lang pt-BR

# Editor desktop (UNI2_UI_LANG=pt-BR ou es para interface localizada)
./build/uni2-sprite-editor

# MCP (JSON-RPC sobre stdio delimitado por nova linha; veja docs/pt-BR/MCP_INSTALLATION.md)
./build/uni2-mcp --list-tools

# Despachante do AppImage de release (sem argumentos abre o editor; sem extrair)
./Uni2-ModSprites-Addon-<version>-x86_64.AppImage --help
./Uni2-ModSprites-Addon-<version>-x86_64.AppImage cli --help
./Uni2-ModSprites-Addon-<version>-x86_64.AppImage mcp --list-tools
./Uni2-ModSprites-Addon-<version>-x86_64.AppImage --appimage-extract  # docs/skills em squashfs-root/usr/share/doc/
```

O build Windows (MSVC), o cross-build MinGW e o build do Mod estão documentados em
[docs/pt-BR/BUILDING.md](docs/pt-BR/BUILDING.md) e [docs/pt-BR/MOD_BUILDING.md](docs/pt-BR/MOD_BUILDING.md).

## Estrutura do repositório

```
src/core/            sistema de arquivos, SHA-256, JSON, versão
src/formats/         parsers e escritores .cg, .pal, .pat, .ha6
src/image/           PNG indexado/RGBA, renderização de checker/fundo, escala
src/extraction/      catálogo de sprites, referências de animação, estatísticas
src/reconstruction/  reconstrução in-place do .cg + validação
src/project/         layout do projeto, extração, importações, edições, validação
src/integration/     pacotes Tipo B de variação (build/validate/install/list)
src/bundles/         importação da pasta do jogo + exportação/inspeção/importação de bundles PNG editáveis
src/diagnostics/     exportação genérica de diagnósticos de índices de paleta orientada a IA
src/editor/          EditorModel, frontend GTK 3, frontend Win32/GDI, localização UiText
src/lua/             automação Lua 5.4 em sandbox
src/mcp/             servidor MCP stdio, registro, 11 domínios de ferramentas
src/cli/             uni2-sprite e uni2-sprite-audit
src/addon/           add-on híbrido do UNI2-IM: menu.lua + DLL nativa (API v7) + manifesto addon.ini
tests/               testes de unidade, integração, MCP e fixtures sintéticas
third_party/         lodepng, Lua 5.4 (licenças em THIRD_PARTY_NOTICES.md)
docs/                documentação (en) + docs/pt-BR + docs/es + configs docs/mcp
knowledge/           base de conhecimento compartilhada (fatos com classificação e fonte)
characters/          28 personagens × 7 documentos (en, pt-BR, es)
skills/              biblioteca de Skills (general, workflows, characters, palettes)
mcp/                 schemas, notas de servidor e notas de ferramenta
tools/               geradores, montadores e validadores do repositório
scripts/             scripts locais de verificação (Linux/macOS e Windows)
packaging/           script AppImage, arquivo desktop, ícone gerado
inbox/               coloque pacotes Tipo B válidos aqui para o build do Mod
```

## Documentação

A versão canônica em inglês está em [README.md](README.md) e em [docs/](docs/). Documentação localizada:

| Documento | Conteúdo |
|---|---|
| [ARCHITECTURE.md](docs/pt-BR/ARCHITECTURE.md) | camadas, fluxo de dados, mapa de módulos |
| [TECHNICAL_DECISIONS.md](docs/pt-BR/TECHNICAL_DECISIONS.md) | decisões e alternativas rejeitadas |
| [FORMAT_SUPPORT.md](docs/pt-BR/FORMAT_SUPPORT.md) | matriz de suporte `.cg/.pal/.pat/.ha6` |
| [SPRITE_EXTRACTION.md](docs/pt-BR/SPRITE_EXTRACTION.md) | pipeline de extração |
| [SPRITE_RECONSTRUCTION.md](docs/pt-BR/SPRITE_RECONSTRUCTION.md) | reconstrução e regras de segurança |
| [PALETTE_INTEGRATION.md](docs/pt-BR/PALETTE_INTEGRATION.md) | formatos de paleta, paletas geradas, shadow owners de batalha e integração via add-on híbrido do UNI2-IM |
| [PALETTE_STUDIO.md](docs/pt-BR/PALETTE_STUDIO.md) | PAL Color Studio planejado e lacunas atuais |
| [EDITOR_GUIDE.md](docs/pt-BR/EDITOR_GUIDE.md) | uso do editor desktop |
| [PROJECT_FORMAT.md](docs/pt-BR/PROJECT_FORMAT.md) | formato do diretório de projeto |
| [BUNDLE_TRANSFER.md](docs/pt-BR/BUNDLE_TRANSFER.md) | descoberta/importação da pasta do jogo, bundles PNG editáveis e validação somente leitura |
| [DIAGNOSTICS_EXPORT.md](docs/pt-BR/DIAGNOSTICS_EXPORT.md) | exportação genérica de diagnósticos de índices de paleta (CLI, MCP, menu do add-on) |
| [BUILDING.md](docs/pt-BR/BUILDING.md) | builds Linux/Windows, testes, AppImage |
| [MOD_BUILDING.md](docs/pt-BR/MOD_BUILDING.md) | pipeline do Mod, `inbox/`, empacotamento do add-on híbrido, workflow de release |
| [AI_INTEGRATION.md](docs/pt-BR/AI_INTEGRATION.md) | visão geral da camada de IA |
| [MCP_ARCHITECTURE.md](docs/pt-BR/MCP_ARCHITECTURE.md) | servidor MCP, transporte, validação, proteções de gravação |
| [MCP_INSTALLATION.md](docs/pt-BR/MCP_INSTALLATION.md) | configuração de clientes MCP |
| [MCP_TOOLS_REFERENCE.md](docs/pt-BR/MCP_TOOLS_REFERENCE.md) | todas as 51 ferramentas MCP (gerado) |
| [SKILLS_GUIDE.md](docs/pt-BR/SKILLS_GUIDE.md) | biblioteca de Skills |
| [AI_WORKFLOWS.md](docs/pt-BR/AI_WORKFLOWS.md) | fluxos de trabalho ponta a ponta para agentes |
| [CHARACTER_COMPATIBILITY.md](docs/pt-BR/CHARACTER_COMPATIBILITY.md) | matriz de 28 personagens (gerado) |
| [AI_SECURITY.md](docs/pt-BR/AI_SECURITY.md) | modelo de segurança de IA/MCP |
| [CONTRIBUTING.md](docs/pt-BR/CONTRIBUTING.md) | regras de contribuição |
| [SECURITY.md](docs/pt-BR/SECURITY.md) | invariantes de segurança do núcleo |
| [ROADMAP.md](docs/pt-BR/ROADMAP.md) | estado honesto por área |
| [CHANGELOG.md](docs/pt-BR/CHANGELOG.md) | histórico de versões |
| [docs/mcp/](docs/mcp/) | exemplos de configuração de clientes |
| [docs/pt-BR/](docs/pt-BR/README.md) · [docs/es/](docs/es/README.md) | índices de documentação localizada |

## Resumo de verificação

- As suítes CTest passam localmente: 3177 verificações de unidade (incluindo as suítes do add-on
  `addon_apply_variation`, `addon_catalog_and_none_selector` e `addon_menu_lua_contract` e `bundle_validation`),
  235 de integração e 1390 de MCP — 4802 verificações, 0 falhas (veja [CHANGELOG.md](docs/pt-BR/CHANGELOG.md)
  para a execução registrada).
- `uni2-sprite-audit`: 28/28 personagens stock passam por criação de projeto, extração, importação sem alterações,
  edição de 2 pixels, reconstrução validada, rejeição de mudança de dimensão, reversão e validação de pacote Tipo B.
- `tools/check_repo.py` e `tools/validate_skills.py` rodam na CI e localmente.
- Ainda não verificado: carregamento do add-on dentro do host UNI2-IM real, execução de binários Windows aqui,
  seleção pelo menu/renderização/reprodução dentro do jogo em execução (incluindo criação do shadow palette owner),
  execução da CI Windows. Acompanhado em [ROADMAP.md](docs/pt-BR/ROADMAP.md).

## Autor e licença

Criado por **MrWest**.

O código do projeto é licenciado sob MIT (veja [LICENSE](LICENSE)). Componentes de terceiros incluídos: lodepng
(licença zlib) e Lua 5.4 (MIT). Veja [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
