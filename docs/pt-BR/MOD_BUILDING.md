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
        menu.lua                  janela de status/diagnósticos (UI Lua do UNI2-IM)
        Uni2ModSpritesAddon.dll   add-on nativo: catálogo, paletas geradas, hooks e ponte .cg
    Packs/
      ModSprites/
        <CharacterFolder>/<VariationName>/
          manifest.json           pacote de variação Type B (manifesto formato 2; formato 1 legado legível)
          sprites/<chrNNN>.cg     arquivo de sprites reconstruído completo
          palette.pal             paleta opcional enviada com a variação
    Palettes/
      <CharacterFolder>/<VariationName>.pal   paleta selecionável gerada para cada variação válida
  BUILD_INFO.json             o que foi montado, hashes do add-on/pacotes, paletas geradas, avisos
  LICENSE, THIRD_PARTY_NOTICES.md
```

- O Mod distribui um **add-on híbrido do UNI2-IM** (`Id = uni2-modsprites-addon`, `Entry = menu.lua`,
  `Native = Uni2ModSpritesAddon.dll`) compilado contra a API de add-on v7 e a API de UI Lua do UNI2-IM. Ele nunca
  aplica patch em binários do UNI2-IM: o próprio `AddonManager` do UNI2-IM carrega o script de menu e a DLL na
  inicialização.
- O add-on varre `UNI2-IM/Packs/ModSprites/<CharacterFolder>/<VariationName>/` em busca de pacotes Type B válidos,
  grava o catálogo e o status de diagnósticos em `catalog.json` / `status.json` e gera uma paleta selecionável
  `<VariationName>.pal` em `UNI2-IM/Palettes/<CharacterFolder>/` para cada pacote válido. A linha de cor vem do
  `palette.pal` do pacote quando presente (analisado com `pal::parseFile`); caso contrário, vem da paleta embutida do
  `.cg` no offset `0x14` com o índice 0 normalizado para a cor stock `(0,140,74,255)` e alpha forçado opaco. O arquivo
  gerado é uma paleta contada de 1176 bytes do UNI2-IM (cabeçalho `{0x0000ffff,1,0,1}`, uma linha de 1024 bytes,
  trailer `UNI2IMPL`) cujo nome no trailer é a pasta da variação, para que a lista de paletas do UNI2-IM possa
  selecioná-la.
- Paletas geradas são estritamente locais e nunca sobrescrevem arquivos não relacionados. Um arquivo existente com
  bytes idênticos é adotado como atual; uma paleta gerenciada anterior cujos bytes ainda coincidem com `state.json` é
  atualizada; qualquer outro `.pal` existente ou modificado bloqueia aquele pacote (`paletteBlocked`), preserva o
  arquivo e é reportado em `catalog.json`, `status.json` e no menu. Quando desativado, o add-on remove apenas paletas
  geradas e overrides `.cg` gerenciados que possuem, verificados por hash.
- Escolher a `<VariationName>.pal` gerada no próprio menu de paletas do jogo faz o add-on instalar o
  `sprites/chrNNN.cg` do pacote correspondente em `UNI2-IM/Mods/data/chrNNN/chrNNN.cg`, onde a camada de overrides de
  arquivos já existente do UNI2-IM o carrega. A seleção é capturada localmente por hooks em `PaletteChoice::Apply`,
  `RememberFor` e `ForgetFor` (com fallback de polling de INI/worn) e somente a variação correspondente é ativada. Uma
  paleta stock/estrangeira ou uma seleção vazia remove o override `.cg` gerenciado; instalar um pacote sozinho nunca
  ativa automaticamente um `.cg` de sprite. A configuração legada `Variation` é ignorada; um `variationSelector`
  explícito em `ApplyOptions` permanece apenas para ferramentas/testes.
- **Segurança online e de lobby:** durante o jogo online somente o lado local (0 ou 1) pode ativar um `.cg` de
  variação; espectando ou com lado local desconhecido nada é ativado e não há fallback de INI online. Hooks também
  impedem que as paletas geradas sejam compartilhadas em pacotes de paleta (supressão em `BuildLocal`) ou publicações
  de avatar de lobby (supressão em `PublishDetour`). Paletas e sprites gerados permanecem locais: jogadores sem o
  add-on ou sem aquela variação continuam vendo paletas e sprites originais.
- `menu.lua` adiciona uma janela **Sprite Variations — Status** aos cartões do lançador `F1 -> Mod` do UNI2-IM. É uma
  visão de status/diagnósticos, não um seletor: lista pacotes por personagem (candidatos inválidos mostram seu
  problema, formato e colunas de paleta incluindo estado gerada/pronta/bloqueada), variações ativas, seleção local de
  paleta, status e contadores dos hooks da ponte, o último relatório de aplicação e colisões de paletas. Os controles
  são o toggle **Enable local sprite variations**, **Refresh packages** e um botão **Diagnostics** por variação. Grava
  `Enabled`, `apply.request`, `rescan.request` e `diagnostics.request` (`Character/id|lang`) e traz textos em inglês,
  pt-BR e espanhol. Exportações de diagnósticos rodam em uma thread de trabalho em segundo plano de baixa prioridade; o
  callback de frame apenas despacha a requisição e entrega a linha de log e o toast finalizados, então o jogo continua
  rodando enquanto as imagens são codificadas. Seleção, validação, geração de paletas e materialização de `.cg`
  permanecem no código nativo.
- O Mod de release **não envia pacotes de variação** por padrão porque pacotes embutem dados `.cg` reconstruídos do
  jogo (~30–143 MB cada) que não devem ser commitados nem redistribuídos neste repositório. Adicione personagens com o
  fluxo de `inbox/` abaixo (sua compilação local), ou monte um zip de Mod contendo seus pacotes.
- `BUILD_INFO.json` registra os arquivos do add-on preparados, hashes dos pacotes, alvos/hashes das paletas geradas e
  o layout, e se algum pacote foi incluído.

## Adicionando personagens modificados: o fluxo de `inbox/`

1. Crie uma variação no editor (**Build package**) ou com a CLI:
   ```bash
   uni2-sprite build --project /path/to/project --out /path/to/packages \
     --id variant --name "Variant" --author "MrWest"
   ```
   O pacote é gravado em `/path/to/packages/<CharacterFolder>/<VariationName>/`.
   Para iniciar um projeto diretamente de uma instalação local do jogo, use `uni2-sprite game import` (ou MCP
   `game_import_character`); para mover PNGs editáveis entre máquinas, use `bundle export`, verifique com
   `bundle validate` e reimporte com `bundle import`.
   Veja [BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md).
2. Coloque a pasta do pacote, uma pasta contendo pacotes ou um `.zip` dela em `inbox/` na raiz do repositório.
   `inbox/` é ignorado pelo git exceto pelo README, então pacotes nunca entram no controle de versão.
3. Compile o Mod (veja abaixo). Cada pacote é validado:
   - **Validação estrutural em Python** (`tools/assemble_mod.py`): manifesto formato 1 ou 2 / tipo
     `uni2-sprite-variant`, slug e nomes de pasta seguros, `character.id` = `chrNNN`, flags de segurança, alvo de
     asset permitido (somente `data/chrNNN/chrNNN.cg`), caminhos relativos seguros, tamanhos, SHA-256 dos assets,
     sprites e paleta, metadados de sprite (`id`/`width`/`height`) contra os limites de imagem do `.cg`, análise de
     paleta e rejeição de arquivos inesperados (por exemplo `.pat`, `.ha6`, scripts ou executáveis). Formato 2 rejeita
     arquivos PNG e campos de sprite desconhecidos.
   - **Validação autoritativa em C++** (`uni2-sprite package validate`) quando a CLI está disponível: reanalisa o
     `.cg`, revalida metadados de sprite, forma de paleta e restrições de alvo; formato 1 legado também verifica o
     hash/decode/round-trip de pixels do PNG.
4. Entradas válidas são compiladas para manifesto formato 2 (`manifest.json`, `sprites/chrNNN.cg` e `palette.pal`
   opcional) e copiadas para `<output>/UNI2-IM/Packs/ModSprites/<CharacterFolder>/<VariationName>/`.
   O montador também grava a paleta selecionável gerada em
   `<output>/UNI2-IM/Palettes/<CharacterFolder>/<VariationName>.pal` usando o mesmo formato de bytes do add-on nativo.
   Variações existentes são ignoradas a menos que `--overwrite` seja usado; um `.pal` existente não relacionado nunca é
   sobrescrito (bytes idênticos são mantidos como atuais, e somente uma paleta gerada anteriormente é atualizada com
   `--overwrite`). Destinos duplicados sem diferença de maiúsculas/minúsculas e qualquer `.png` em
   `UNI2-IM/Packs/ModSprites` ou `UNI2-IM/Palettes` abortam a montagem.

Para remover um personagem, apague sua pasta de `inbox/` e remonte em um diretório de saída limpo (ou apague a pasta
preparada em `<output>/UNI2-IM/Packs/ModSprites/` e sua `<VariationName>.pal` gerada).

Atualizando do layout antigo: mova cada pasta antiga `UNI2-IM/Palettes/<CharacterFolder>/<VariationName>/` para
`UNI2-IM/Packs/ModSprites/<CharacterFolder>/<VariationName>/`. O add-on migra automaticamente o `state.json` formato 1,
removendo overrides legados gerenciados `Mods/data/chrNNN/chrNNN.cg` e `.pal` verificados por hash, e depois gera as
paletas selecionáveis para os pacotes migrados.

## Opção A — alvo CMake `uni2-mod` (montar uma pasta de Mod)

Primeiro compile a DLL do add-on Win32 (MSVC ou toolchain cruzada MinGW i686), depois monte o Mod. No Windows o alvo
`uni2-mod` depende automaticamente de `uni2_modsprites_addon`:

```powershell
cmake -S . -B build -A x64 -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target uni2-sprite

