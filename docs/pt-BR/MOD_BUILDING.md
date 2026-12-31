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
        Uni2ModSpritesAddon.dll   add-on nativo: thread de trabalho, catálogo, paletas geradas, shadow owners de batalha
    Packs/
      ModSprites/
        <CharacterFolder>/<VariationName>/
          manifest.json           pacote de variação Type B (manifesto formato 2; formato legado 1 legível)
          sprites/<chrNNN>.cg     arquivo de sprites de batalha reconstruído completo
          sprites/csel_chrNNN.cg  arquivo derivado opcional de seleção de personagem (validado, não materializado)
          sprites/ava_chrNNN.cg   arquivo derivado opcional de avatar de rede (validado, não materializado)
          palette.pal             paleta opcional enviada com a variação
    Palettes/
      <CharacterFolder>/<VariationName>.pal   paleta selecionável gerada para cada variação válida
  BUILD_INFO.json             o que foi montado, hashes do add-on/pacote, paletas geradas, avisos
  LICENSE, THIRD_PARTY_NOTICES.md
```

- O Mod distribui um **add-on híbrido do UNI2-IM** (`Id = uni2-modsprites-addon`, `Entry = menu.lua`,
  `Native = Uni2ModSpritesAddon.dll`) compilado contra a API de add-on v7 do UNI2-IM e sua API de UI Lua. Ele nunca
  aplica patch em binários do UNI2-IM: o próprio `AddonManager` do UNI2-IM carrega o script de menu e a DLL na
  inicialização.
- O add-on varre `UNI2-IM/Packs/ModSprites/<CharacterFolder>/<VariationName>/` em busca de pacotes Type B válidos,
  grava o catálogo e os diagnósticos de status em `catalog.json` / `status.json`, e gera uma paleta selecionável
  `<VariationName>.pal` em `UNI2-IM/Palettes/<CharacterFolder>/` para cada pacote válido. A linha de paleta vem do
  `palette.pal` do pacote quando presente (analisado com `pal::parseFile`); caso contrário, vem da paleta embutida do
  `.cg` no offset `0x14` com o índice 0 normalizado para a cor stock `(0,140,74,255)` e alpha forçado opaco. O arquivo
  gerado é uma paleta contada de 1176 bytes do UNI2-IM (cabeçalho `{0x0000ffff,1,0,1}`, uma linha de 1024 bytes,
  trailer `UNI2IMPL`) cujo nome no trailer é a pasta da variação, para que a lista de paletas do UNI2-IM possa
  selecioná-la.
- Paletas geradas são estritamente locais e nunca sobrescrevem arquivos não relacionados. Um arquivo existente com
  bytes idênticos é adotado como atual; uma paleta gerenciada anterior cujos bytes ainda coincidem com `state.json` é
  atualizada; qualquer outro `.pal` existente ou modificado bloqueia aquele pacote (`paletteBlocked`), preserva o
  arquivo e é reportado em `catalog.json`, `status.json` e no menu. Quando desativado, o add-on remove apenas
  paletas geradas que possui e que são verificadas por hash, e limpa overrides legados gerenciados em `Mods/`
  registrados em `state.json`.
- Escolher a `<VariationName>.pal` gerada no próprio menu de paletas do jogo ativa a variação correspondente
  para aquele lado. Nada é copiado para `UNI2-IM/Mods/`: a troca dos sprites de batalha acontece inteiramente em
  memória. O add-on pré-carrega e verifica com SHA-256 o `sprites/chrNNN.cg` do pacote em sua thread de trabalho e,
  em batalha, seu hook no wrapper de palette-owner do jogo (RVA `0xbf1b0`) substitui um **shadow palette owner**
  construído a partir do `.cg` do pacote com o próprio loader (`0xa90d0`) e inicializador (`0xa9aa0`) do jogo
  somente para o lado cuja paleta gerada está ativa. Seleção, seleção de personagem, lobby e prévias do seletor
  sempre renderizam os sprites originais. A seleção é capturada localmente por hooks em
  `PaletteChoice::Apply`, `RememberFor`, `ForgetFor` e `ColourSlotMemory::Remember` (com fallback de polling de
  INI/worn) e somente a variação correspondente é ativada. Uma paleta stock/estrangeira ou uma seleção vazia a
  desativa; instalar um pacote sozinho nunca ativa automaticamente uma variação. A configuração legada do seletor
  `Variation` é ignorada; um `variationSelector` explícito em `ApplyOptions` permanece apenas para ferramentas/testes.
- **Por lado P1/P2:** os shadow owners são resolvidos por slot de personagem do jogador e por palette owner, então
  P1 e P2 podem usar variações diferentes do mesmo personagem na mesma batalha (ou um stock e uma variação).
- **Segurança online e de lobby:** durante o jogo online somente o lado local (0 ou 1) pode ativar uma variação;
  espectando ou com lado local desconhecido nada é ativado e não há fallback de INI online. Hooks também impedem
  que as paletas geradas sejam compartilhadas em pacotes de paleta (supressão em `BuildLocal`) ou publicações de
  avatar de lobby (supressão em `PublishDetour`). Paletas e sprites gerados permanecem locais: jogadores sem o
  add-on ou sem aquela variação continuam vendo paletas e sprites originais.
- `menu.lua` adiciona uma janela **Sprite Variations — Status** aos cartões do lançador `F1 -> Mod` do UNI2-IM. É uma
  visão de status/diagnósticos, não um seletor: lista pacotes por personagem (candidatos inválidos mostram seu
  problema, formato e colunas de paleta incluindo estado gerada/pronta/bloqueada), variações ativas em batalha,
  seleção local de paleta, status dos hooks da ponte (incluindo `battleOwner`) e contadores, contadores de batalha
  (`calls`/`swapped`/`unmatched`) com estado de pré-carga/shadow-owner por variante, o último relatório de aplicação e
  colisões de paletas. Os controles são o toggle **Enable local sprite variations**, **Refresh packages** e um botão
  **Diagnostics** por variação. Grava `Enabled`, `apply.request`, `rescan.request` e `diagnostics.request`
  (`Character/id|lang`), e traz textos em inglês, pt-BR e espanhol. Varredura, validação, geração de paletas, polling
  de INI, verificações de pré-carga/SHA-256 e exportações de diagnósticos rodam fora da thread do jogo (um único
  worker em segundo plano mais uma thread de diagnósticos de baixa prioridade); o callback de frame apenas publica
  um snapshot leve, drena resultados e pré-cria shadow owners um por frame durante a cena 15, então o jogo continua
  rodando enquanto arquivos são hasheados ou imagens são codificadas.
- O Mod de release **não envia pacotes de variação** por padrão porque pacotes embutem dados `.cg` reconstruídos do
  jogo (~30–143 MB cada) que não devem ser commitados nem redistribuídos neste repositório. Adicione personagens com o
  fluxo de `inbox/` abaixo (sua compilação local), ou monte um zip de Mod contendo seus pacotes.
- `BUILD_INFO.json` registra os arquivos do add-on preparados, hashes dos pacotes, alvos/hashes das paletas geradas e
  layout, e se algum pacote foi incluído.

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
     `uni2-sprite-variant`, slug e nomes de pasta seguros, `character.id` = `chrNNN`, flags de segurança, alvos de
     asset permitidos (`data/chrNNN/chrNNN.cg` obrigatório primeiro, depois opcionalmente
     `data/_csel/csel_chrNNN.cg` e `grpdat/Network/new/avater/ava_chrNNN.cg`, cada tipo no máximo uma vez), caminhos
     relativos seguros, tamanhos, SHA-256 dos assets, sprites e paleta, metadados de sprite (`id`/`width`/`height`)
     contra os limites de imagem do `.cg`, análise de paleta e rejeição de arquivos inesperados (por exemplo `.pat`,
     `.ha6`, scripts ou executáveis). Formato 2 rejeita arquivos PNG e campos de sprite desconhecidos; formato 1
     legado é apenas de batalha.
   - **Validação autoritativa em C++** (`uni2-sprite package validate`) quando a CLI está disponível: reanalisa o
     `.cg`, revalida metadados de sprite, forma de paleta e restrições de alvo; formato 1 legado também verifica o
     hash/decode/round-trip de pixels do PNG.
4. Entradas válidas são compiladas para manifesto formato 2 (`manifest.json`, `sprites/chrNNN.cg`, opcionais
   `sprites/csel_chrNNN.cg`/`sprites/ava_chrNNN.cg` e `palette.pal` opcional) e copiadas para
   `<output>/UNI2-IM/Packs/ModSprites/<CharacterFolder>/<VariationName>/`.
   O montador também grava a paleta selecionável gerada em
   `<output>/UNI2-IM/Palettes/<CharacterFolder>/<VariationName>.pal` usando o mesmo formato de bytes do add-on nativo.
   Variações existentes são ignoradas a menos que `--overwrite` seja usado; um `.pal` existente não relacionado nunca
   é sobrescrito (bytes idênticos são mantidos como atuais, e somente uma paleta gerada anteriormente é atualizada com
   `--overwrite`). Destinos duplicados sem diferença de maiúsculas/minúsculas e qualquer `.png` em
   `UNI2-IM/Packs/ModSprites` ou `UNI2-IM/Palettes` abortam a montagem.

Para remover um personagem, apague sua pasta de `inbox/` e remonte em um diretório de saída limpo (ou apague a pasta
preparada em `<output>/UNI2-IM/Packs/ModSprites/` e sua `<VariationName>.pal` gerada).

Atualizando do layout antigo: mova cada pasta antiga `UNI2-IM/Palettes/<CharacterFolder>/<VariationName>/` para
`UNI2-IM/Packs/ModSprites/<CharacterFolder>/<VariationName>/`. O add-on migra automaticamente o `state.json`
formato 1, removendo overrides legados gerenciados `Mods/data/chrNNN/chrNNN.cg` e `.pal` verificados por hash, e
depois gera as paletas selecionáveis para os pacotes migrados.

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
`addon_legacy_state_migration_and_cleanup`, `addon_diagnostics_export`, `variant_csel_ava_assets`), o contrato do menu
Lua é exercitado com um stub de host Lua 5.4 (`addon_menu_lua_contract`), o add-on é verificado com um teste de fumaça
contra um layout descartável do UNI2-IM, e é compilado cruzado para Win32 com MinGW i686 com `tools/verify_addon.py`
confirmando seus exports/imports (PE32 i386, `UNI2_AddonInit`/`UNI2_AddonShutdown`, importa apenas
`KERNEL32.dll`/`msvcrt.dll`). Como o manifesto híbrido usa `Entry = menu.lua`, o script Lua carrega antes da DLL nativa
e um erro de runtime/sintaxe Lua impediria a DLL de carregar; `tools/check_repo.py`, o CI e o contrato unitário validam
o script. O runtime adiciona uma única thread de trabalho em segundo plano (orientada a eventos,
`THREAD_PRIORITY_BELOW_NORMAL`, espera de 250 ms) que cuida de varredura, validação, polling de INI, gravação de
paletas, gravação de catálogo/status e pré-carga/SHA-256 de arquivos de batalha, além da pré-criação de shadow owners
da cena 15 no callback de frame. Os hooks de seleção de paleta (`PaletteChoice::Apply`, `RememberFor`, `ForgetFor`,
`ColourSlotMemory::Remember`, `BuildLocal`, `Publish` do lobby) e o hook de owner de batalha em `0xbf1b0` (com o loader
`0xa90d0` e o inicializador `0xa9aa0` do jogo) são verificados estaticamente contra os binários instalados e
exercitados apenas por seams de teste unitário. Seleção/wear/limpeza ao vivo no jogo, renderização de shadow owner por
lado, supressão online e comportamento de lobby ainda exigem teste manual no jogo real. Uma compilação MSVC e um teste
no jogo **não** foram executados no ambiente de desenvolvimento (Linux, sem Visual Studio); o job `Mod` do GitHub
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
git tag v0.3.0
git push origin v0.3.0
```

