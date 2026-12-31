> Documento em português (pt-BR). A versão canônica em inglês está em [../TECHNICAL_DECISIONS.md](../TECHNICAL_DECISIONS.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Decisões Técnicas

## TD-01: Edição de píxeis reais de sprites
**Decisão.** Todas as edições alteram índices de paleta em sprites `.cg` reais e são reconstruídas em um pacote `.cg` válido.
**Motivo.** Editar o bitmap indexado mantém animações, timing de golpes e transparência inalterados e funciona com o
fluxo existente de Palettes do UNI2-IM, porque cada frame lê a mesma estrutura `.cg` e os mesmos índices de paleta do
sprite original.
**Consequência.** A arte deve caber nas dimensões de imagem existentes e nos intervalos de alinhamento armazenados; novos píxeis fora dos intervalos são
rejeitados.

## TD-02: PNG indexado de 8 bits como formato de trabalho
**Decisão.** Os sprites extraídos são PNGs indexados de 8 bits com os índices de paleta preservados. PNG RGBA é um formato de pré-visualização/exportação;
a importação de RGBA só é aceita quando cada cor mapeia de forma inequívoca para um índice da paleta ativa.
**Motivo.** Os píxeis do `.cg` são índices de paleta; a quantização RGB alteraria silenciosamente outros píxeis que compartilham uma entrada de paleta.
**Consequência.** Ferramentas que editam o PNG de trabalho devem preservar a tabela de paleta; o pipeline verifica os índices na
importação.

## TD-03: Reconstrução somente in-place
**Decisão.** A reconstrução sobrescreve apenas os bytes dos intervalos de píxeis das imagens editadas em uma cópia do `.cg` original.
Sem novas imagens, sem mudanças de dimensão, sem reescrita de tabelas.
**Motivo.** O arquivo original pode ser validado byte a byte: com zero edições a saída é igual à entrada; com edições, apenas
os bytes de píxeis alterados diferem (auditado: edição de 2 píxeis → 2 bytes alterados em cada personagem original).
**Consequência.** Todos os personagens originais são `inPlaceSafe`; qualquer arquivo com intervalos sobrepostos/fora dos limites, `copyFlag != 0`
ou outras codificações é catalogado e nunca é gravado.

## TD-04: Trabalhar apenas com imagens de intervalo inline 8bpp `typeId == 0`
**Decisão.** Restringir a edição a `bpp == 8`, `typeId == 0`, `copyFlag == 0`, intervalos inline dentro do arquivo sem
sobreposições. Todo o resto é reportado como não suportado.
**Motivo.** Outras codificações não foram observadas nos arquivos de personagens originais (0 não suportados em 28 personagens) e precisariam de
uma especificação de formato para gravar com segurança.

## TD-05: Intervalos esparsos são uma máscara rígida
**Decisão.** Píxeis fora dos retângulos de alinhamento de uma imagem são implicitamente transparentes (índice 0) e não podem ser
gravados. `CgFile::writeImage` rejeita qualquer píxel não zero fora dos intervalos; `Project::importSpriteImage` valida com
`writeImage` antes de registrar uma edição.
**Motivo.** Esses píxeis não têm armazenamento no `.cg`; descartá-los silenciosamente corromperia edições e quebraria as garantias de
round-trip.
**Consequência.** A arte deve caber nos retângulos de alinhamento armazenados de cada pose revisada; edições que pintariam
fora deles são rejeitadas.

## TD-06: GTK 3 e Win32/GDI como frontends desktop
**Decisão.** O Linux usa GTK 3 (pkg-config `gtk+-3.0`); o Windows usa Win32/GDI com subsistema `WIN32`. Ambos ficam sobre o
`EditorModel` compartilhado.
**Motivo.** Os headers de desenvolvimento do Qt 6 Widgets não estavam disponíveis no ambiente; o GTK 3 estava presente e o Win32 não precisa de
dependência externa. A UI deve funcionar nas duas famílias de alvo.
**Consequência.** Os frontends são arquivos específicos de plataforma (`GtkEditor.cpp`, `Win32Editor.cpp`) sem alegações de paridade de recursos
além do que cada um implementa.

## TD-07: Layout do pacote de variação e paletas geradas separadas
**Decisão.** Construir pacotes como `<outputRoot>/<CharacterFolder>/<VariantName>/` contendo `manifest.json`,
`sprites/chrNNN.cg` e `palette.pal` opcional (manifesto formato 2, tipo `uni2-sprite-variant`, SHA-256/tamanho por
ativo, sprites editados como metadados `{id, width, height}`, informações de paleta e flags de segurança; pré-visualizações PNG
legadas formato 1 continuam legíveis). Se o projeto carregar templates originais opcionais `csel`/`ava`, edições correspondentes também são derivadas em
`sprites/csel_chrNNN.cg` (`data/_csel/csel_chrNNN.cg`) e `sprites/ava_chrNNN.cg`
(`grpdat/Network/new/avater/ava_chrNNN.cg`), preservando imagens do template sem edições de batalha correspondentes; o primeiro
ativo é sempre o arquivo de batalha, cada tipo de alvo pode aparecer no máximo uma vez, e o formato legado 1 continua
somente de batalha. Pacotes instalados ficam em `UNI2-IM/Packs/ModSprites/<Character>/<Variation>/`, enquanto cada variação válida
recebe uma paleta selecionável gerada em `UNI2-IM/Palettes/<Character>/<Variation>.pal`.
**Motivo.** Pastas de topo em `Packs/` são packs de override de arquivos indexados pelo UNI2-IM (`ModPacks::IndexPack` /
`FileIndex::Walk`) e são apenas de metadados; o add-on carrega arquivos de pacote validados diretamente na memória para a
batalha em vez de instalá-los em `Mods/`. Manter pacotes em `Packs/ModSprites` evita misturar pastas de variação na lista de paletas que o UNI2-IM lê de `Palettes/`,
enquanto um `.pal` contado gerado de 1176 bytes (nome no trailer
= pasta da variação, linha de cor vinda do `palette.pal` do pacote ou da paleta embutida do `.cg` com índice 0
normalizado) é diretamente selecionável no menu normal de paletas do jogo. O montador nunca emite PNGs sob nenhuma das
raízes e rejeita destinos duplicados sem diferenciar maiúsculas/minúsculas.
**Consequência.** O `.cg` tem ~30–143 MB por pacote; esse é o custo de uma variação instalável autocontida. O formato
2 remove a carga de PNGs por variação (até ~3.7 MB / 600–620 PNGs nas amostras legadas inspecionadas) e mantém a
validação estrita: o formato 2 rejeita arquivos `.png` e campos desconhecidos de sprites, enquanto o formato legado 1 mantém o hash/decode/round-trip de píxeis dos PNGs.
Arquivos `csel`/`ava` opcionais são validados com as mesmas checagens de hash/tamanho/alvo/metadados de sprites; o add-on
atual nunca materializa esses arquivos (nem nenhum `.cg`) em `Mods/`, então prévias de seleção de personagem e
lobby permanecem originais. O add-on nunca sobrescreve arquivos `.pal` não relacionados: bytes idênticos são adotados,
paletas gerenciadas anteriormente são atualizadas somente se o hash ainda coincide com `state.json`, e qualquer outra colisão
bloqueia aquele pacote e preserva o arquivo.

## TD-08: Integração com o UNI2-IM por add-on híbrido (API v7 + UI Lua) e hooks locais de seleção
**Decisão.** Distribuir `addon.ini` + `menu.lua` + `Uni2ModSpritesAddon.dll` como add-on híbrido em
`UNI2-IM/Addons/Uni2-ModSprites-Addon/`, usando a API pública de add-on v7 do UNI2-IM (`UNI2_AddonInit` /
`UNI2_AddonShutdown`) e a API de UI Lua. A janela Lua é uma visão somente leitura de status/diagnósticos, não um seletor; a ativação de sprites
é ligada à seleção local de paleta no jogo por hooks inline em runtime mais fallback de polling,
e a variação selecionada é renderizada somente em batalha trocando o proprietário da paleta em memória (veja TD-18/TD-19).
**Motivo.** O requisito é um add-on funcional com seleção de paleta no jogo em menus, seleção de personagem, lobby
e partidas, não uma build modificada do UNI2-IM nem configuração editada à mão. A API nativa fornece `modRootDir`,
log, toasts, configurações (`Addon.<Id>`) e callback de frame do host; a API Lua desenha a janela **Sprite Variations — Status**
nos cartões do launcher `F1 -> Mod` usando `catalog.json` e `status.json`. Manter validação, geração de paletas
e carregamento dos arquivos de batalha no código nativo preserva o núcleo testável e evita expor escritas de arquivo ao
script.
**Consequência.** Na inicialização/aplicação o add-on nativo varre `UNI2-IM/Packs/ModSprites/<Character>/<Variation>/`,
valida manifestos Type B e hashes SHA-256, grava `catalog.json` (formato 2, incluindo candidatos inválidos e
o problema deles) e gera/atualiza paletas selecionáveis em `UNI2-IM/Palettes/<Character>/`. Hooks em runtime em
`PaletteChoice::Apply`, `RememberFor`, `ForgetFor` e `ColourSlotMemory::Remember` (fastcall `PendingApply{valid,chara,file}` por jogador
/ escolha por lado) mais um fallback de polling de INI/worn capturam a escolha local de paleta.
Somente quando ela coincide com uma paleta gerada pronta (por arquivo/raiz, pasta/nome/id da variação ou rótulo) a
variação se torna ativa para aquele lado; instalar um pacote sozinho nunca o ativa, e a configuração legada `Variation`
é ignorada (`variationSelector` permanece para ferramentas/testes). Nenhum override `.cg` é instalado em
`UNI2-IM/Mods/`: os arquivos de batalha selecionados são pré-carregados e verificados por hash pelo worker, e em batalha o
hook de proprietário de paleta substitui um proprietário sombra para o lado correspondente (veja TD-18). Escolhas stock, estrangeiras, vazias
ou limpas mantêm o arquivo original. Segurança online: somente o lado local (0/1) pode ativar uma variação; lados desconhecidos ou
espectadores não ativam nada e não há fallback de INI online; hooks de `BuildLocal` e `Publish` do lobby
suprimem paletas geradas do compartilhamento de paleta/lobby de saída. O formato de estado 2 mantém sua forma: `files[]` lista apenas
overrides legados gerenciados em `Mods` aguardando limpeza verificada por hash, e `palettes[]` registra paletas geradas
mais metadados de batalha opcionais (`battleTarget`, `battleSource`, `battleSha256`, `battleSize`, `active`). O estado formato 1
e estados formato 2 mais antigos são migrados com remoção verificada por hash de overrides `.cg`/`.pal` legados gerenciados em `Mods`.
Arquivos não gerenciados e paletas em colisão nunca são sobrescritos nem removidos. O menu grava `Enabled`,
`apply.request`, `rescan.request` e `diagnostics.request`; a thread de trabalho nativa trata requisições, leituras de INI,
apply, atualizações de catálogo/status e pré-carregamento de batalha (~250 ms de espera, acordada por hooks/mudanças de cena), enquanto `OnFrame`
publica um snapshot leve e drena mensagens/diagnósticos na thread do jogo. Como `Entry = menu.lua` é carregado antes da DLL,
o script é coberto por teste de contrato com stub de host, `luac -p` e checagens do repositório.
Testes unitários/contrato/smoke e verificação estática PE com MinGW passam; comportamento dos hooks, captura de paleta no jogo, renderização com proprietário de paleta sombra, supressão
online e Diagnostics dentro do jogo real continuam pendentes de verificação
manual.

## TD-09: MCP implementado em C++ sobre stdio, sem ferramenta de shell
**Decisão.** Os servidores MCP são binários C++ usando o mesmo núcleo e um transporte JSON-RPC 2.0 sobre stdio que suporta tanto
JSON delimitado por quebras de linha quanto enquadramento `Content-Length`, com validação de schema na entrada e na saída e um log de auditoria.
**Motivo.** Mantém uma única implementação (sem parsers duplicados), funciona headless no Linux e no Windows, evita
acesso arbitrário ao shell e permite binários específicos de domínio para clientes de privilégio mínimo.
**Consequência.** 51 ferramentas em 11 domínios; os schemas são exportados com `uni2-mcp --dump-schemas`; ferramentas de gravação validam
alvos e exigem flags de confirmação explícitas para instalações/sobrescritas.

## TD-10: Automação Lua é opcional e somente leitura
**Decisão.** Embutir Lua 5.4 com uma sandbox que expõe `log`, `fail`, `app.project`, `app.sprites`, `app.edited`,
`app.palette`, `app.sprite_stats`; remover `os`, `io`, `package`, `debug`, `require`, `load`, `dofile`, etc.; impor
limites de memória e de instruções.
**Motivo.** Scripts servem para inspeção/relatórios, não para gravar arquivos do jogo ou do projeto. As gravações do núcleo permanecem em APIs C++
tipadas com validação.

## TD-11: Log de auditoria MCP e diretório de estado
**Decisão.** O estado fica em `$UNI2_SPRITE_STATE_DIR`, senão `~/.local/state/uni2-sprite-editor` (Linux) ou
`%LOCALAPPDATA%/uni2-sprite-editor` (Windows). O log de auditoria usa por padrão `$UNI2_MCP_AUDIT_LOG` ou
`<stateDir>/mcp-audit.jsonl`; `--no-audit` / `--audit-log ""` o desativa. `script_text` é redigido (comprimento + SHA-256).
**Motivo.** Variações instaladas devem ser copiadas para backup fora da árvore do jogo; uma trilha de auditoria previsível é útil para a segurança dos agentes.
A redação evita copiar corpos de script para os logs.

## TD-12: Um núcleo, CLI JSON headless e códigos de saída consistentes
**Decisão.** Os comandos da CLI suportam `--json` e retornam 0 em sucesso, 1 em falha de comando/validação, 2 em erro de uso.
A auditoria roda por personagem em um projeto descartável e não grava nada na pasta de ativos de origem.
**Motivo.** Agentes de IA e CI precisam de resultados determinísticos e legíveis por máquina com a mesma semântica das ferramentas MCP.

## TD-13: Fixtures sintéticos no repositório
**Decisão.** Testes unitários/integração/MCP usam fixtures sintéticos gerados `.cg/.pal/.pat/.ha6` sob
`tests/fixtures/synthetic`; testes de personagens reais rodam apenas contra arquivos fora do repositório.
**Motivo.** Dados proprietários do jogo não podem ser commitados.

## TD-14: Cross-build para Windows com MinGW i686 (sem Wine)
**Decisão.** Fornecer `cmake/toolchain-mingw-i686.cmake` para compilação cruzada de binários PE32 do Windows, linkando estaticamente
`libgcc` e `libstdc++` (`-static-libgcc -static-libstdc++`), com GUI ON e testes OFF.
**Motivo.** Não havia toolchain MSVC de 32 bits nem Wine disponíveis; headers/libs MinGW estavam disponíveis e produziram executáveis PE32
funcionais. A execução em runtime no Windows ainda não foi verificada.

## TD-15: Bundles de sprites editáveis e importação direta da pasta do jogo
**Decisão.** Fornecer um bundle portátil (`directory`, `.zip`, `.tar`, `.tar.gz`/`.tgz`) contendo `manifest.json`,
PNGs indexados de 8 bits e paleta personalizada opcional, mais descoberta somente leitura da pasta do jogo e importação para um novo projeto.
**Motivo.** Os usuários precisam mover sprites editáveis para outra máquina/editor e trazê-los de volta, ou começar de um
jogo instalado sem copiar manualmente os arquivos do personagem; um manifesto com hashes e um bundle validado em memória
mantém os mesmos invariantes de segurança da importação de PNG único.
**Consequência.** Leitores de arquivo aplicam descompressão limitada, rejeitam traversal/caminhos absolutos, duplicatas,
symlinks, criptografia, compressão não suportada, ZIP64 e gzip malformado; a importação do bundle valida cada entrada e
testa cada PNG com `CgFile::writeImage` antes de gravar edições de forma transacional (rollback em falha) e exige
flags explícitas de sobrescrita/confirmação para saídas ou edições existentes. Um `palette/palette.pal` declarado é autoritativo; senão,
diferenças consistentes em índices usados nas tabelas PLTE dos PNGs indexados são capturadas quando a paleta do projeto é stock.
Uma paleta declarada ou capturada troca a paleta do projeto (`paletteApplied` /
`palette_applied`; os PNGs editados normalizados carregam a paleta alvo), enquanto divergências/inconsistências são rejeitadas
como `palette_mismatch` / `palette_inconsistent`. Bundles não carregam payloads `.cg`, `.ha6` ou `.pat`.

## TD-16: Validação somente leitura por sprite de bundle antes da importação
**Decisão.** `uni2-sprite bundle validate` / MCP `bundle_validate` validam um bundle contra um projeto com as
mesmas regras da importação, sem gravar nada (`writesPerformed` / `writes_performed = false`), e relatam todos os
problemas de bundle, manifesto, paleta e por sprite com medições (dimensões, tipo de cor/profundidade, diagnósticos
RGBA, contagem/coordenadas de píxeis fora dos spans, `changed_pixels` e resultado do teste de escrita no `.cg`).
**Motivo.** Usuários e agentes de IA precisam de uma lista auditável das regras exatas de PNG/manifesto/span e de
todos os problemas em uma única passagem para corrigir bundles antes da importação, em vez de descobrir uma falha por vez ou contornar verificações.
**Consequência.** A validação compartilha `validateBundle` e `CgFile::imageCoverage` com o caminho de importação; a mesma
pré-passagem de paleta roda antes do mapeamento RGBA (paleta declarada autoritativa, senão diferenças consistentes de PLTE indexado capturadas, com problemas `palette_mismatch` / `palette_inconsistent` nos sprites).
Divergências de tamanho/hash do manifesto são apenas avisos, enquanto erros RGBA/span/teste de escrita continuam bloqueantes.
A validação nunca modifica o projeto, o bundle ou arquivos do jogo, e a renderização no jogo permanece
fora do seu escopo.

## TD-17: Exportação genérica de diagnósticos de índices de paleta
**Decisão.** Fornecer um exportador de diagnósticos orientado a dados (`src/diagnostics/`, CLI `uni2-sprite diagnostics
export`, MCP `diagnostics_export`, botão **Diagnostics** do add-on) que funciona para todos os 28 personagens sem
tabelas por personagem.
**Motivo.** Usuários e agentes de IA precisam de evidência compacta, visual e legível por máquina de quais índices
de paleta cada sprite usa, e da linha de paleta por trás deles, para diagnosticar problemas de recoloração e
override de paleta sem scripts sob medida.
**Consequência.** O exportador lê um projeto ou pacote validado somente leitura, respeita os modos de paleta
`original`, `active`, `embedded` e `custom`, grava um `.pal` de diagnóstico contado, gráfico de índices usados,
visão geral dos sprites, máscaras 1-bit por índice, CSV de contagens de índices, `layout.json`, `manifest.json` e
README localizado fora da origem, e aplica guardas de sobrescrita com zip opcional. O add-on consome
`diagnostics.request` e exporta somente pasta sob seu diretório `diagnostics/` usando a paleta original em uma
thread de trabalho em segundo plano de baixa prioridade (uma exportação por vez, thread aguardada no encerramento,
conclusão registrada em log/toast a partir de `OnFrame`), então pressionar **Diagnostics** não trava o loop de
frames do jogo; o clique no menu e a capacidade de resposta dentro do jogo continuam pendentes de verificação manual.

## TD-18: Troca de sprite somente em batalha via proprietários de paleta sombra em memória
**Decisão.** Nunca instalar arquivos de variação `.cg` em `UNI2-IM/Mods/` nem alterar arquivos de seleção/lobby. Em
batalha, desviar (detour) o wrapper de proprietário de paleta do jogo na RVA `0xbf1b0` (`0x4bf1b0`, ECX = requisição de paleta) através da
API de hooks do host UNI2-IM. Quando o proprietário da requisição pertence ao slot de jogador 0/1 (resolvido via array de personagens em
`0xc65280`, stride `0xbc0`, tabela de paletas em `+0x660`, proprietário atual em `table+4`, personagem do lado em `+0x434`,
em cache por proprietário e limpo em mudança de cena) e a paleta ativa daquele lado coincide com uma variação pronta, substituir
durante a duração da chamada original um **proprietário de paleta sombra** construído a partir dos bytes validados do `.cg` de batalha do pacote
em memória com o próprio loader do jogo na RVA `0xa90d0` (ECX = bytes mapeados do `.cg`) e inicializador em
`0xa9aa0` (ECX = proprietário, EDX = 16 linhas de paleta, pilha = 16), usando a linha de paleta gerada para cada linha de descritor
e verificando os campos de textura do proprietário em `+0x15048`/`+0x15054`. Substituir o proprietário da requisição (`input[0]`) e
a chave de cache (`input[8]`) somente durante essa chamada; a chave é sintética (`>= 0x80000000`, alocada por variação/requisição
e persistida em `ShadowOwnerRecord::syntheticKeys` entre atualizações) para que o cache do wrapper de paleta do jogo não misture
o wrapper da variação com paletas stock. `PaletteRequestSave` restaura o proprietário/chave originais antes de retornar, para que
`PaletteOwnerProbe`/`PalettePaint`/`PaletteSeat` continuem usando o proprietário original. Proprietários sombra são preparados um por
frame durante a cena 15 (`kSceneRoomBattleStart`, a transição VS/carregamento) e recorrem à criação preguiçosa no hook;
falhas são capturadas, registradas em `status.json` e recorrem ao proprietário original.
**Motivo.** A abordagem antiga (copiar o `.cg` da variação selecionada sobre `Mods/data/chrNNN/chrNNN.cg`) fazia o sprite modificado
aparecer em todo lugar em que o arquivo é carregado (seleção de personagem, lobby, prévia do picker), aplicava-se aos dois jogadores
de uma partida espelhada e não conseguia representar P1/P2 usando variações diferentes de um mesmo personagem. Trocar o
proprietário de paleta em memória pertence a uma única instância de lado/personagem, funciona por requisição de desenho de batalha, deixa todos os
arquivos em disco intactos e mantém seleção/lobby com a arte original.
**Consequência.** O hook só age enquanto `isInMatch()` é verdadeiro e, online, somente para o lado local (`getLocalSide`
0/1); lados desconhecidos/espectadores e proprietários que não são jogadores incrementam `battle.unmatched` e chamam o original sem alterações.
Como o cache do wrapper do jogo tem chave proprietário + chave, uma chave sintética é necessária para evitar retornar um wrapper stock em cache;
o mapeamento sobrevive a atualizações da lista de variações no registro sombra. O `.cg` de batalha do pacote é
pré-carregado e verificado por SHA-256 pelo worker (bytes compartilhados liberados depois que o proprietário sombra existe), então o render
hook nunca realiza I/O de disco nem hashing no caminho comum. P1 e P2 usam slots de personagem e proprietários separados, então
dois lados do mesmo personagem podem ter cada um sua própria variação ativa. Isso está implementado e coberto por costuras unitárias/contratos de stub;
a renderização real dentro do jogo está **Em investigação**, pendente de verificação manual.

## TD-19: Um único worker em segundo plano é dono de toda a E/S e trabalho de CPU do add-on
**Decisão.** Mover toda a E/S de arquivos e o trabalho pesado de CPU do add-on para fora da thread do jogo, em um único `WorkerThreadProc` iniciado
por `UNI2_AddonInit` em `THREAD_PRIORITY_BELOW_NORMAL` e acordado por um evento auto-reset (`workerWake`, espera de 250 ms).
O worker trata `apply.request`/`rescan.request`, leituras de INI (`Data/Palettes.ini`, `Config/Palettes.ini`,
`Config/Mod.ini`), detecção offline de mudança de slot em INI, cálculo de seleção, `applyVariations`
(varredura/validação/geração de paleta/estado/catálogo), `refreshBattleVariants` (pré-carregamento + SHA-256 dos arquivos de batalha
selecionados) e gravações de `status.json`. `OnFrame` na thread do jogo apenas drena mensagens e resultados de diagnósticos
enfileirados, publica um `LiveSnapshot` leve (`online`, `inMatch`, `scene`, `localSide`, personagem e paleta vestida
por lado) sob um lock, acorda o worker em mudanças de cena/sinais de apply e executa a passagem de pré-criação de proprietários sombra da cena 15
(um proprietário por frame). Chamadas de log/toast do host devem permanecer na thread do jogo, então mensagens do worker são
enfileiradas (`AddonLog`/`AddonToast` detectam `workerThreadId == GetCurrentThreadId()`) e drenadas por `OnFrame`.
`UNI2_AddonInit` não realiza trabalho pesado síncrono; o shutdown para/junta o worker antes de desabilitar hooks, drena
mensagens, aguarda qualquer thread de exportação de diagnósticos, realiza limpeza verificada por hash de overrides legados gerenciados e
então libera o estado de runtime.
**Motivo.** Validação/SHA-256 de arquivos de 30–143 MB, polling de INI e gravações de paleta no callback de frame causavam
engasgos; um único worker escritor também serializa transições de estado e mantém o hook de renderização livre de locks no caminho comum
(o hook apenas lê proprietários/variações em cache e libera `battleLock` enquanto cria um proprietário sombra).
**Consequência.** O loop de frames do jogo nunca espera por E/S de disco, hashing de arquivo ou gravações de catálogo/status. O
snapshot passado ao worker é uma cópia, então leituras de memória do host permanecem na thread do jogo; a captura de requisições de diagnósticos
acontece no worker e a execução em uma thread de diagnósticos separada de baixa prioridade (uma exportação por vez,
aguardada no shutdown). O comportamento não bloqueante em runtime dentro do jogo real ainda está **Em investigação**.