cmake -S . -B build-addon -A Win32 -DCMAKE_BUILD_TYPE=Release `
  -DUNI2_SPRITE_BUILD_GUI=OFF -DUNI2_SPRITE_BUILD_TESTS=OFF -DUNI2_SPRITE_ENABLE_LUA=OFF
cmake --build build-addon --config Release --target uni2_modsprites_addon
python tools\verify_addon.py build-addon\dist\Uni2-ModSprites-Addon\Uni2ModSpritesAddon.dll
```

No Linux, compile cruzado o mesmo alvo e passe a pasta preparada do add-on ao montador:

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
- `build/mod/Uni2-ModSprites-Addon.zip` — zip com arquivos na raiz (extraia ao lado de `uni2.exe`)

Opções úteis de cache do CMake:

| Opção | Padrão | Significado |
|---|---|---|
| `UNI2_MOD_INBOX` | `<repo>/inbox` | pasta varrida em busca de pacotes/zips |
| `UNI2_MOD_OUTPUT` | `<build>/mod/Uni2-ModSprites-Addon` | pasta de saída do Mod |
| `UNI2_MOD_VARIANTS` | vazio | caminho extra de pacote/raiz/zip passado como `--variants` |
| `UNI2_MOD_ADDON_DIR` | vazio | diretório com `addon.ini`, `menu.lua` e `Uni2ModSpritesAddon.dll` preparados (definido automaticamente no Windows) |
| `UNI2_MOD_OVERWRITE` | `OFF` | substitui variações já presentes na saída do Mod e atualiza paletas geradas |