Ou rode **Build and Release** manualmente na aba Actions e opcionalmente informe uma tag (por exemplo `v0.3.0`) no
input `tag`; deixe vazio para apenas gerar artefatos. Releases publicados são sempre marcados como **pré-release** (não
latest) enquanto o projeto está em teste. `ci.yml` compila e testa Linux/Windows em cada push e pull request, compila o
add-on Win32 no Windows e verifica a DLL, e compila o AppImage no Linux.

## Instalando o Mod no jogo

1. Certifique-se de que o próprio UNI2-IM já está instalado na pasta do jogo (onde está `uni2.exe`) e que sua API de
   add-on v7 está disponível. Faça backup de `UNI2-IM/` antes de instalar conteúdo customizado.
2. Extraia o zip do Mod nesse diretório, mesclando pastas. Ele adiciona
   `UNI2-IM/Addons/Uni2-ModSprites-Addon/`, `UNI2-IM/Packs/ModSprites/` e paletas geradas em
   `UNI2-IM/Palettes/`; não sobrescreve binários do UNI2-IM nem arquivos `.pal` não relacionados.
3. Inicie o jogo. O UNI2-IM carrega o add-on automaticamente; o worker da DLL varre `UNI2-IM/Packs/ModSprites/`,
   grava `catalog.json` e `status.json` ao lado dela, gera/atualiza uma `<VariationName>.pal` por pacote válido em
   `UNI2-IM/Palettes/<CharacterFolder>/` (nunca tocando paletas não relacionadas) e pré-carrega o arquivo de batalha
   da variação selecionada. Nenhum `.cg` é alguma vez gravado em `UNI2-IM/Mods/`; overrides legados gerenciados
   registrados em `state.json` são removidos com verificação de hash.
