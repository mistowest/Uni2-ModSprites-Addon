> Documento em português (pt-BR). A versão canônica em inglês está em [../MOD_BUILDING.md](../MOD_BUILDING.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Compilação do Mod e Adição de Personagens Modificados

Este guia explica como o **Uni2-ModSprites-Addon** monta o **Mod** para o
[UNI2-IM (UNI2-Improvement-Mod)](https://github.com/Zanaylo/UNI2-Improvement-Mod) e como continuar adicionando
personagens modificados ao longo do tempo. O Mod de release é publicado pelo workflow do GitHub Actions
`.github/workflows/release.yml` junto com o pacote `.exe` do Windows e o AppImage do Linux.

## O que é o Mod

O Mod é uma árvore de pastas pronta para extrair na pasta do jogo (`uni2.exe`), instalada junto a uma instalação
normal do UNI2-IM:

```
Uni2-ModSprites-Addon/
  UNI2-IM/
    Addons/
      Uni2-ModSprites-Addon/
        addon.ini                 manifesto do add-on do UNI2-IM (API v7)
        menu.lua                  menu Sprite Variations (UI Lua do UNI2-IM, seleção ao vivo)
        Uni2ModSpritesAddon.dll   add-on nativo: catálogo, validação e overrides .cg/.pal
    Palettes/
      <CharacterFolder>/<VariationName>/
        manifest.json         pacote de variação Type B (manifesto formato 2)
        sprites/<chrNNN>.cg   arquivo de sprites reconstruído completo
        palette.pal           paleta opcional incluída na variação
  BUILD_INFO.json             o que foi compilado, hashes do add-on/pacotes, avisos
  LICENSE, THIRD_PARTY_NOTICES.md
```

- O Mod inclui um **add-on híbrido do UNI2-IM** (`Id = uni2-modsprites-addon`, `Entry = menu.lua`,
  `Native = Uni2ModSpritesAddon.dll`) compilado contra a API de add-on v7 e a API de UI Lua do UNI2-IM. Ele não
  instala hooks e nunca aplica patches nos binários do UNI2-IM: o próprio `AddonManager` do UNI2-IM carrega o
  script de menu e a DLL na inicialização.
- O add-on varre `UNI2-IM/Palettes/<CharacterFolder>/<VariationName>/` em busca de pacotes Type B válidos, grava a
  lista selecionável em `catalog.json` e copia o `sprites/chrNNN.cg` selecionado para
  `UNI2-IM/Mods/data/chrNNN/chrNNN.cg`, onde a camada de overrides de arquivos já existente do UNI2-IM o carrega.
  Quando o pacote declara um `palette.pal` válido, ele também sintetiza uma paleta de jogo contada de 130 linhas e
  a instala atomicamente com o `.cg` em `UNI2-IM/Mods/data/chrNNN/chrNNN.pal` (somente a paleta de batalha; paletas
  `_csel`/`_coloredit` nunca são tocadas). Apenas arquivos `.cg`/`.pal` instalados anteriormente por este add-on
  são substituídos ou removidos; um `.cg` ou `.pal` não gerenciado bloqueia o par, e arquivos pré-existentes,
  dados de gameplay, arquivos `.ha6` e `.pat` nunca são tocados. Veja
  [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md).
- `menu.lua` adiciona uma janela **Sprite Variations** aos cartões do launcher `F1 -> Mod` do UNI2-IM. Ela lista os
  pacotes por personagem (candidatos inválidos mostram o problema), oferece **Usar** por variação, **Usar nenhuma
  (original)** por personagem, **Automático** / **Nenhuma** globais, o botão **Ativar variações de sprites**,
  **Atualizar pacotes** e um botão **Diagnostics** por variação, e grava `Enabled` / `Variation` pela API de
  configuração do host mais arquivos `apply.request` / `rescan.request` / `diagnostics.request`. A DLL nativa
  observa essas requisições no callback de frame (~400 ms), aplica a seleção ao vivo sem reiniciar o jogo e exporta
  diagnósticos para sua pasta `diagnostics/`. As exportações de diagnósticos rodam em uma thread de trabalho em
  segundo plano de baixa prioridade; o callback de frame apenas despacha a requisição e entrega a linha de log e o
  toast finais, então o jogo continua rodando enquanto as imagens são codificadas. O menu Lua apenas apresenta
  `catalog.json` e sinaliza a DLL; validação e materialização continuam no código nativo.
- O Mod de release **não inclui pacotes de variação** por padrão porque os pacotes embutem dados `.cg` de jogo
  reconstruídos (~30–143 MB cada) que não devem ser commitados nem redistribuídos neste repositório. Adicione
  personagens com o fluxo `inbox/` abaixo (seu próprio build local), ou construa um zip do Mod contendo seus
  pacotes.
- `BUILD_INFO.json` registra os arquivos do add-on preparados, os hashes e o layout dos pacotes, e se algum pacote
  foi incluído.

## Adicionando personagens modificados: o fluxo `inbox/`

1. Crie uma variação no editor (**Build package**) ou com a CLI:
   ```bash
   uni2-sprite build --project /path/to/project --out /path/to/packages \
     --id variant --name "Variant" --author "MrWest"
   ```
   O pacote é gravado em `/path/to/packages/<CharacterFolder>/<VariationName>/`.
   Para iniciar um projeto diretamente de uma instalação local do jogo, use `uni2-sprite game import` (ou o MCP
   `game_import_character`); para mover PNGs editáveis entre máquinas, use `bundle export`, verifique com
   `bundle validate` e reimporte com `bundle import`.
   Veja [BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md).
2. Coloque a pasta do pacote, uma pasta contendo pacotes ou um `.zip` dela em `inbox/` na raiz do repositório.
   `inbox/` é ignorada pelo git exceto pelo seu README, então pacotes nunca entram no controle de versão.
3. Compile o Mod (veja abaixo). Cada pacote é validado:
   - **Validação estrutural em Python** (`tools/assemble_mod.py`): formato de manifesto 1 ou 2 / tipo
     `uni2-sprite-variant`, slug e nomes de pasta seguros, `character.id` = `chrNNN`, flags de segurança, alvo de
     asset permitido (somente `data/chrNNN/chrNNN.cg`), caminhos relativos seguros, tamanhos, SHA-256 de assets,
     sprites e paleta, metadados de sprites (`id`/`width`/`height`) contra os limites das imagens do `.cg`, e
     rejeição de arquivos inesperados (por exemplo `.pat`, `.ha6`, scripts ou executáveis). O formato 2 rejeita
     arquivos PNG e campos desconhecidos em sprites.
   - **Validação autoritativa em C++** (`uni2-sprite package validate`) quando a CLI está disponível: re-analisa o
     `.cg`, verifica novamente os metadados dos sprites, o formato da paleta e as restrições de alvo; o formato
     legado 1 também verifica o hash/decode/round-trip de píxeis dos PNGs.
4. Entradas válidas são compiladas para o manifesto formato 2 (`manifest.json`, `sprites/chrNNN.cg` e
   `palette.pal` opcional) e copiadas para `<output>/UNI2-IM/Palettes/<CharacterFolder>/<VariationName>/`.
   Variações existentes são ignoradas a menos que `--overwrite` seja usado, então você pode adicionar
   novos personagens repetidamente sem sobrescrever a preparação anterior.

Para remover um personagem, apague sua pasta de `inbox/` e recompile em um diretório de saída limpo (ou apague a
pasta preparada em `<output>/UNI2-IM/Palettes/`).

## Opção A — alvo CMake `uni2-mod` (montar uma pasta de Mod)

Primeiro compile a DLL do add-on Win32 (MSVC, ou um cross-toolchain MinGW i686) e depois monte o Mod. No Windows o
alvo `uni2-mod` depende automaticamente de `uni2_modsprites_addon`:

```powershell
cmake -S . -B build -A x64 -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target uni2-sprite

cmake -S . -B build-addon -A Win32 -DCMAKE_BUILD_TYPE=Release `
  -DUNI2_SPRITE_BUILD_GUI=OFF -DUNI2_SPRITE_BUILD_TESTS=OFF -DUNI2_SPRITE_ENABLE_LUA=OFF
cmake --build build-addon --config Release --target uni2_modsprites_addon
python tools\verify_addon.py build-addon\dist\Uni2-ModSprites-Addon\Uni2ModSpritesAddon.dll
```

No Linux, compile o mesmo alvo em cross-compile e passe o diretório preparado do add-on ao montador:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target uni2-sprite

cmake -S . -B build-addon -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=/path/to/mingw-i686.cmake \
  -DUNI2_SPRITE_BUILD_GUI=OFF -DUNI2_SPRITE_BUILD_TESTS=OFF -DUNI2_SPRITE_ENABLE_LUA=OFF
cmake --build build-addon --target uni2_modsprites_addon
python3 tools/verify_addon.py build-addon/dist/Uni2-ModSprites-Addon/Uni2ModSpritesAddon.dll

cmake -S . -B build -DUNI2_MOD_ADDON_DIR="$PWD/build-addon/dist/Uni2-ModSprites-Addon"
cmake --build build --target uni2-mod
```

`uni2-mod` executa `tools/assemble_mod.py` e grava:

- `build/mod/Uni2-ModSprites-Addon/` — pasta de saída do Mod
- `build/mod/Uni2-ModSprites-Addon.zip` — zip com os arquivos na raiz (extraia ao lado de `uni2.exe`)

Opções úteis de cache do CMake:

| Opção | Padrão | Significado |
|---|---|---|
| `UNI2_MOD_INBOX` | `<repo>/inbox` | pasta varrida em busca de pacotes/zips |
| `UNI2_MOD_OUTPUT` | `<build>/mod/Uni2-ModSprites-Addon` | pasta de saída do Mod |
| `UNI2_MOD_VARIANTS` | vazio | caminho extra de pacote/raiz/zip passado como `--variants` |
| `UNI2_MOD_ADDON_DIR` | vazio | diretório com `addon.ini`, `menu.lua` e `Uni2ModSpritesAddon.dll` preparados (definido automaticamente no Windows) |
| `UNI2_MOD_OVERWRITE` | `OFF` | substituir variações já presentes na saída do Mod |

Uso direto da CLI:

```bash
# monta a partir de inbox/ mais qualquer raiz de pacotes adicional fora do repositório
python3 tools/assemble_mod.py \
  --inbox inbox \
  --variants "/path/to/packages" \
  --addon-dir build-addon/dist/Uni2-ModSprites-Addon \
  --cli build/uni2-sprite \
  --out dist/Uni2-ModSprites-Addon \
  --zip dist/Uni2-ModSprites-Addon.zip

# opcional: verificar o que foi preparado
./build/uni2-sprite package list --root dist/Uni2-ModSprites-Addon/UNI2-IM --json
```

`--addon-dir` é obrigatório (padrão: `<repo>/build/dist/Uni2-ModSprites-Addon`); a montagem falha se o manifesto,
`menu.lua` ou a DLL do add-on estiverem ausentes ou malformados. `package list --root` espera a pasta de dados do
UNI2-IM (a pasta que contém `Palettes/`), portanto `<out>/UNI2-IM`.

## Opção B — `tools/build_mod.ps1` (build do add-on + montagem no Windows)

Compila o add-on nativo Win32 com MSVC, verifica a DLL e então monta o Mod:

```powershell
# Opcional: compile a CLI primeiro (usada como validador autoritativo de pacotes)
cmake -S . -B build -A x64 -DCMAKE_BUILD_TYPE=Release -DUNI2_SPRITE_BUILD_GUI=OFF -DUNI2_SPRITE_BUILD_TESTS=OFF
cmake --build build --config Release --target uni2-sprite

powershell -ExecutionPolicy Bypass -File tools\build_mod.ps1 `
  -Uni2SpriteCli build\Release\uni2-sprite.exe `
  -OutDir dist\mod\Uni2-ModSprites-Addon `
  -Zip dist\Uni2-ModSprites-Addon-mod.zip `
  -Overwrite
```

O que o script faz:

1. Configura e compila o alvo CMake `uni2_modsprites_addon` para `Win32`/`Release` em `build-addon`, produzindo
   `dist\Uni2-ModSprites-Addon\Uni2ModSpritesAddon.dll`, `addon.ini` e `menu.lua`.
2. Verifica a DLL com `tools/verify_addon.py`: DLL PE32 de 32 bits, exporta exatamente `UNI2_AddonInit` e
   `UNI2_AddonShutdown` (sem decoração), importa apenas `KERNEL32.dll` e `msvcrt.dll`.
3. Chama `tools/assemble_mod.py` com o diretório preparado do add-on, `inbox/`, `-Variants`, `--overwrite` (se
   `-Overwrite`) e o validador da CLI.

Requisitos no Windows: Visual Studio com a carga de trabalho **Desktop development with C++** e ferramentas x86
(Win32), CMake, Python 3. Nenhum código-fonte do UNI2-IM é clonado ou compilado. Passe `-SkipBuild` para reutilizar
arquivos já compilados do add-on em `-BuildDir`.

**Status de verificação.** A lógica nativa é testada por unidade no Linux (`addon_apply_variation`,
`addon_catalog_and_none_selector`, `addon_palette_override`, `addon_diagnostics_export`), o contrato do menu Lua é
exercitado com um stub de host Lua 5.4 (`addon_menu_lua_contract`), o add-on é verificado com um smoke test contra
um layout descartável do UNI2-IM, e é
compilado em cross-compile para Win32 com MinGW i686 com `tools/verify_addon.py` confirmando suas
exportações/importações. A exportação de diagnósticos em segundo plano usa uma thread Win32 (`CreateThread`,
`SetThreadPriority`, `WaitForSingleObject` e seções críticas), verificada na tabela de importações da DLL; o
comportamento sem travamento dentro do jogo permanece **Em investigação**. Como o manifesto híbrido usa
`Entry = menu.lua`, o script Lua carrega antes da DLL nativa
e um erro de sintaxe/execução Lua impediria o carregamento da DLL; `tools/check_repo.py`, a CI e o contrato unitário
validam o script. Uma compilação MSVC e um teste dentro do jogo **não** foram executados no ambiente de
desenvolvimento (Linux, sem Visual Studio); o job `Mod` do GitHub Actions compila o add-on em um runner Windows.
Reporte qualquer falha do workflow como issue com o log da execução.

## Pipeline de release do GitHub Actions

`.github/workflows/release.yml` roda em tags `v*` e em disparo manual:

| Job | Runner | Asset de saída |
|---|---|---|
| `linux-appimage` | ubuntu-22.04 | `Uni2-ModSprites-Addon-<version>-x86_64.AppImage` (editor GTK 3 + CLI + audit + MCP) |
| `windows-exe` | windows-latest | `Uni2-ModSprites-Addon-<version>-windows-x64.zip` (`uni2-sprite-editor.exe`, `uni2-sprite.exe`, `uni2-sprite-audit.exe`, servidores MCP, docs) |
| `mod` | windows-latest | `Uni2-ModSprites-Addon-<version>-mod.zip` (add-on híbrido `UNI2-IM/Addons/Uni2-ModSprites-Addon/` + `UNI2-IM/Palettes` montadas + `BUILD_INFO.json`) |
| `release` | ubuntu-latest | GitHub **pre-release** com os três assets e `SHA256SUMS.txt` (marcada como pré-release, não como latest) |

Para publicar uma release:

```bash
git tag v0.1.0
git push origin v0.1.0
```

Ou execute **Build and Release** manualmente na aba Actions e opcionalmente informe uma tag (por exemplo `v0.1.0`)
no campo `tag`; deixe vazio para apenas gerar os artefatos. As releases publicadas são sempre marcadas como
**pré-release** (não latest) enquanto o projeto estiver em testes. O `ci.yml` compila e testa Linux/Windows em cada push e
pull request, compila o add-on Win32 no Windows e verifica a DLL, e gera o AppImage no Linux.

## Instalando o Mod no jogo

1. Certifique-se de que o próprio UNI2-IM já está instalado na pasta do jogo (onde está `uni2.exe`) e que sua API
   de add-on v7 está disponível. Faça backup de `UNI2-IM/` antes de instalar conteúdo personalizado.
2. Extraia o zip do Mod nesse diretório, mesclando pastas. Ele adiciona
   `UNI2-IM/Addons/Uni2-ModSprites-Addon/` e `UNI2-IM/Palettes/`; não sobrescreve binários do UNI2-IM.
3. Inicie o jogo. O UNI2-IM carrega o add-on automaticamente; a DLL varre `UNI2-IM/Palettes/`, grava
   `catalog.json` ao lado dela e instala o pacote de variação selecionado para cada personagem em
   `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` (além do `UNI2-IM/Mods/data/chrNNN/chrNNN.pal` sintetizado quando o pacote
   declara `palette.pal`). O watcher de arquivos do próprio UNI2-IM então detecta o override.
4. Abra os cartões do launcher `F1 -> Mod` e a janela **Sprite Variations**. Escolha uma variação por personagem
   com **Usar**, limpe uma com **Usar nenhuma (original)**, ou use **Automático** (aplica só quando existe exatamente
   um pacote válido por personagem) / **Nenhuma** (todos originais). **Ativar variações de sprites** liga/desliga o
   add-on, e **Atualizar pacotes** varre `Palettes/` de novo após instalar ou remover um pacote.
5. O menu grava `Enabled` / `Variation` em `Addon.uni2-modsprites-addon` (a tabela de configurações também funciona
   diretamente) e cria `apply.request` / `rescan.request` / `diagnostics.request`; o callback nativo `OnFrame` os
   observa a cada ~400 ms e aplica a mudança ao vivo, sem precisar reiniciar o jogo. Com `Variation` vazio, o
   pacote de um personagem é aplicado automaticamente só quando existe exatamente um pacote válido para aquele
   personagem; para múltiplos pacotes, funcionam seletores como `Vatista/MyVariation`, `Vatista/variant-id` ou um
   nome único de variação, com múltiplos seletores separados por `,`, `;` ou `|`. Se o personagem já estiver
   carregado, recarregue-o ou entre novamente em training/versus para ler o novo `.cg`/`.pal`. O botão
   **Diagnostics** solicita uma exportação em segundo plano em
   `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`; o jogo continua responsivo
   enquanto ela roda, e o log/toast informa início e conclusão.
6. O par `.cg`/`.pal` é carregado quando o personagem é carregado na seleção de personagens. Desmarcar **Ativar
   variações de sprites** ou escolher **Usar nenhuma (original)** / **Nenhuma** faz o add-on remover apenas os
   arquivos de override `.cg`/`.pal` que ele próprio instalou e registrou em `state.json`.
7. Instale apenas pacotes Type B em que você confia: o add-on materializa qualquer `.cg` válido e a paleta
   declarada presentes no pacote.

O add-on não adiciona entradas à lista **Palettes** do jogo. Ele instala o override de sprites `.cg` selecionado e,
quando o pacote traz uma paleta válida, o override `.pal` de batalha sintetizado em `Mods/data/chrNNN/chrNNN.pal`;
paletas `_csel` e `_coloredit` nunca são tocadas. Cada variação válida também tem um botão **Diagnostics** que
solicita uma exportação em segundo plano de uma pasta de diagnósticos em
`UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`.

## Checklist de verificação manual no jogo

Use este checklist após instalar um Mod compilado com seu próprio pacote de variação:

1. Compile ou obtenha o Mod (`Uni2-ModSprites-Addon-<version>-mod.zip` do workflow de release, ou uma saída local
   de `tools/build_mod.ps1` com seu pacote em `inbox/`).
2. Faça backup da pasta do jogo (diretório do `uni2.exe`) e especialmente de `UNI2-IM/`.
3. Extraia o Mod na pasta do jogo, mesclando diretórios. Confirme que
   `UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}` existe, que o pacote existe
   em `UNI2-IM/Palettes/<CharacterFolder>/<VariationName>/`, e que `BUILD_INFO.json` lista ambos.
4. Inicie o jogo. Verifique no log do UNI2-IM a linha de inicialização `Uni2-ModSprites-Addon:` e a mensagem
   `active variations: ...` (ou `ready; no variation packages are active`). Abra `F1 -> Mod -> Sprite Variations`;
   confirme que o pacote aparece e que o botão **Usar** o aplica sem reiniciar o jogo.
5. Confirme que `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` existe e corresponde ao SHA-256 de `sprites/chrNNN.cg` do
   pacote, que `UNI2-IM/Addons/Uni2-ModSprites-Addon/state.json` o registra e (quando o pacote declara
   `palette.pal`) que `UNI2-IM/Mods/data/chrNNN/chrNNN.pal` existe com 133136 bytes e também está registrado.
6. Selecione o personagem no training/versus e verifique se os sprites editados aparecem como esperado (pixels nas
   poses alteradas), transparência fora dos sprites intacta, animação normal e outros personagens não afetados.
7. Use o menu para trocar para outro pacote (ou **Usar nenhuma (original)**) e verifique se o hash do
   `Mods/data/chrNNN/chrNNN.cg` gerenciado muda ou o arquivo é removido sem reiniciar; recarregue o personagem para
   ver a mudança.
8. Desmarque **Ativar variações de sprites** (ou defina `Enabled = false`) e verifique se o
   `Mods/data/chrNNN/chrNNN.cg` gerenciado é removido e o personagem original retorna após recarregá-lo.
9. Teste a atualização de pacotes: adicione ou remova um pacote em `Palettes/`, clique em **Atualizar pacotes** e
   confirme que a lista do menu é atualizada pelo `catalog.json` regenerado.
10. Teste a proteção contra sobrescrita: coloque um `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` (ou `.pal`) não
    relacionado antes de iniciar e verifique se o add-on registra que ele não é gerenciado, ignora o par
    (`skipped == 2`) e o deixa intacto.
11. Teste P1 vs P2: selecione o mesmo personagem para ambos os jogadores e registre o comportamento real (limitação
    esperada: um `.cg` por personagem, o override instalado é compartilhado).
12. Registre resultados e capturas de tela fora do repositório; atualize
    [CHARACTER_COMPATIBILITY.md](CHARACTER_COMPATIBILITY.md) apenas para entradas realmente validadas.
13. Clique em **Diagnostics** para uma variação válida e confirme que o jogo continua responsivo (sem frames
    travados enquanto a exportação roda em segundo plano), que o log do add-on registra início e conclusão, e que
    `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/` contém o `.pal` de diagnóstico,
    gráfico de índices usados, visão geral dos sprites, `masks/`, CSV de contagens, `layout.json`, `manifest.json`
    e `README.txt`. Confirme que `diagnostics.request` é consumido e que um segundo clique durante uma exportação é
    ignorado com um aviso. O botão do menu/caminho de exportação em segundo plano está **Em investigação** até ser
    verificado manualmente no jogo real.

Limitações conhecidas a observar durante o teste:

- Sprites fora do conjunto editado mantêm a arte original.
- Pixels fora dos spans armazenados não podem ser modificados; a arte deve caber nos sprites existentes.
- O add-on aplica um `.cg` (e `.pal` opcional em par) por personagem; P1/P2 não podem usar variações de sprite
  diferentes do mesmo personagem simultaneamente.
- O override de paleta afeta somente a paleta de batalha `Mods/data/chrNNN/chrNNN.pal`; paletas
  `_csel`/`_coloredit` não são alteradas. A captura da paleta no jogo, o botão Diagnostics e a exportação de
  diagnósticos em segundo plano sem bloquear o jogo permanecem em investigação até verificação manual.
- `.ha6` / `.pat` não são tocados; nomes de animação continuam sendo pré-visualizações Shift-JIS.
- As mudanças de seleção são aplicadas ao vivo pelo add-on, mas o arquivo `.cg` é lido quando o personagem é
  carregado; recarregue o personagem (ou entre novamente em training/versus) após trocar se ele já estava carregado.

O comportamento da integração e o status honesto de validação estão em
[PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md).

## Solução de problemas

| Sintoma | Causa / correção |
|---|---|
| aviso `no variation packages found` | `inbox/` está vazio ou só tem o README. Isso é válido para um Mod base; adicione pacotes ou passe `--variants`. |
| `add-on directory not found` / DLL ausente | Compile o add-on Win32 (alvo `uni2_modsprites_addon` ou `tools/build_mod.ps1`) e passe `--addon-dir` / `-DUNI2_MOD_ADDON_DIR`. |
| `asset SHA-256 mismatch` | O pacote foi copiado incompletamente ou modificado após o build. Recompile o pacote com `uni2-sprite build`. |
| `unexpected file in package` | Um pacote formato 2 contém apenas `manifest.json`, `sprites/chrNNN.cg` e `palette.pal` opcional; qualquer `.png` ou arquivo extra é rejeitado. Pacotes legados formato 1 também podem conter os `sprites/*.png` editados listados pelo manifesto. Remova arquivos extras. |
| `asset target must be ...cg` | Apenas overrides de sprites `.cg` são suportados pelo add-on nativo; recompile o pacote Type B sem alvos `.pat`. |
| Erros de `palette` no manifesto / pacote inválido | `manifest.palette.path` deve ser exatamente `palette.pal`, corresponder ao tamanho/SHA-256 declarados e analisar como `.pal`. Recompile o pacote. |
| `variations already staged and skipped` | A pasta de saída já contém a variação. Use `--overwrite` / `-Overwrite` / `-DUNI2_MOD_OVERWRITE=ON`. |
| Add-on não carregado / erro de versão da API | Confirme que o UNI2-IM está instalado e usa a API de add-on v7, e que `UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}` existem. Verifique o log do UNI2-IM; um erro Lua em `menu.lua` também impede o carregamento da DLL nativa porque ele é o script de entrada do add-on. |
| Janela Sprite Variations diz que o catálogo não está disponível | Confirme que `Uni2ModSpritesAddon.dll` carregou (o menu tenta ler `catalog.json` a cada 2 s) e clique em **Atualizar pacotes** para pedir uma nova varredura. |
| Personagem continua original após iniciar ou selecionar | Confirme que há um pacote válido em `UNI2-IM/Palettes/<Character>/<Variation>/`, verifique no menu/`catalog.json` e no log do add-on a variação selecionada/ativa, garanta que nenhum `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` ou `.pal` não gerenciado bloqueou a instalação (`skipped == 2`), e recarregue o personagem após trocar. |
| Personagem renderiza com cores originais após selecionar pacote com paleta | Confirme que o pacote declara um `palette.pal` válido, que `Mods/data/chrNNN/chrNNN.pal` existe com 133136 bytes, que nenhum `.cg`/`.pal` não gerenciado bloqueou o par, e recarregue o personagem. A captura da paleta no jogo está em investigação aqui. |
| Botão Diagnostics não gerou pasta | Confirme que `Uni2ModSpritesAddon.dll` carregou, verifique no log do add-on as linhas de início e conclusão (ou erro) da exportação em segundo plano e a pasta em `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`; `diagnostics.request` é consumido imediatamente e a pasta aparece quando a thread termina (alguns segundos para pacotes grandes). |
| A exportação de diagnósticos diz que já está em execução | Só uma exportação roda por vez; aguarde o toast/linha de log de conclusão antes de clicar em **Diagnostics** novamente. |