Uso direto da CLI:

```bash
# monta a partir de inbox/ mais qualquer raiz extra de pacotes fora do repositório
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

`--addon-dir` é obrigatório (padrão: `<repo>/build/dist/Uni2-ModSprites-Addon`); a montagem falha se o manifesto do
add-on, `menu.lua` ou a DLL estiverem ausentes ou malformados. `package list --root` espera a pasta de dados do
UNI2-IM (a pasta que contém `Packs/ModSprites/`), daí `<out>/UNI2-IM`.

## Opção B — `tools/build_mod.ps1` (compilação do add-on Windows + montagem)

Compila o add-on nativo Win32 com MSVC, verifica a DLL e depois monta o Mod:

```powershell
# Opcional: compilar a CLI primeiro (usada como validador autoritativo de pacotes)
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
2. Verifica a DLL com `tools/verify_addon.py`: DLL PE32 32-bit, exporta exatamente `UNI2_AddonInit` e
   `UNI2_AddonShutdown` (sem decoração), importa apenas `KERNEL32.dll` e `msvcrt.dll`.
3. Chama `tools/assemble_mod.py` com a pasta preparada do add-on, `inbox/`, `-Variants`, `--overwrite` (se
   `-Overwrite`) e o validador da CLI.

Requisitos no Windows: Visual Studio com a carga de trabalho **Desktop development with C++** e ferramentas x86 (Win32),
CMake, Python 3. Nenhuma árvore de código do UNI2-IM é clonada ou compilada. Passe `-SkipBuild` para reutilizar os
arquivos já compilados do add-on em `-BuildDir`.