4. Abra o menu de paletas do jogo e escolha a paleta gerada `<VariationName>.pal` para o personagem. Os hooks do
   add-on registram a escolha local de paleta e ativam a variação correspondente para aquele lado; escolher uma paleta
   stock/estrangeira ou limpar a paleta a desativa. Sem seleção, nenhuma variação fica ativa e o personagem permanece
   stock. A modificação aparece somente em batalha; seleção, seleção de personagem, lobby e prévias do seletor
   permanecem originais.
5. Abra os cartões do lançador `F1 -> Mod` e a janela **Sprite Variations — Status** para inspecionar pacotes,
   variações ativas em batalha, paletas geradas, colisões de paletas, a seleção local atual de paleta, status/contadores
   dos hooks da ponte, contadores de batalha e estado de pré-carga/shadow-owner por variante, o último relatório de
   aplicação e quaisquer erros de batalha. **Enable local sprite variations** liga/desliga o add-on (desativar remove
   paletas geradas que ele possui e limpa overrides legados gerenciados), **Refresh packages** revarre
   `Packs/ModSprites/`, e o botão **Diagnostics** por variação solicita uma exportação em segundo plano em
   `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`. Mudanças de seleção e requisições são
   aplicadas ao vivo sem reiniciar o jogo.
6. Se o personagem já estiver carregado em uma partida, saia e entre novamente em training/versus uma vez após mudar a
   seleção para que a requisição de paleta de batalha seja reconstruída com o owner do novo lado. Shadow owners são
   preparados na cena 15 (a transição VS/carregamento) e recorrem à criação sob demanda na primeira requisição de
   batalha.
