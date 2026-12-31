> Documento em português (pt-BR). A versão canônica em inglês está em [../BUILDING.md](../BUILDING.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Compilação

Uni2-ModSprites-Addon é um projeto C++17/CMake. O núcleo, a CLI, a ferramenta de auditoria e os servidores MCP compilam em qualquer ambiente
onde CMake, um compilador C++17 e Python 3 (opcional, para `uni2-mod`) estejam disponíveis. O editor desktop tem duas
interfaces: GTK 3 no Linux e Win32/GDI no Windows.

## Requisitos

| Componente | Linux | Windows |
|---|---|---|
| Compilador | GCC ou Clang com C++17 | MSVC 2019+ (x86/x64) ou MinGW i686 |
| Sistema de build | CMake ≥ 3.16, Ninja ou Make | CMake ≥ 3.16, gerador Visual Studio |
| Interface do editor | arquivos de desenvolvimento `gtk+-3.0` (`libgtk-3-dev`, pkg-config) | Bibliotecas Win32 (gdi32, comctl32, comdlg32, ole32, shell32, uuid) |
| Opcional | Python 3 (montagem do mod, scripts), ferramentas de `tests/integration` | Python 3 |
| Testes | CTest (compilado automaticamente quando não há compilação cruzada) | CTest |
| AppImage | `packaging/build_appimage.sh`, curl, linuxdeploy, appimagetool | — |
| Build do Mod | cross-build do add-on Win32 (MinGW i686) + montagem (`tools/assemble_mod.py`) | Ferramentas C++ x86 do Visual Studio, Python 3, CMake |

As fontes de terceiros são incluídas no repositório (vendored): `lodepng` e Lua 5.4. O Lua pode ser desabilitado com `-DUNI2_SPRITE_ENABLE_LUA=OFF`.

## Linux

```bash
sudo apt-get install build-essential cmake ninja-build pkg-config libgtk-3-dev python3
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/uni2-sprite --help
./build/uni2-sprite-editor
```

Se o GTK 3 estiver ausente, o CMake imprime um aviso e ignora o `uni2-sprite-editor`, mas ainda compila a CLI, a ferramenta de
auditoria, os servidores MCP e as bibliotecas. Sem o Lua, comandos/ferramentas de automação relatam o recurso como indisponível.

### Testes

`ctest` executa três suítes de teste:

1. `unit` — formatos, round-trip de imagem, regras de projeto/importação, Lua, modelo do editor e a lógica do
   add-on híbrido (`addon_apply_variation`, `addon_catalog_and_none_selector`, `addon_menu_lua_contract`: seleção
   de pacotes, catálogo, overrides gerenciados, proteção de arquivos não gerenciados e comportamento do menu Lua).
2. `integration` — testes de ponta a ponta de projeto, reconstrução e pacote em fixtures sintéticos.
3. `mcp` — servidor de ferramentas JSON-RPC (schemas, framing, ferramentas, log de auditoria, sandbox, tratamento de erros).

Os testes usam fixtures sintéticos em `tests/fixtures/synthetic/` (regenere com
`python3 tests/fixtures/make_fixtures.py tests/fixtures/synthetic`). Nenhum arquivo do jogo é necessário.

### AppImage

`packaging/build_appimage.sh [BUILD_DIR] [OUTPUT_DIR]` agrupa o editor GTK 3 mais `uni2-sprite`,
`uni2-sprite-audit`, `uni2-mcp` e os servidores de domínio em um único AppImage. O script baixa o linuxdeploy, o
plugin GTK do linuxdeploy e o appimagetool para um diretório de cache no primeiro uso; os workflows de release/CI o executam no
Ubuntu 22.04. Veja `packaging/uni2-modsprites-addon.desktop`, o despachante `packaging/AppRun` e o ícone gerado.

O AppImage abre o editor sem argumentos e também executa diretamente o CLI, a ferramenta de auditoria e os
servidores MCP incluídos (o despachante carrega o ambiente embutido sem precisar extrair):

```bash
./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage              # editor GTK 3
./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage cli --help   # uni2-sprite
./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage audit --help # uni2-sprite-audit
./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage mcp --list-tools
./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage uni2-mcp-variations --list-tools
./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage --help       # uso do despachante

# AppDir completo (também expõe usr/share/doc/uni2-modsprites-addon/{docs,skills,knowledge,characters})
./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage --appimage-extract
```

O AppImage usa o editor GTK em modo escuro por padrão quando a área de trabalho não informa preferência de
esquema de cores; use `Exibir -> Modo escuro` ou `UNI2_UI_THEME=dark|light` para alterar (veja [EDITOR_GUIDE.md](EDITOR_GUIDE.md)).

### Pacotes de scripts (Linux e Windows)

O workflow de release também publica arquivos autônomos somente de scripts:
`Uni2-ModSprites-Addon-<version>-scripts-linux.zip` e `Uni2-ModSprites-Addon-<version>-scripts-windows.zip`.
Eles contêm `scripts/linux/*.sh` ou `scripts/windows/*.ps1`, os exemplos Lua somente leitura compartilhados de
`scripts/lua/`, o README da plataforma e `LICENSE`; sem binários ou arquivos do jogo. Os wrappers encaminham os
argumentos para `uni2-sprite` / `uni2-sprite.exe` (os wrappers Linux também chamam o AppImage com `cli`) e localizam
a ferramenta por `UNI2_SPRITE`, `UNI2_APPIMAGE`, o diretório pai/dos scripts ou `PATH`. Tarefas de exemplo:
importação de personagem, paleta info/set/reset, exportação/importação de bundle, exportação de diagnósticos,
construção/validação/instalação de variação, listagem de pacotes e `lua run` com os exemplos incluídos. Veja
[scripts/README.md](../../scripts/README.md), `scripts/linux/README.md` e `scripts/windows/README.md`.

Compile ambos localmente com:

```bash
python3 tools/assemble_scripts.py --platform linux --out dist
python3 tools/assemble_scripts.py --platform windows --out dist
```

A CI testa os wrappers Bash contra um projeto sintético e os wrappers PowerShell no Windows; o workflow de release
envia os zips junto com os artefatos Windows e Linux.

## Windows (MSVC, recomendado)

```powershell
cmake -S . -B build -A x64 -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
build\Release\uni2-sprite.exe --help
build\Release\uni2-sprite-editor.exe
```

Isso produz `uni2-sprite-editor.exe` (GUI Win32/GDI, `file name` `uni2-sprite-editor.exe`), `uni2-sprite.exe`,
`uni2-sprite-audit.exe`, `uni2-mcp.exe` e os onze servidores `uni2-mcp-<domain>.exe`. A configuração x64 ignora o
alvo `uni2_modsprites_addon` porque o add-on do UNI2-IM é uma DLL PE32 exclusiva de x86; compile-o separadamente com
`-A Win32` (veja [MOD_BUILDING.md](MOD_BUILDING.md)). O workflow `Release` do GitHub Actions empacota tudo em
`Uni2-ModSprites-Addon-<version>-windows-x64.zip`.

### Compilação cruzada para Windows com MinGW i686

Para compilar cruzado executáveis PE de 32 bits a partir do Linux, `cmake/toolchain-mingw-i686.cmake` está incluído. Exemplo
com uma toolchain MinGW i686 (GCC/G++ mais windres):

```bash
cmake -S . -B build-windows -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw-i686.cmake \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-windows
```

A compilação cruzada produz ferramentas de console PE32 e um editor GUI Win32 (`uni2-sprite-editor.exe`) com os testes ignorados.
Binários compilados cruzados localmente não foram executados no Windows; o job de CI com MSVC é a verificação de referência em
tempo de execução. O caminho Win32 também funciona com MSVC.

## Compilando o Mod

Veja [MOD_BUILDING.md](MOD_BUILDING.md):

- `cmake --build build --target uni2-mod` compila o add-on híbrido quando o alvo `uni2_modsprites_addon` está
  disponível (configuração Windows/x86 de 32 bits) ou usa `-DUNI2_MOD_ADDON_DIR=<staged dir>`, e então monta pacotes
  a partir de `inbox/` com `tools/assemble_mod.py`.
- `tools/build_mod.ps1` compila a DLL do add-on Win32 (`addon.ini`, `menu.lua`, DLL), verifica-a com
  `tools/verify_addon.py` e monta o Mod completo no Windows.
- `.github/workflows/release.yml` compila o pacote `.exe` do Windows, o AppImage do Linux e o Mod, e os publica
  como GitHub Release em tags `v*`.

## Outras opções de compilação

| Opção CMake | Padrão | Efeito |
|---|---|---|
| `UNI2_SPRITE_BUILD_GUI` | `ON` | compilar a interface desktop (GTK 3 / Win32) |
| `UNI2_SPRITE_BUILD_TESTS` | `ON` | compilar os alvos do CTest em builds nativos |
| `UNI2_SPRITE_ENABLE_LUA` | `ON` | incorporar automação Lua 5.4 em sandbox |
| `UNI2_MOD_INBOX` | `<repo>/inbox` | pasta de inbox para `uni2-mod` |
| `UNI2_MOD_OUTPUT` | `<build>/mod/Uni2-ModSprites-Addon` | pasta de saída do Mod |
| `UNI2_MOD_VARIANTS` | vazio | caminho de pacote extra para `uni2-mod` |
| `UNI2_MOD_ADDON_DIR` | vazio | diretório preparado do add-on (`addon.ini`, `menu.lua`, `Uni2ModSpritesAddon.dll`) para `uni2-mod` |
| `UNI2_MOD_OVERWRITE` | `OFF` | substituir variações existentes na saída do Mod |

Exemplo de build mínimo (somente CLI + MCP):

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DUNI2_SPRITE_BUILD_GUI=OFF -DUNI2_SPRITE_BUILD_TESTS=OFF
cmake --build build
```

## Layout instalado

`cmake --install build --prefix <prefix>` instala `uni2-sprite`, `uni2-sprite-audit`, `uni2-mcp`, os servidores
de domínio e (se compilado) `uni2-sprite-editor` em `<prefix>/bin`.

## Adicionando a identidade do código-fonte

O nome do projeto é **Uni2-ModSprites-Addon** (CMake `project(Uni2-ModSprites-Addon)`, `kProjectName` em
`src/core/include/sprite/Version.h`, string do gerador em arquivos JSON). Os nomes dos executáveis permanecem `uni2-sprite`,
`uni2-sprite-editor`, `uni2-sprite-audit` e `uni2-mcp*` para compatibilidade de linha de comando. Autor: **MrWest**.