**Status de verificação.** A lógica nativa é testada por testes unitários no Linux (`addon_apply_variation`,
`addon_catalog_and_none_selector`, `addon_palette_override`, `addon_palette_collisions_and_adoption`,
`addon_legacy_state_migration_and_cleanup`, `addon_diagnostics_export`), o contrato do menu Lua é exercitado com um stub
de host Lua 5.4 (`addon_menu_lua_contract`), o add-on é checado com um teste de fumaça contra um layout descartável do
UNI2-IM, e é compilado cruzado para Win32 com MinGW i686 com `tools/verify_addon.py` confirmando exports/imports. Como
o manifesto híbrido usa `Entry = menu.lua`, o script Lua carrega antes da DLL nativa e um erro de sintaxe/execução Lua
impediria a DLL de carregar; `tools/check_repo.py`, o CI e o contrato unitário validam o script. Os hooks inline no jogo
(`PaletteChoice::Apply`, `RememberFor`, `ForgetFor`, `BuildLocal`, `Publish` do lobby) são verificados estaticamente
contra o binário instalado do UNI2-IM e exercitados apenas por seams de teste unitário; seleção ao vivo no jogo,
wear/limpar, supressão online e comportamento de lobby ainda exigem teste manual no jogo real. Uma compilação MSVC e um
teste no jogo **não** foram executados no ambiente de desenvolvimento (Linux, sem Visual Studio); o job `Mod` do GitHub
Actions compila o add-on em um runner Windows. Reporte qualquer falha de workflow como issue com o log da execução.

## Pipeline de release do GitHub Actions

`.github/workflows/release.yml` roda em tags `v*` e em dispatch manual:

| Job | Runner | Asset de saída |
|---|---|---|
| `linux-appimage` | ubuntu-22.04 | `Uni2-ModSprites-Addon-<version>-x86_64.AppImage` (editor GTK 3 + CLI + audit + MCP) |
| `windows-exe` | windows-latest | `Uni2-ModSprites-Addon-<version>-windows-x64.zip` (`uni2-sprite-editor.exe`, `uni2-sprite.exe`, `uni2-sprite-audit.exe`, servidores MCP, docs) |
| `mod` | windows-latest | `Uni2-ModSprites-Addon-<version>-mod.zip` (add-on híbrido `UNI2-IM/Addons/Uni2-ModSprites-Addon/` + `UNI2-IM/Packs/ModSprites` montado + `UNI2-IM/Palettes` gerado + `BUILD_INFO.json`) |
| `release` | ubuntu-latest | **pré-release** do GitHub com os três assets e `SHA256SUMS.txt` (marcada como pré-release, não latest) |

Para publicar um release:

```bash
git tag v0.2.0
git push origin v0.2.0
```

Ou rode **Build and Release** manualmente na aba Actions e opcionalmente informe uma tag (por exemplo `v0.2.0`) no
input `tag`; deixe vazio para apenas gerar artefatos. Releases publicados são sempre marcados como **pré-release** (não
latest) enquanto o projeto está em teste. `ci.yml` compila e testa Linux/Windows em cada push e pull request, compila o
add-on Win32 no Windows e verifica a DLL, e compila o AppImage no Linux.

## Instalando o Mod no jogo

1. Certifique-se de que o UNI2-IM já está instalado na pasta do jogo (onde está `uni2.exe`) e que sua API de add-on v7
   está disponível. Faça backup de `UNI2-IM/` antes de instalar conteúdo customizado.
2. Extraia o zip do Mod nesse diretório, mesclando pastas. Ele adiciona
   `UNI2-IM/Addons/Uni2-ModSprites-Addon/`, `UNI2-IM/Packs/ModSprites/` e paletas geradas em
   `UNI2-IM/Palettes/`; não sobrescreve binários do UNI2-IM nem arquivos `.pal` não relacionados.