7. Instale somente pacotes Type B em que você confia: o add-on carrega em memória qualquer arquivo `.cg` de batalha
   válido e paleta gerada que estiverem dentro de um pacote. Paletas e sprites gerados permanecem locais desta
   instalação; jogadores online sem o add-on ou sem a variação veem paletas e sprites stock.

## Checklist de verificação manual no jogo

Use este checklist após instalar um Mod montado com seu próprio pacote de variação:

1. Compile ou obtenha o Mod (`Uni2-ModSprites-Addon-<version>-mod.zip` do workflow de release, ou uma saída local de
   `tools/build_mod.ps1` com seu pacote em `inbox/`).
2. Faça backup da pasta do jogo (diretório de `uni2.exe`) e especialmente de `UNI2-IM/`.
3. Extraia o Mod na pasta do jogo, mesclando diretórios. Confirme que
   `UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}` existe, que o pacote existe
   em `UNI2-IM/Packs/ModSprites/<CharacterFolder>/<VariationName>/`, que a paleta selecionável
   `UNI2-IM/Palettes/<CharacterFolder>/<VariationName>.pal` existe (1176 bytes, nome no trailer = variação), e que
   `BUILD_INFO.json` os lista.
4. Inicie o jogo. Verifique o log do UNI2-IM para a linha de inicialização `Uni2-ModSprites-Addon:`, paletas geradas
   e status dos hooks. Abra `F1 -> Mod -> Sprite Variations — Status`; confirme que o pacote aparece com seu formato
   de manifesto, origem/alvo de paleta e estado gerado, e que os hooks da ponte mostram `ok`.
