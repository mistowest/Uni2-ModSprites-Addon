> Documento em português (pt-BR). A versão canônica em inglês está em [../CHANGELOG.md](../CHANGELOG.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Registro de Alterações

Todas as mudanças notáveis de **Uni2-ModSprites-Addon** (autor: **MrWest**). Vocabulário de status: implementado
(validado por testes automatizados, salvo indicação em contrário), experimental (precisa de verificação manual/no jogo real), planejado.

## 0.3.0 — 2026-12-31 (pré-lançamento)

### Troca de sprites somente em batalha via donos de paleta sombra em memória (implementado, verificação no jogo em investigação)

- O add-on não copia mais arquivos `.cg` de variação para `UNI2-IM/Mods/data/`. Em vez disso, em batalha ele faz detour
  do wrapper de dono de paleta do jogo no RVA `0xbf1b0` pela API de hook do host do UNI2-IM. Quando o dono solicitado
  pertence ao slot de jogador 0/1 (resolvido pelo array de personagens em `0xc65280`, stride `0xbc0`, tabela de paleta
  `+0x660`, dono atual `table+4`, personagem do lado `+0x434`, com cache por dono e limpo na troca de cena) e
  aquele lado veste uma paleta gerada pronta, o add-on substitui um **dono de paleta sombra** criado a partir do
  `.cg` de batalha do pacote validado em memória com o próprio carregador (`0xa90d0`) e inicializador (`0xa9aa0`) do jogo,
  repetindo a linha de paleta gerada para todas as 16 linhas descritoras e verificando campos de textura
  `+0x15048`/`+0x15054` via `readMemory` do host. O dono solicitado e uma chave de cache sintética (`>= 0x80000000`,
  alocada por variante/requisição e mantida entre atualizações de variante) são substituídos somente durante a
  chamada original e restaurados com `PaletteRequestSave`; donos não jogadores, lados desconhecidos/espectadores e o
  lado online não local chamam o original sem alterações. Falhas são capturadas, registradas no log e relatadas, com fallback
  para o dono original.
- Donos sombra são pré-criados um por frame durante a cena 15 (`kSceneRoomBattleStart`, a transição VS/carregamento)
  e rearmados após cada criação, com criação preguiçosa no hook como fallback. P1 e P2 usam slots de personagem e
  donos de paleta separados, então cada lado pode vestir uma variação diferente do mesmo personagem.
  Seleção, seleção de personagem, lobby e prévias do seletor de paletas sempre renderizam os sprites originais; a
  modificação existe somente em batalha enquanto a paleta gerada está ativa para aquele lado. Seleções
  stock/estrangeiras mantêm o arquivo original.
- `state.json` permanece formato 2: registros de paleta gerada agora carregam metadados opcionais de batalha `battleTarget`,
  `battleSource`, `battleSha256`, `battleSize` e `active`; `files[]` lista apenas overrides legados gerenciados em `Mods/`
  aguardando limpeza verificada por hash. `catalog.json` formato 2 marca uma variação como `active` somente quando o registro de estado é
  `active` e ainda corresponde ao hash da paleta gerada com metadados de batalha válidos. `status.json` formato 1 ganha
  `hooks.battleOwner`, `battle.calls`/`swapped`/`unmatched`, `battle.shadowOwners` e `battle.variants[]`
  (`label`, `characterId`, `characterNumber`, `preloaded`, `bytes`, `shadowOwner`, `error`). `menu.lua` mostra o
  hook `battleOwner`, contadores de batalha e estado de pré-carregamento/sombra/erro por variante com texto atualizado de batalha ativa
  em en/pt-BR/es.
- Assets opcionais derivados de seleção de personagem/avatar: um projeto criado com templates originais `csel`/`ava`
  (`--csel`/`--ava`, MCP `csel_path`/`ava_path`, inferidos do layout de pastas do jogo) constrói e valida
  `sprites/csel_chrNNN.cg` (`data/_csel/csel_chrNNN.cg`) e `sprites/ava_chrNNN.cg`
  (`grpdat/Network/new/avater/ava_chrNNN.cg`) aplicando edições de batalha correspondentes por nome de imagem e preservando
  imagens de template sem correspondência. Até três assets são validados com hashes/tamanhos/alvos/metadados de sprite; o
  add-on não materializa `csel`/`ava` (nem qualquer `.cg`), então seleção/lobby permanecem originais; o formato 1 legado continua
  somente em batalha. Novo teste unitário `variant_csel_ava_assets`.

### Thread de trabalho em segundo plano e runtime sem bloqueio do add-on (implementado, verificação no jogo em investigação)

- Toda a E/S de arquivos do add-on e o trabalho pesado de CPU foram movidos para uma única thread de trabalho em segundo plano (`WorkerThreadProc`, iniciada
  em `UNI2_AddonInit` com `THREAD_PRIORITY_BELOW_NORMAL`, orientada a eventos com espera de 250 ms, acordada por hooks/trocas de cena):
  `apply.request`/`rescan.request`, leituras INI (`Data/Palettes.ini`, `Config/Palettes.ini`,
  `Config/Mod.ini`), detecção offline de mudança de slot INI, cálculo de seleção, `applyVariations`, pré-carregamento de arquivo de batalha
  e verificação SHA-256, e escritas de `status.json`. `OnFrame` na thread do jogo apenas drena mensagens
  de log/toast enfileiradas e resultados de diagnósticos, publica um `LiveSnapshot` leve (online, em partida, cena,
  lado local, personagem por lado e paleta vestida) sob um lock, limpa o cache de donos e arma a passagem de pré-criação
  em trocas de cena, e executa a passagem de pré-criação da cena 15. APIs de log/toast do host permanecem na thread do jogo via
  fila de mensagens.
- `UNI2_AddonInit` não realiza varredura/hash síncrono pesado; `UNI2_AddonShutdown` para/aguarda o worker antes de
  desabilitar os hooks, drena mensagens, aguarda a thread de diagnósticos e remove overrides legados gerenciados verificados por hash
  enquanto arquivos/registros de paletas geradas são mantidos. Requisições de diagnóstico são recolhidas pelo worker e
  executadas em uma thread separada de baixa prioridade (uma exportação por vez, aguardada no encerramento).
- Versão atualizada para `0.3.0` em CMake, CLI, manifesto do add-on (`src/addon/addon.ini` com descrição atualizada),
  scripts de empacotamento, índice de schema MCP e docs.

### Status de verificação

- `./scripts/verify.sh` (build Linux, `ctest` incl. suítes do add-on/unidade/MCP/integração, `tools/check_repo.py`,
  `tools/validate_skills.py`) passa; o add-on Win32 faz cross-build com MinGW i686 e passa
  `tools/verify_addon.py` (PE32 i386, exporta `UNI2_AddonInit`/`UNI2_AddonShutdown`, importa apenas
  `KERNEL32.dll`/`msvcrt.dll`). Carregamento no jogo real, capacidade de resposta do worker, comportamento dos hooks, criação/renderização de dono de paleta
  sombra, troca P1/P2 por lado, renderização original em seleção/lobby, supressão online e Diagnostics
  permanecem **Em investigação** até verificação manual. O build MSVC do Windows é realizado pela CI.

## 0.2.0 — 2026-12-30 (pré-lançamento)

### Layout `Packs/ModSprites`, paletas selecionáveis geradas e hooks locais de seleção de paleta (implementado)

- Pacotes Tipo B instalados agora ficam em `UNI2-IM/Packs/ModSprites/<Character>/<Variation>/` (formato 2:
  `manifest.json` + `sprites/chrNNN.cg` + `palette.pal` opcional); `tools/assemble_mod.py`, `variation_install`, a
  ação de instalar do editor e as saídas MCP usam esse layout e rejeitam arquivos `.png` em `Packs/ModSprites` e
  `Palettes`. Pastas de topo em `Packs/` continuam sendo packs de override de arquivos do UNI2-IM (apenas indexação
  de metadados); o add-on nunca carrega pacotes diretamente de `Packs/ModSprites`.
- Para cada pacote válido o add-on nativo gera uma paleta contada selecionável do UNI2-IM em
  `UNI2-IM/Palettes/<Character>/<Variation>.pal` (1176 bytes: cabeçalho `{0x0000ffff,1,0,1}`, uma linha RGBA de 1024
  bytes, trailer `UNI2IMPL` com nome = pasta da variação). A linha vem do `palette.pal` do pacote quando presente;
  senão, da paleta embutida do `.cg` em `0x14` com índice 0 normalizado para o stock `(0,140,74,255)` e alpha forçado
  opaco. Paletas existentes idênticas são adotadas; paletas gerenciadas anteriormente são atualizadas somente
  enquanto o hash coincide com `state.json`; qualquer colisão com `.pal` não relacionado ou modificado bloqueia
  aquele pacote e preserva o arquivo. Paletas geradas nunca são instaladas em `Mods/data/chrNNN/chrNNN.pal`;
  overrides `.pal` legados gerenciados em `Mods` do estado formato 1 são removidos hash-verificados na migração.
- O estado do add-on passa ao formato 2 (`files` com `.cg` gerenciados mais `palettes` com registros de paletas
  geradas) e migra o estado formato 1. `catalog.json` formato 2 registra caminhos de pacote/paleta, prontidão,
  geração, bloqueio e problemas; `status.json` adiciona status/contadores de hooks, seleção local, variações ativas,
  paletas geradas, colisões de paleta e o último relatório de aplicação.
- O menu Lua agora é uma janela somente leitura **Sprite Variations — Status** (`uni2_modsprites_status`) guiada por
  `catalog.json` (formato 2) e `status.json`, com toggle `Enabled`, **Refresh packages**, **Diagnostics** por variação,
  visão de hooks/seleção/relatório/colisões e textos em en/pt-BR/es; grava `Enabled`, `apply.request`,
  `rescan.request` e `diagnostics.request` (`Character/id|lang`).
- A seleção local de paleta no jogo é ligada ao `.cg` da variação correspondente: hooks inline não sobrepostos em
  `PaletteChoice::Apply`, `RememberFor` e `ForgetFor` capturam seleções por jogador, com fallback de polling de
  INI/worn. Somente uma paleta gerada pronta selecionada ativa o `Mods/data/chrNNN/chrNNN.cg` correspondente;
  seleções stock, estrangeiras, vazias ou limpas removem o `.cg` gerenciado. Instalar um pacote sozinho nunca o
  ativa; a configuração legada `Variation` é ignorada (`variationSelector` permanece para ferramentas/testes).
- Segurança online: somente o lado local (0/1) pode ativar um `.cg` online; lado desconhecido/espectador não retorna
  seleção e não há fallback de INI online. Hooks em `BuildLocal` e `Publish` do lobby suprimem paletas geradas de
  pacotes de paleta de saída e publicações de avatar de lobby, mantendo paletas/sprites estritamente locais e
  clientes sem modificações veem paletas/sprites stock. Desativar o add-on remove paletas geradas e overrides `.cg`
  gerenciados (verificados por hash); o shutdown remove os overrides gerenciados.
- Documentação (en, pt-BR, es), descrições/esquemas/referência de ferramentas MCP, Skills, relatórios de validação
  de personagens, base de conhecimento, strings de instalação do editor e scripts auxiliares foram atualizados para
  o novo layout e fluxo. Testes unitários cobrem layout de pacote, geração/adoção/colisão de paletas, migração e
  limpeza de estado legado, catálogo/status e o contrato de `menu.lua`. Comportamento dos hooks, captura de paleta no
  jogo, supressão online e o botão Diagnostics dentro do jogo real continuam em investigação até verificação manual.

### Pacotes de variação Tipo B com manifesto formato 2 (implementado)

- `uni2-sprite build` / MCP `variation_build` / o editor agora emitem **manifesto formato 2**: `manifest.json` +
  `sprites/chrNNN.cg` + `palette.pal` opcional, com `sprites[]` apenas como metadados (`{id, width, height}`). Isso
  remove as centenas de PNGs de pré-visualização (`sprites/NNNN.png`, ~600–620 arquivos /
  ~3,7 MB por variação nas amostras legadas instaladas) de `UNI2-IM/Palettes`, mantendo as edições de sprites
  validadas em memória pelo round-trip de reconstrução. O formato 2 rejeita arquivos `.png`, campos desconhecidos em
  sprites e arquivos inesperados no pacote.
- O validador C++, o add-on nativo e as saídas de CLI/MCP aceitam o formato 2 e permanecem compatíveis com pacotes
  legados formato 1 (validados com o hash/decode/round-trip de píxeis dos PNGs). As saídas expõem
  `manifestFormat`/`manifest_format` e renomeiam contagens de PNG do pacote para `spriteCount`/`sprite_count` (campos
  de PNG de bundle permanecem inalterados).
- `tools/assemble_mod.py` valida entradas formato 1 ou 2, compila ambas para o formato 2, recusa qualquer
  `.png` em `UNI2-IM/Palettes/` e revalida o pacote compilado com o CLI quando disponível. Documentação, referências
  MCP, Skills e relatórios de validação de personagens em inglês, pt-BR e es foram atualizados; alegações antigas de
  que alvos `.pat` eram aceitos foram corrigidas (somente `data/chrNNN/chrNNN.cg` é permitido).
- O catálogo do add-on e a janela **Sprite Variations** agora mostram o `manifestFormat` de cada pacote (por
  exemplo `manifesto formato 2`), e os logs de aplicação na inicialização incluem o formato do manifesto das
  variações instaladas/atuais, permitindo conferir o formato ativo dentro do jogo e nos logs do UNI2-IM.

### Pacotes de scripts autônomos para Linux e Windows (implementado)

- `tools/assemble_scripts.py` empacota `scripts/linux/*.sh` ou `scripts/windows/*.ps1` mais os exemplos Lua somente leitura compartilhados (`scripts/lua/{project-summary,palette-summary,list-edited}.lua`), README da plataforma e LICENSE em arquivos autônomos `Uni2-ModSprites-Addon-<version>-scripts-linux.zip` e `-scripts-windows.zip` (sem binários ou arquivos do jogo). Os wrappers encaminham os argumentos ao CLI (localizando-o via `UNI2_SPRITE`, `UNI2_APPIMAGE`, ao lado dos scripts ou `PATH`; wrappers Linux chamam o AppImage com `cli`) para importação de personagem, paleta info/set/reset, exportação/importação de bundle, exportação de diagnósticos, construção/validação/instalação de variação, listagem de pacotes e `lua run`; `tool-info` mostra a ferramenta resolvida. A CI testa sintaxe Bash e automação contra um projeto sintético e analisa/executa os wrappers PowerShell no Windows; o workflow de release publica os dois zips como assets e as notas de release os listam. Docs README, BUILDING e scripts atualizados em inglês, `pt-BR` e `es`.

### Modo escuro do editor GTK 3 (implementado)

- O editor GTK 3 adiciona **Exibir -> Modo escuro** (traduzido em inglês, `pt-BR` e `es`) e alterna a variante clara/escura do Adwaita incluído em tempo de execução via `GtkSettings` (`gtk-theme-name=Adwaita` + `gtk-application-prefer-dark-theme`). `UNI2_UI_THEME=dark|light` força o tema inicial; o hook GTK do AppImage agora usa escuro por padrão quando a área de trabalho não informa preferência de esquema de cores, enquanto uma preferência explícita `prefer-light` continua selecionando claro. Builds locais mantêm o tema GTK do sistema até a opção ser alternada. Verificado com capturas reais de janela GTK para escuro/claro locais, `Adwaita:dark`/`Adwaita:light` simulados no AppImage e alternância ao vivo pelo menu; os controles Win32 não mudaram.

### Despachante do AppImage para CLI, auditoria e MCP incluídos (implementado)

- `packaging/AppRun` (instalado por `packaging/build_appimage.sh`) mantém o padrão de abrir o editor GTK sem argumentos e adiciona despacho direto sem extrair: `cli` -> `uni2-sprite`, `audit` -> `uni2-sprite-audit`, `mcp` -> `uni2-mcp`, qualquer binário `uni2-*` pelo nome, e `--help` com o uso. O build faz smoke test de `--help`, `cli version` e `mcp --list-tools` no AppDir preparado antes de empacotar. Documentação, Skills e base de conhecimento continuam incluídas em `usr/share/doc/uni2-modsprites-addon/`; `--appimage-extract` ainda expõe todo o AppDir, e clientes MCP podem apontar diretamente para o AppImage com `args: ["mcp"]`.

### Exportação de diagnósticos do add-on sem bloquear o jogo (implementado, verificação no jogo em investigação)

- Pressionar **Diagnostics** na janela **Sprite Variations** não bloqueia mais o loop de frames do jogo. O callback
  nativo `OnFrame` consome `diagnostics.request` com o novo helper `takeDiagnosticsRequest` (testado por unidade
  para remoção de espaços do seletor, idioma padrão e exclusão da requisição) e inicia uma thread de trabalho Win32
  de baixa prioridade (`CreateThread` + `THREAD_PRIORITY_BELOW_NORMAL`) que executa `exportVariationDiagnostics` sem
  chamar APIs do host. A conclusão e os erros são publicados sob uma seção crítica e recolhidos por `OnFrame` na
  thread do jogo, que registra o resultado no log e mostra os toasts de início/conclusão/falha. Só uma exportação
  roda por vez (uma requisição recebida enquanto ocupado é consumida e ignorada com um aviso), e
  `UNI2_AddonShutdown` aguarda e fecha a thread antes de descarregar a DLL. A `Uni2ModSpritesAddon.dll` foi
  recompilada e instalada ao vivo; a capacidade de resposta dentro do jogo segue em verificação manual.
- A entrada genérica de diagnósticos de paleta acima compartilha esse caminho não bloqueante do add-on; seu
  comportamento de CLI/MCP não mudou.

### Bundles cientes de paleta e overrides de paleta do add-on (implementado, captura de paleta no jogo em investigação)

- Captura/validação/importação de paleta em bundles: um `palette/palette.pal` declarado é autoritativo; sem ele,
  diferenças consistentes nos índices usados entre as tabelas PLTE dos PNGs indexados e uma paleta de projeto
  stock são capturadas (índice 0 e índices não usados ignorados); diferenças conflitantes ou em projeto não stock
  são rejeitadas como `palette_inconsistent` / `palette_mismatch`. RGBA é mapeado exatamente contra a paleta alvo
  (declarada, capturada ou do projeto). A importação aplica a paleta alvo ao final (`paletteApplied` / MCP
  `palette_applied`), normaliza os PNGs editados para ela, faz rollback de edições e paleta em falha, mantém o
  dry-run apenas em memória e conta mudanças apenas de paleta em `writes_performed`; `bundle_validate` roda a
  mesma pré-passagem somente leitura e relata todos os problemas.
- Override `.pal` do add-on: `manifest.palette` é validado (caminho exatamente `palette.pal`, tamanho, SHA-256,
  parse `.pal`); a paleta de um pacote selecionado é sintetizada em um `.pal` contado de 130 linhas (cabeçalho de
  16 bytes `{0x0000ffff,1,0,130}` + 130 linhas idênticas com alpha 255, 133136 bytes) e instalada atomicamente em
  par com o `.cg` em `UNI2-IM/Mods/data/chrNNN/chrNNN.pal` (somente paleta de batalha; `_csel`/`_coloredit`
  intactas). Alvos `.cg`/`.pal` gerenciados são registrados em `state.json`, entradas do catálogo expõem
  `palette` / `paletteTarget`, candidatos com alvos conflitantes são ignorados, um `.cg` ou `.pal` não gerenciado
  bloqueia o par (`skipped == 2`) e a remoção de paleta gerenciada registra `removed managed palette`. Isso
  corrige o sintoma de roupa verde em que a PLTE personalizada do PNG era renderizada com o `.pal` stock. Teste
  unitário `addon_palette_override`.
- Pacotes de variação Tipo B carregam a paleta do projeto (`variation_build` `palette_override`), e
  docs/skills descrevem autoria, validação e instalação de paleta.

### Exportação genérica de diagnósticos de paleta orientada a IA (implementado, clique no menu do add-on em investigação)

- Adicionado `src/diagnostics/`, exportador de diagnósticos orientado a dados que funciona para todos os 28
  personagens sem tabelas por personagem: CLI `uni2-sprite diagnostics export (--project DIR | --package DIR)
  --out DIR [--source working|original] [--palette original|active|embedded|custom] [--palette-file FILE.pal]
  [--label NAME] [--lang en|pt-BR|es] [--zip] [--force] [--json]` e MCP `diagnostics_export` (domínio `bundles`
  agora com 7 ferramentas; 51 ferramentas em 11 domínios).
- Grava `<label>_Diagnostic.pal` (paleta contada de 1176 bytes), `<label>_IndexCounts.csv`,
  `<label>_UsedIndices.png`, `<label>_DiagnosticSprites.png`, máscaras por índice `masks/index_NNN.png`,
  `layout.json`, `manifest.json`, `README.txt` localizado e zip opcional, com modos de paleta `original`,
  `active`, `embedded` e `custom`, campos estruturados no resultado, origem somente leitura e guardas de
  sobrescrita. O botão **Diagnostics** do add-on grava `diagnostics.request` (`<selector>|<language>`); o callback
  nativo consome a requisição e executa a exportação somente pasta para
  `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/` com a paleta original em uma thread
  de trabalho em segundo plano (veja a entrada não bloqueante abaixo). O parse/exportação de `diagnostics.request`
  é testado por unidade (`addon_diagnostics_export`) e o botão do menu é coberto por `addon_menu_lua_contract`.
- Adicionada a Skill de fluxo `export-diagnostics` (47 Skills, 8 fluxos), fato de conhecimento (80 fatos),
  `docs/DIAGNOSTICS_EXPORT.md` (+ pt-BR/es) e testes/schemas de diagnósticos; `docs/MCP_TOOLS_REFERENCE.md` e
  verificações do repositório atualizados (51 ferramentas MCP, 80 fatos, 47 Skills).

### Validação somente leitura de bundle por sprite (implementado)

- Adicionados `uni2-sprite bundle validate --project DIR --bundle PATH [--format F] [--accept-rgba] [--json]` e MCP
  `bundle_validate` (domínio `bundles` agora com 7 ferramentas): validação somente leitura
  (`writesPerformed` / `writes_performed = false`) contra o `.cg` do projeto, que relata todos os problemas em uma
  passagem em vez de parar na primeira falha, compartilhando `validateBundle` com o caminho de importação.
- Verifica regras de arquivo do contêiner; `manifest.json` (`format`, `kind`, character id, lista de sprites não
  vazia; divergências de tamanho/hash do arquivo são avisos); declaração, presença e parse de
  `palette/palette.pal` opcional; e cada sprite do manifesto (id editável, nome `sprites/%04d.png`, dimensões
  contra projeto e manifesto, PNG indexado de 8 bits ou RGBA exato opcional, diagnósticos de alfa/cores sem
  correspondência/ambíguas com amostras, píxeis dentro dos spans de alinhamento armazenados, teste de escrita no
  `.cg` em uma cópia, comparação com pixels originais para `changed_pixels`).
- Problemas carregam `code`, `severity` (`error`/`warning`), `scope`, `spriteId` (`-1` para nível de bundle),
  `file` e `message`; falhas estruturais retornam cedo apenas para `archive_invalid`, `manifest_missing` e
  `manifest_invalid`. Registros por sprite expõem todas as medições mesmo quando outra verificação falhou, e
  `valid` é verdadeiro somente quando `errorCount == 0`. Limites de RGBA aceitos na importação e entradas
  estritas de bundle permanecem inalterados.
- Adicionada a Skill de fluxo `validate-bundle` (47 Skills, 8 fluxos) documentando cada regra, código de problema,
  campo CLI/MCP por sprite e correção, além de testes de unidade/integração/MCP `bundle_validation` e documentação
  (+ pt-BR/es). Ferramentas MCP cresceram para 51 em 11 domínios e a base de conhecimento para 80 fatos.

### Importação do jogo e bundles de sprites editáveis (implementado)

- Descoberta somente leitura da pasta do jogo (`game list` / MCP `game_list_characters`) em `<root>/chrNNN`,
  `<root>/data/chrNNN`, `UNI2-IM/Packs/*/data/chrNNN` e raízes diretas `UNI2-IM`/`Packs`/`data`; apenas pastas
  com `.cg` são listadas e a disponibilidade opcional de `.pal`/`.pat`/`.ha6` é informada.
- Importação direta de projeto a partir do jogo (`game import` / MCP `game_import_character`) com substituição
  opcional de paleta, extração por padrão e recusa de criação de projetos dentro da raiz do jogo, `data/chrNNN`
  ou `UNI2-IM`.
- Bundles de sprites editáveis (`bundle export|validate|inspect|import`, MCP
  `bundle_export|bundle_validate|bundle_inspect|bundle_import`): contêineres diretório, `.zip`, `.tar` e
  `.tar.gz`/`.tgz` com `manifest.json`, PNGs indexados e `palette/palette.pal` opcional. Leitores em memória
  limitados rejeitam traversal/caminhos absolutos, duplicatas, symlinks, criptografia, compressão não suportada,
  ZIP64, CRCs inválidos e gzip malformado/multi-membro; a importação valida cada entrada e testa PNGs pelo escritor
  `.cg` antes de editar `edits/` transacionalmente (com rollback), suporta dry-run, avisos de hash do manifesto,
  RGBA opcional, proteções de sobrescrita/confirmação e inicialmente mantinha a paleta do projeto inalterada (a captura/aplicação de paleta está descrita na seção mais recente acima).
- Adicionados `src/bundles/` (`sprite_bundles`), comandos CLI `game`/`bundle`, domínio MCP `bundles` (7 ferramentas;
  51 ferramentas em 11 domínios / 11 binários de domínio), testes de unidade/integração/MCP e
  `docs/BUNDLE_TRANSFER.md` (+ pt-BR/es).
- Base de conhecimento cresceu para 80 fatos; biblioteca de Skills cresceu para 47 Skills (novas skills de fluxo
  `bundle-and-game-transfer` e `validate-bundle`, além de Skills de personagem/gerais/fluxos atualizadas);
  documentos, schemas, notas MCP e verificações do repositório atualizados (51 ferramentas, 11 domínios).

### Add-on híbrido do UNI2-IM e pipeline do Mod (implementado, experimental em tempo de execução)

- Substituída a integração anterior via código-fonte do UNI2-IM por um add-on híbrido em `src/addon/` (`addon.ini` +
  `menu.lua` + `Uni2ModSpritesAddon.dll`, `Id = uni2-modsprites-addon`, `Entry = menu.lua`,
  `Native = Uni2ModSpritesAddon.dll`, API de add-on v7 + API de UI Lua do UNI2-IM). Nenhum patch/hook do UNI2-IM é
  usado.
- `Uni2ModSpritesAddon.dll` exporta `UNI2_AddonInit`/`UNI2_AddonShutdown`, varre
  `UNI2-IM/Palettes/<Character>/<Variation>/`, valida manifestos/hashes Type B, grava `catalog.json` (incluindo
  candidatos inválidos e o problema deles) e materializa o `sprites/chrNNN.cg` selecionado em
  `UNI2-IM/Mods/data/chrNNN/chrNNN.cg`. As configurações `Enabled` e `Variation` ficam em
  `Addon.uni2-modsprites-addon`; `Variation` vazio aplica automaticamente quando existe exatamente um pacote
  válido para um personagem, `none` não aplica nada e seletores separados por vírgula/ponto e vírgula/pipe
  escolhem entre vários pacotes. Overrides gerenciados são registrados em `state.json`; apenas arquivos gerenciados
  anteriormente e inalterados são removidos, e arquivos não gerenciados nunca são sobrescritos.
- `menu.lua` adiciona a janela **Sprite Variations** aos cartões do launcher `F1 -> Mod` do UNI2-IM: lista de pacotes
  por personagem a partir de `catalog.json`, marcadores ativos de `state.json`, botão **Usar** por variação, **Usar
  nenhuma (original)** por personagem, **Automático** / **Nenhuma** globais, ativar/desativar e **Atualizar
  pacotes**, localizado em inglês, português e espanhol. Ele grava `Enabled`/`Variation` pela API de configuração do
  host mais `apply.request`/`rescan.request`; o callback nativo `OnFrame` consulta essas requisições (~400 ms) e
  troca seleções ao vivo sem reiniciar o jogo.
- `tools/verify_addon.py` verifica estaticamente exportações/importações da DLL PE32. `tools/assemble_mod.py`, o alvo
  CMake `uni2-mod`, `tools/build_mod.ps1`, `inbox/` e o job `Mod` de CI/release do GitHub Actions agora preparam o
  add-on em `UNI2-IM/Addons/Uni2-ModSprites-Addon/` (incluindo `menu.lua`) mais pacotes validados em
  `UNI2-IM/Palettes/`; o zip do Mod não inclui mais binários do UNI2-IM. A validação de pacote de variação agora
  aceita apenas alvos `data/chrNNN/chrNNN.cg`.
- A descoberta do jogo não varre mais `UNI2-IM/Patches`; as fontes são `data`, `pack:<name>` ou `custom`.
- Adicionada cobertura unitária (`addon_apply_variation`: aplicação, idempotência, desativação/remoção, proteção de
  arquivos não gerenciados, comportamento de seletores; `addon_catalog_and_none_selector`: escrita do catálogo,
  candidatos inválidos, seletor `none` e requisições do menu; `addon_menu_lua_contract`: janela/botões/ações com stub
  de host Lua), um smoke test em layout descartável, checagem de sintaxe Lua 5.4 e um cross-build MinGW i686
  verificado por `tools/verify_addon.py`. O carregamento no host/jogo real do UNI2-IM permanece pendente.
- Execução de testes Linux registrada: 3177 verificações unitárias (incluindo as três suítes do add-on e
  `bundle_validation`), 235 de integração e 1390 de MCP (4802 verificações, 0 falhas).

## 0.1.0 — 2026-12-29 (estado inicial público do repositório)

### Identidade e repositório

- Projeto, strings de gerador, títulos de desktop, informações do servidor MCP e documentação identificam-se como
  **Uni2-ModSprites-Addon**; os nomes dos executáveis permanecem `uni2-sprite`, `uni2-sprite-editor`, `uni2-sprite-audit` e
  `uni2-mcp*`.
- Inglês é o idioma padrão para código, documentação, UI e knowledge. Documentação em português (`pt-BR`) e espanhol (`es`)
  adicionada (`README.pt-BR.md`, `README.es.md`, `docs/pt-BR/`, `docs/es/`, documentos de personagem localizados);
  a UI desktop suporta `UNI2_UI_LANG` (`en` padrão, `pt-BR`, `es`).
- Adicionados `LICENSE` MIT (Copyright 2026 MrWest), `THIRD_PARTY_NOTICES.md`, `.gitignore`, `inbox/`.

### Núcleo, formatos, editor e CLI (implementado)

- Analisador/gravador `.cg` BMP Cutter3 com validação de spans; analisador `.pal` oficial e UNI2-IM + gravador personalizado; analisadores
  somente leitura de `.pat`/`.ha6`.
- Fluxo de projeto: criar, extrair (PNG indexado de 8 bits preservando índices de paleta + metadados), listar, exportar,
  comparar, importar (indexado ou RGBA mapeado sem ambiguidade), reverter, validar, paleta definir/redefinir/info.
- Reconstrução com escritas de píxeis no local, validação por nova análise, round-trip idêntico byte a byte sem edição.
- Pacotes de variação Tipo B (`manifest.json`, `.cg` reconstruído, PNGs editados, `palette.pal` opcional), validação,
  instalação/listagem em `<UNI2-IM>/Palettes/`.
- Frontends desktop GTK 3 (Linux) e Win32/GDI (Windows) compartilhando `EditorModel` (UI em inglês por padrão, traduções via
  `UNI2_UI_LANG`).
- Auditoria de pipeline headless por personagem `uni2-sprite-audit`; 28/28 personagens passam.
- Execução de testes Linux registrada: 1304 verificações unitárias, 134 verificações de integração e 958 verificações MCP.

### IA e automação (implementado)

- Servidores MCP headless: `uni2-mcp` mais 10 binários de domínio, 44 ferramentas em 10 domínios, JSON-RPC 2.0 stdio (newline
  e enquadramento `Content-Length`), validação de schemas de entrada/saída, resultados estruturados, log de auditoria, proteções de escrita.
- Automação Lua 5.4 somente leitura em sandbox (`app.*`, `log`, `fail`, limites, sem `os/io/package/debug/require/load`).
- Base de conhecimento compartilhada (`knowledge/index.json`, 76 fatos com classificações e fontes), documentos por personagem
  em `characters/` (7 documentos cada; en + pt-BR + es), biblioteca de Skills (`skills/general`, `skills/workflows`,
  `skills/characters`, `skills/palettes`), configurações de cliente MCP (`docs/mcp/`).

### Integração UNI2-IM e build do Mod (inicial; substituída pelo add-on nativo em Não lançado)

- A integração inicial com o UNI2-IM e o empacotamento do Mod foram introduzidos; mais tarde foram substituídos pelo
  add-on nativo descrito na seção Não lançado, que remove qualquer dependência de uma build modificada do UNI2-IM.
- Pipeline de Mod: `tools/assemble_mod.py`, alvo CMake `uni2-mod`, `tools/build_mod.ps1`, fluxo de validação de `inbox/`,
  `BUILD_INFO.json` com hashes do pacote, saída em pasta do Mod e zip.
- GitHub Actions: `ci.yml` (testes/verificação/AppImage no Linux + build/testes MSVC no Windows) e `release.yml` (AppImage
  Linux, zip `.exe` do Windows, zip do Mod, GitHub Release com `SHA256SUMS.txt` em tags `v*`).

### Documentação (implementado)

- Adicionados `EDITOR_GUIDE`, `PROJECT_FORMAT`, `BUILDING`, `CONTRIBUTING`, `SECURITY`, `ROADMAP`, `CHANGELOG`,
  `AI_INTEGRATION`, `MCP_ARCHITECTURE`, `MCP_INSTALLATION`, `SKILLS_GUIDE`, `AI_WORKFLOWS`, `AI_SECURITY`,
  `MOD_BUILDING`, `PALETTE_STUDIO`, mais cópias pt-BR/es.

### Lacunas conhecidas / experimental

- Validação no jogo (carregamento do add-on nativo, pickup do override em `Mods/data`, renderização, reprodução de animação,
  tempo de recarga, conflito P1/P2) pendente de teste manual; checklist em `docs/MOD_BUILDING.md`.
- Comportamento em tempo de execução no Windows (GUI, diálogos) não exercitado neste ambiente; a CI roda testes no Windows.
- Reescrita preservadora de bytes de `.pal` e o PAL Color Studio completo estão **planejados** (existem apenas primitivas).
- Decodificação Shift-JIS de `.ha6` e semântica de `PPTP` desconhecidas.
- A contagem de ferramentas MCP para paletas continua em 4 ferramentas de paleta de projeto até o PAL Color Studio ser implementado.

## Próximos planejados

- PAL Color Studio (núcleo + CLI + MCP + UI + Skills + testes, veja `docs/PALETTE_STUDIO.md`).
- Passada de validação no jogo real e resultados no jogo documentados por personagem.
- Round-trip preservador de bytes de `.pal` e análise de mapeamento paleta/personagem.