3. Inicie o jogo. O UNI2-IM carrega o add-on automaticamente; a DLL varre `UNI2-IM/Packs/ModSprites/`, grava
   `catalog.json` e `status.json` ao lado dela, gera/atualiza uma `<VariationName>.pal` por pacote válido em
   `UNI2-IM/Palettes/<CharacterFolder>/` (nunca tocando paletas não relacionadas) e instala o override `.cg` somente
   após uma seleção local de paleta coincidir com uma variação. O próprio observador de arquivos do UNI2-IM então capta
   o override.
4. Abra o menu de paletas do jogo e escolha a paleta gerada `<VariationName>.pal` para o personagem. Os hooks do
   add-on registram a escolha local de paleta e materializam `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` para a variação
   correspondente; escolher uma paleta stock/estrangeira ou limpar a paleta remove o override `.cg` gerenciado. Sem
   seleção, nenhum override de sprite fica ativo.
5. Abra os cartões do lançador `F1 -> Mod` e a janela **Sprite Variations — Status** para inspecionar pacotes,
   variações ativas, paletas geradas, colisões de paletas, a seleção local atual de paleta, o status/contadores dos
   hooks da ponte e o último relatório de aplicação. **Enable local sprite variations** liga/desliga o add-on
   (desativar remove overrides `.cg` gerenciados e paletas geradas), **Refresh packages** revarre
   `Packs/ModSprites/`, e o botão **Diagnostics** por variação solicita uma exportação em segundo plano em
   `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`. Mudanças de seleção e requisições são
   aplicadas ao vivo sem reiniciar o jogo (intervalo de polling de cerca de 400 ms).
6. Se o personagem já estiver carregado, recarregue-o ou entre novamente em training/versus para que o novo `.cg` seja
   lido.
7. Instale somente pacotes Type B em que você confia: o add-on materializa o `.cg` válido e a paleta gerada contidos
   no pacote. Paletas geradas e overrides `.cg` ficam locais desta instalação; jogadores online sem o add-on ou sem a
   variação veem paletas e sprites stock.

## Checklist de verificação manual no jogo

Use este checklist após instalar um Mod montado com seu próprio pacote de variação:

1. Compile ou obtenha o Mod (`Uni2-ModSprites-Addon-<version>-mod.zip` do workflow de release, ou uma saída local de
   `tools/build_mod.ps1` com seu pacote em `inbox/`).
2. Faça backup da pasta do jogo (diretório de `uni2.exe`) e especialmente de `UNI2-IM/`.
3. Extraia o Mod na pasta do jogo, mesclando diretórios. Confirme que
   `UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}` existe, que o pacote existe em
   `UNI2-IM/Packs/ModSprites/<CharacterFolder>/<VariationName>/`, que a paleta selecionável
   `UNI2-IM/Palettes/<CharacterFolder>/<VariationName>.pal` existe (1176 bytes, nome no trailer = variação), e que
   `BUILD_INFO.json` os lista.
4. Inicie o jogo. Verifique o log do UNI2-IM para a linha de inicialização `Uni2-ModSprites-Addon:`, paletas geradas e
   status dos hooks. Abra `F1 -> Mod -> Sprite Variations — Status`; confirme que o pacote aparece com seu formato de
   manifesto, origem/alvo de paleta e estado gerado, e que os hooks da ponte mostram `ok`.
5. Selecione a `<VariationName>.pal` gerada no menu de paletas do jogo para aquele personagem. Confirme que
   `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` aparece e coincide com o SHA-256 do `sprites/chrNNN.cg` do pacote, que
   `state.json` (formato 2) registra o `.cg` em `files` e a paleta gerada em `palettes`, e que a janela de status mostra
   a seleção e a variação ativa. Nenhum override `Mods/data/chrNNN/chrNNN.pal` deve ser criado pela versão atual; apenas
   a paleta gerada em `Palettes/`.
6. Selecione aquele personagem em training/versus e verifique se os sprites editados renderizam como pretendido
   (pixels nas poses que você alterou), se a transparência fora dos sprites está intacta, se a reprodução de animação é
   normal e se outros personagens não são afetados.
7. Troque para outra `<VariationName>.pal` gerada (ou uma paleta stock/estrangeira) e verifique se o hash do
   `Mods/data/chrNNN/chrNNN.cg` gerenciado muda ou o arquivo é removido sem reiniciar; recarregue o personagem para
   ver. Verifique também se os caminhos "remember/forget" de paleta funcionam (por exemplo salvar/carregar um slot de
   paleta no menu de paletas, tirar a paleta e conferir os contadores no menu/status).