5. Selecione a `<VariationName>.pal` gerada no menu de paletas do jogo para aquele personagem. Confirme que
   `state.json` (formato 2) registra a paleta gerada em `palettes` com `battleTarget` `data/chrNNN/chrNNN.cg`,
   `battleSource`, `battleSha256`, `battleSize` e `active: true`, que `catalog.json` mostra a variação `active`, que
   nenhum `.cg`/`.pal` foi gravado em `UNI2-IM/Mods/`, e que a janela de status mostra a seleção e a variação ativa em
   batalha.
6. Selecione aquele personagem em training/versus e verifique se os sprites editados renderizam como pretendido
   (pixels nas poses que você alterou), se a transparência fora dos sprites está intacta, se a reprodução de animação
   é normal e se outros personagens não são afetados. Verifique que a seleção de personagem, o lobby e a prévia do
   seletor de paletas ainda mostram os sprites originais, e que `status.json` `battle.calls`/`battle.swapped` aumentam
   enquanto `unmatched` permanece para owners que não são de jogador e que `battle.variants[]` mostra a variante
   pré-carregada com um shadow owner.
7. Troque para outra `<VariationName>.pal` gerada (ou uma paleta stock/estrangeira), saia e entre novamente na
   partida, e verifique se os sprites renderizados mudam ou revertem para stock; verifique os caminhos
   "remember/forget" de paleta (salvar/carregar um slot de paleta, tirar a paleta, conferir os contadores no
   menu/status) e que uma paleta stock/estrangeira mantém os sprites originais em batalha.
8. Desmarque **Enable local sprite variations** (ou defina `Enabled = false`) e verifique se as paletas geradas
   pertencentes ao add-on são removidas, overrides legados gerenciados em `Mods/` são limpos, variações são
   desativadas e o personagem stock retorna.
9. Teste a atualização de pacotes: adicione ou remova um pacote em `Packs/ModSprites/`, pressione **Refresh
   packages**, e confirme que a lista do menu, as paletas geradas e as variantes de batalha atualizam a partir dos
   `catalog.json`/`state.json`/`status.json` regenerados.
10. Teste a proteção contra sobrescrita: coloque um `UNI2-IM/Palettes/<Character>/<VariationName>.pal` não
    relacionado e verifique se o pacote é marcado como paleta bloqueada e o arquivo é preservado; confira se a
    colisão aparece no menu. Coloque um `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` não relacionado e confirme que o add-on
    o deixa intacto (ele nunca grava nem remove arquivos não gerenciados; um override não gerenciado ainda sombreia
    o arquivo original, então remova-o se estiver testando a troca em memória de forma limpa).
11. Teste P1 vs P2 e segurança online: em versus local selecione o mesmo personagem para os dois jogadores, dê ao P1
    uma variação gerada e ao P2 outra variação (ou stock), e verifique se cada lado renderiza sua própria paleta ativa
    de forma independente. Em jogo online/lobby, verifique se somente o lado local (0/1) ativa uma variação, se
    espectar não ativa nada, se paletas geradas são suprimidas de publicações compartilhadas de paleta/lobby, e se um
    jogador sem o add-on/variação vê paletas e sprites stock. Tudo isso fica **Em investigação** até ser verificado
    manualmente no jogo real.
12. Registre resultados e capturas de tela fora do repositório; atualize
    [CHARACTER_COMPATIBILITY.md](CHARACTER_COMPATIBILITY.md) apenas para entradas realmente validadas.
13. Pressione **Diagnostics** para uma variação válida e confirme que o jogo continua responsivo (sem quadros
    congelados enquanto a exportação roda em segundo plano), que o log do add-on reporta início e conclusão, e que
    `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/` contém o `.pal` de diagnóstico, o
    gráfico de índices usados, a visão geral de sprites, `masks/`, o CSV de contagem de índices, `layout.json`,
    `manifest.json` e `README.txt`. Confirme que `diagnostics.request` é consumido e que um segundo clique durante uma
    exportação é ignorado com um aviso. O botão do menu e o caminho de exportação em segundo plano ficam **Em
    investigação** até serem verificados manualmente no jogo real.

Limitações conhecidas a conferir durante os testes:

- Sprites fora do conjunto editado mantêm a arte stock.
- Pixels fora dos spans armazenados não podem ser modificados; a arte precisa caber nos sprites existentes.
- A arte modificada é exibida somente em batalha, somente enquanto a paleta gerada está ativa para aquele lado e
  somente através do shadow owner em memória; seleção de personagem, lobby, assets `csel`/`ava` e a prévia do seletor
  permanecem originais por design. Uma batalha já em andamento mantém o owner com o qual foi construída; saia e entre
  novamente na partida após mudar a seleção.
- Arquivos de paleta gerados descrevem a linha de cor da variação e conduzem a seleção local; nunca modificam
  `chrNNN.pal` stock, paletas `_csel`/`_coloredit` nem outros personagens. Seleção/captura de paleta no jogo,
  renderização de shadow owner, os hooks de supressão online, o botão Diagnostics e a exportação de diagnósticos em
  segundo plano não bloqueante permanecem em investigação até serem verificados manualmente.
- `.ha6` / `.pat` não são tocados; nomes de animação permanecem prévias Shift-JIS.
- O add-on resolve o hook de batalha contra RVAs do jogo/UNI2-IM (`0xbf1b0`, `0xa90d0`, `0xa9aa0`, tabela de
  personagens `0xc65280`); uma atualização do jogo que os altere faz a criação falhar com segurança e recorrer ao owner
  original, reportado em `status.json` `hooks.battleOwner` / `battle.variants[].error`.

O comportamento de integração e o status honesto de validação estão em [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md).

## Solução de problemas