8. Desmarque **Enable local sprite variations** (ou defina `Enabled = false`) e verifique se o
   `Mods/data/chrNNN/chrNNN.cg` gerenciado e as paletas geradas são removidos e se o personagem stock retorna após
   recarregá-lo.
9. Teste atualização de pacotes: adicione ou remova um pacote em `Packs/ModSprites/`, pressione **Refresh packages** e
   confirme que a lista do menu e as paletas geradas atualizam a partir do `catalog.json`/`state.json` regenerados.
10. Teste proteção contra sobrescrita: coloque um `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` não relacionado antes de iniciar
    e verifique se o add-on registra que ele não é gerenciado, pula o `.cg` e o deixa intacto. Coloque um
    `UNI2-IM/Palettes/<Character>/<VariationName>.pal` não relacionado e verifique se o pacote é marcado como paleta
    bloqueada e o arquivo é preservado; confira se a colisão aparece no menu.
11. Teste P1 vs P2 e segurança online: em versus local selecione o mesmo personagem para os dois jogadores e anote o
    comportamento real do `.cg` compartilhado. Em jogo online/lobby, verifique se somente o lado local (0/1) ativa uma
    variação, se espectar não ativa nada, se paletas geradas são suprimidas de publicações compartilhadas de
    paleta/lobby, e se um jogador sem o add-on/variação vê paletas e sprites stock. Tudo isso fica **Em investigação**
    até ser verificado manualmente no jogo real.
12. Registre resultados e capturas de tela fora do repositório; atualize
    [CHARACTER_COMPATIBILITY.md](CHARACTER_COMPATIBILITY.md) apenas para entradas realmente validadas.
13. Pressione **Diagnostics** para uma variação válida e confirme que o jogo continua responsivo (sem quadros congelados
    enquanto a exportação roda em segundo plano), que o log do add-on reporta início e conclusão, e que
    `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/` contém o `.pal` de diagnóstico, o
    gráfico de índices usados, a visão geral de sprites, `masks/`, o CSV de contagem de índices, `layout.json`,
    `manifest.json` e `README.txt`. Confirme que `diagnostics.request` é consumido e que um segundo clique durante uma
    exportação é ignorado com um aviso. O botão do menu e o caminho de exportação em segundo plano ficam **Em
    investigação** até serem verificados manualmente no jogo real.

Limitações conhecidas a conferir durante os testes:

- Sprites fora do conjunto editado mantêm a arte stock.
- Pixels fora dos spans armazenados não podem ser modificados; a arte precisa caber nos sprites existentes.
- O add-on aplica um `.cg` por personagem; P1/P2 não podem usar variações de sprite diferentes do mesmo personagem
  simultaneamente.
- Arquivos de paleta gerados descrevem a linha de cor da variação e conduzem a seleção local; nunca modificam
  `chrNNN.pal` stock, paletas `_csel`/`_coloredit` nem outros personagens. Seleção/captura de paleta no jogo, os hooks
  de supressão online, o botão Diagnostics e a exportação em segundo plano não bloqueante permanecem em investigação
  até serem verificados manualmente.
- `.ha6` / `.pat` não são tocados; nomes de animação permanecem prévias Shift-JIS.
- Mudanças de seleção são aplicadas ao vivo pelo add-on, mas o arquivo `.cg` é lido quando o personagem é carregado;
  recarregue o personagem (ou entre novamente em training/versus) após trocar se ele já estiver carregado.

O comportamento de integração e o status honesto de validação estão em [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md).

## Solução de problemas