| Sintoma | Causa / correção |
|---|---|
| aviso `no variation packages found` | `inbox/` está vazio ou só tem README. Isso é válido para um Mod base; adicione pacotes ou passe `--variants`. |
| `add-on directory not found` / DLL ausente | Compile o add-on Win32 (alvo `uni2_modsprites_addon` ou `tools/build_mod.ps1`) e passe `--addon-dir` / `-DUNI2_MOD_ADDON_DIR`. |
| `asset SHA-256 mismatch` | O pacote foi copiado incompleto ou modificado após a compilação. Remonte o pacote com `uni2-sprite build`. |
| `unexpected file in package` | Um pacote formato 2 contém apenas `manifest.json`, `sprites/chrNNN.cg` e `palette.pal` opcional; qualquer `.png` ou arquivo extra é rejeitado. Pacotes legados formato 1 também podem conter os arquivos `sprites/*.png` editados listados pelo manifesto. Remova arquivos extras. |
| `asset target must be ...cg` | Somente overrides de sprite `.cg` são suportados pelo add-on nativo; remonte o pacote Type B sem alvos `.pat`. |
| erros de `palette` no manifesto / pacote inválido | `manifest.palette.path` deve ser exatamente `palette.pal`, coincidir com o tamanho/SHA-256 declarados e ser analisável como `.pal`. Remonte o pacote. |
| `refusing to overwrite unrelated palette` | A saída já tem um `.pal` em `Palettes/<Character>/<Variation>.pal` que não é idêntico em bytes nem uma paleta gerada anteriormente que você está atualizando com `--overwrite`. Mova/remova-o ou renomeie a variação. |
| `refusing PNG output under UNI2-IM/...` | Há um `.png` em `Packs/ModSprites` ou `Palettes` fora de uma variação sendo substituída com `--overwrite`. Remova-o ou remonte com `--overwrite`. |
| `variations already staged and skipped` | A pasta de saída já contém a variação. Use `--overwrite` / `-Overwrite` / `-DUNI2_MOD_OVERWRITE=ON`. |
| Add-on não carregado / erro de versão da API | Confirme que o UNI2-IM está instalado e usa API de add-on v7, e que `UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}` existem. Verifique o log do UNI2-IM; um erro Lua em `menu.lua` também impede o carregamento da DLL nativa porque ele é o script de entrada do add-on. |
| A janela de status diz que o catálogo está indisponível | Confirme que `Uni2ModSpritesAddon.dll` carregou (o menu tenta `catalog.json` a cada 2 s) e pressione **Refresh packages** para solicitar nova varredura. |
| A janela de status diz que o formato do catálogo está desatualizado | `menu.lua` só aceita catálogo formato 2. Atualize `Uni2ModSpritesAddon.dll` e `menu.lua` juntos e pressione **Refresh packages**. |
| O personagem continua stock em batalha após selecionar a paleta gerada | Confirme que há um pacote válido em `UNI2-IM/Packs/ModSprites/<Character>/<Variation>/` com sua `.pal` gerada em `UNI2-IM/Palettes/<Character>/`, verifique `status.json`/`catalog.json` e o log do add-on para hooks, seleção local, variação ativa, variante de batalha `preloaded`/`shadowOwner`/`error` e `battle.swapped`, garanta que nenhum `.cg` não gerenciado esteja sombreando o arquivo, e saia e entre novamente na partida após trocar. Online somente o lado local (0/1) ativa; espectando/lado desconhecido fica stock. Seleção, seleção de personagem, lobby e prévias do seletor são originais por design; a mudança aparece somente em batalha. |
| O pacote mostra `palette blocked` | Um `Palettes/<Character>/<Variation>.pal` existente não relacionado ou modificado está no caminho. O add-on o preserva e se recusa a emparelhar o `.cg`. Remova/mova a paleta (ou remonte-a) e pressione **Refresh packages**. |
| Um hook da ponte mostra `unavailable` na janela de status | O binário instalado do UNI2-IM não coincidiu com a assinatura esperada do hook. A seleção cai para polling de estado/INI; a supressão online de paletas pode ficar incompleta. Verifique o log do add-on para o nome do hook e reporte a versão do UNI2-IM. |
| O hook `battleOwner` não está ok ou `battle.variants[]` mostra um erro | O hook de palette-owner (`0xbf1b0`) ou a criação do shadow owner (`0xa90d0`/`0xa9aa0`, campos de textura do owner `+0x15048`/`+0x15054`) falhou para esta build do jogo; o add-on recorre ao owner original. Verifique o erro em `status.json`/no menu e no log do add-on (`load X ms, init Y ms`), e reporte a versão do jogo. |
| O personagem renderiza com cores stock após selecionar uma paleta de variação | Confirme que a paleta gerada é a selecionada no menu de paletas do jogo e que a janela de status mostra essa seleção e a variação ativa em batalha; verifique se a linha de paleta do pacote veio de `palette.pal` ou da paleta embutida do `.cg` como pretendido. Os sprites modificados aparecem somente em batalha; saia e entre novamente na partida se ela já estava carregada. Seleção de paleta no jogo e renderização de shadow owner estão em investigação aqui. |
| O botão Diagnostics não produziu pasta | Confirme que `Uni2ModSpritesAddon.dll` carregou, verifique o log do add-on para as linhas de início e conclusão (ou erro) da exportação em segundo plano, e confira a pasta em `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`; `diagnostics.request` é consumido imediatamente e a pasta aparece quando o worker termina (vários segundos para pacotes grandes). |
| A exportação de diagnósticos diz que já está em execução | Só uma exportação roda por vez; aguarde o toast/linha de log de conclusão antes de pressionar **Diagnostics** novamente. |