| Sintoma | Causa / correção |
|---|---|
| aviso `no variation packages found` | `inbox/` está vazio ou só tem README. Isso é válido para um Mod base; adicione pacotes ou passe `--variants`. |
| `add-on directory not found` / DLL ausente | Compile o add-on Win32 (alvo `uni2_modsprites_addon` ou `tools/build_mod.ps1`) e passe `--addon-dir` / `-DUNI2_MOD_ADDON_DIR`. |
| `asset SHA-256 mismatch` | O pacote foi copiado incompleto ou modificado após a compilação. Remonte o pacote com `uni2-sprite build`. |
| `unexpected file in package` | Um pacote formato 2 contém apenas `manifest.json`, `sprites/chrNNN.cg` e `palette.pal` opcional; qualquer `.png` ou arquivo extra é rejeitado. Pacotes legados formato 1 também podem conter os arquivos `sprites/*.png` editados listados pelo manifesto. Remova arquivos extras. |
| `asset target must be ...cg` | Somente alvos de asset `.cg` são suportados pelo add-on nativo; remonte o pacote Type B sem alvos `.pat`. |
| erros de `palette` no manifesto / pacote inválido | `manifest.palette.path` deve ser exatamente `palette.pal`, coincidir com o tamanho/SHA-256 declarados e ser analisável como `.pal`. Remonte o pacote. |
| `refusing to overwrite unrelated palette` | A saída já tem um `.pal` em `Palettes/<Character>/<Variation>.pal` que não é idêntico em bytes nem uma paleta gerada anteriormente que você está atualizando com `--overwrite`. Mova/remova-o ou renomeie a variação. |
| `refusing PNG output under UNI2-IM/...` | Há um `.png` em `Packs/ModSprites` ou `Palettes` fora de uma variação sendo substituída com `--overwrite`. Remova-o ou remonte com `--overwrite`. |
| `variations already staged and skipped` | A pasta de saída já contém a variação. Use `--overwrite` / `-Overwrite` / `-DUNI2_MOD_OVERWRITE=ON`. |
| Add-on não carregado / erro de versão da API | Confirme que o UNI2-IM está instalado e usa API de add-on v7, e que `UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}` existem. Verifique o log do UNI2-IM; um erro Lua em `menu.lua` também impede o carregamento da DLL nativa porque ele é o script de entrada do add-on. |
| A janela de status diz que o catálogo está indisponível | Confirme que `Uni2ModSpritesAddon.dll` carregou (o menu tenta `catalog.json` a cada 2 s) e pressione **Refresh packages** para solicitar nova varredura. |
| A janela de status diz que o formato do catálogo está desatualizado | `menu.lua` só aceita catálogo formato 2. Atualize `Uni2ModSpritesAddon.dll` e `menu.lua` juntos e pressione **Refresh packages**. |
| O personagem continua stock após selecionar a paleta gerada | Confirme que há um pacote válido em `UNI2-IM/Packs/ModSprites/<Character>/<Variation>/` com sua `.pal` gerada em `UNI2-IM/Palettes/<Character>/`, verifique `status.json`/`catalog.json` e o log do add-on para hooks, seleção local e variação ativa, garanta que nenhum `Mods/data/chrNNN/chrNNN.cg` não gerenciado bloqueou a instalação, e recarregue o personagem após trocar. Online somente o lado local (0/1) ativa; espectando/lado desconhecido fica stock. |
| O pacote mostra `palette blocked` | Um `Palettes/<Character>/<Variation>.pal` existente não relacionado ou modificado está no caminho. O add-on o preserva e se recusa a emparelhar o `.cg`. Remova/mova a paleta (ou remonte-a) e pressione **Refresh packages**. |
| Um hook da ponte mostra `unavailable` na janela de status | O binário instalado do UNI2-IM não coincidiu com a assinatura esperada do hook. A seleção cai para polling de estado/INI; a supressão online de paletas pode ficar incompleta. Verifique o log do add-on para o nome do hook e reporte a versão do UNI2-IM. |
| O personagem renderiza com cores stock após selecionar uma paleta de variação | Confirme que a paleta gerada é a selecionada no menu de paletas do jogo e que a janela de status mostra essa seleção e a variação ativa; verifique se a linha de cor do pacote veio de `palette.pal` ou da paleta embutida do `.cg` como pretendido. Recarregue o personagem se ele já estava carregado. A captura de paleta no jogo está em investigação aqui. |
| O botão Diagnostics não produziu pasta | Confirme que `Uni2ModSpritesAddon.dll` carregou, verifique o log do add-on para as linhas de início e conclusão (ou erro) da exportação em segundo plano, e confira a pasta em `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`; `diagnostics.request` é consumido imediatamente e a pasta aparece quando a thread termina (vários segundos para pacotes grandes). |
| A exportação de diagnósticos diz que já está em execução | Só uma exportação roda por vez; aguarde o toast/linha de log de conclusão antes de pressionar **Diagnostics** novamente. |
