> Documento em português (pt-BR). A versão canônica em inglês está em [../SECURITY.md](../SECURITY.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Modelo de Segurança e Proteção

A ferramenta edita arquivos reais dentro de pastas adjacentes ao jogo. A segurança é aplicada pelo núcleo, pela CLI, pelos servidores
MCP e pela montagem do Mod, e não apenas pela disciplina do usuário.

## Invariantes de segurança

1. **Os arquivos de origem são somente leitura.** `project create` copia os originais para o projeto e registra hashes SHA-256;
   a pasta de origem nunca é um destino de gravação. O carregamento do projeto e `validate` recalculam os hashes de `original/` e
   falham em caso de adulteração.
2. **A pasta do jogo nunca é um destino de gravação do núcleo.** O núcleo se recusa a gravar saídas `.cg` reconstruídas em
   caminhos `data/chrNNN`, pastas `original/`, arquivos `.ha6` ou `.pat`. Apenas caminhos de pacote explícitos e validados,
   caminhos de projeto ou destinos de instalação são gravados.
3. **Os pacotes de variação são restritos a uma lista de permissão.** Pacotes formato 2 podem conter apenas
   `manifest.json`, `palette.pal` opcional e assets em `sprites/`; qualquer `.png` ou arquivo extra é rejeitado. Pacotes legados
   formato 1 podem conter adicionalmente apenas os arquivos `sprites/*.png` editados declarados pelo manifesto. Os destinos
   permitidos são `data/chrNNN/chrNNN.cg` (obrigatório, primeiro asset), `data/_csel/csel_chrNNN.cg` e
   `grpdat/Network/new/avater/ava_chrNNN.cg` (opcional, no máximo um asset por tipo); `.pat`, `.ha6` e qualquer outro destino
   são rejeitados. As flags de segurança devem declarar `gameplayDataModified=false`, `ha6Modified=false`,
   `scriptFilesModified=false`, `allowedTargetsOnly=true`. Caminhos relativos são verificados quanto a travessia/caminhos
   absolutos/nomes reservados do Windows; tamanhos e hashes SHA-256 são verificados novamente antes de o arquivo ser usado; o
   `.cg` reconstruído é analisado novamente e IDs/dimensões de sprites do formato 2 devem corresponder aos slots de imagem. O
   formato legado 1 também verifica hash/decode e round-trip de pixels de cada PNG declarado. Uma paleta opcional do manifesto
   deve ser exatamente `palette.pal`, corresponder ao tamanho/SHA-256 declarados e analisar como `.pal`.
4. **Guardas de escrita no MCP.** `reconstruct_build` recusa caminhos de saída em `original/`, `data/chrNNN` e `.ha6`/`.pat`,
   e exige sobrescrita explícita e confirmação. `variation_install` e `variation_restore_backup` exigem
   `confirm=true` e operam apenas em `<UNI2-IM>/Packs/ModSprites/`; uma sobrescrita cria primeiro um backup em
   `<stateDir>/backups/<timestamp>/<Character>/<Name>`. `variation_restore_backup` restaura apenas esses
   backups. `game_import_character` cria um projeto novo/vazio fora da raiz do jogo e nunca grava arquivos do jogo;
   `bundle_validate` verifica arquivos, manifestos, paletas e cada sprite somente leitura (`writes_performed=false`);
   `bundle_export`/`bundle_import` recusam caminhos do jogo e `original/`, validam entradas de arquivo e PNGs antes de
   gravar, suportam prévia dry-run e exigem flags explícitas de sobrescrita mais confirmação antes de substituir saídas de
   bundle ou edições salvas existentes; a importação aplica um `palette/palette.pal` declarado ou uma paleta consistente
   capturada dos PNGs indexados nos índices usados (com rollback se a gravação da paleta falhar) e rejeita divergências
   como `palette_mismatch` / `palette_inconsistent`. `diagnostics_export` lê um projeto ou pacote validado somente
   leitura e grava arquivos apenas em sua pasta/zip de saída explícita fora da origem e de caminhos `data/chrNNN` do
   jogo, recusando sobrescrita de saída não vazia sem confirmação. Leitores de bundle aplicam limites de
   entradas/tamanho e rejeitam traversal, duplicatas, symlinks, criptografia, compressão não suportada, ZIP64, CRCs
   inválidos e gzip malformado/multi-membro.
5. **Sem ferramenta de shell, sem execução de código arbitrário no MCP.** A sandbox de automação Lua remove `os`, `io`,
   `package`, `debug`, `require`, `load`, `dofile`, etc.; impõe um limite de memória e um orçamento de instruções; é
   somente leitura (sem gravações, sem inicialização de processos, sem rede). Erros de execução/sandbox se tornam resultados estruturados, não
   travamentos.
6. **Sem patch em disco do UNI2-IM ou injetor externo.** A cadeia de ferramentas produz arquivos (variantes `.cg` e
   paletas `.pal`) e um add-on híbrido do UNI2-IM compilado de `src/addon/` contra a API pública de add-on v7 e a
   API de UI Lua (`addon.ini`, `menu.lua`, `Uni2ModSpritesAddon.dll`), carregado pelo próprio host de add-ons do
   UNI2-IM. Ele nunca modifica binários do UNI2-IM em disco nem inicia um injetor externo. Em runtime a DLL nativa
   instala hooks inline no processo, verificados por assinatura, no caminho de seleção de paleta
   (`PaletteChoice::Apply`, `RememberFor`, `ForgetFor`, `ColourSlotMemory::Remember`) e nos caminhos de publicação
   online de paleta/lobby (`BuildLocal`, `Publish` do lobby), além do hook de instância do host no wrapper de
   palette-owner de batalha do jogo (RVA `0xbf1b0`), com fallback de polling de INI/worn; falhas de hook são reportadas
   (incluindo `hooks.battleOwner` e `battle.variants[].error` em `status.json`) e nunca derrubam o host. Sua única thread
   de trabalho em segundo plano (orientada a eventos, prioridade abaixo do normal, aguardada no encerramento) varre e
   valida `UNI2-IM/Packs/ModSprites/`, grava `catalog.json`/`state.json`/`status.json`, gera arquivos
   `UNI2-IM/Palettes/<Character>/<Variation>.pal` selecionáveis a partir de paletas de pacotes validadas ou do fallback
   embutido do `.cg` (formato contado de 1176 bytes; arquivos idênticos são adotados, colisões com `.pal`
   não relacionado/modificado bloqueiam aquele pacote e são preservadas), e pré-carrega/verifica com SHA-256 arquivos de
   batalha selecionados. Nunca grava arquivos `.cg`/`.pal` em `Mods/` nem materializa assets `csel`/`ava`; em batalha
   troca o palette owner em memória (shadow owner criado através do próprio loader `0xa90d0` e inicializador `0xa9aa0`
   do jogo a partir do arquivo de pacote validado, chave de cache sintética restaurada após a chamada) somente para o slot
   de jogador 0/1 enquanto aquele lado usa uma paleta gerada pronta. Nunca grava paletas `_csel`/`_coloredit`, mantém
   registros de paletas geradas mais metadados de batalha em `state.json` formato 2, remove apenas overrides legados
   gerenciados em `Mods/` verificados por hash durante migração/aplicação/encerramento, e nunca sobrescreve nem remove
   arquivos não gerenciados pré-existentes. Segurança online: somente o lado local (0/1) pode ativar uma variação; paletas
   geradas são suprimidas de pacotes de paleta de saída e publicações de avatar de lobby, então paletas/sprites permanecem
   locais. Ele também consome `diagnostics.request` e grava diagnósticos apenas sob sua própria pasta `diagnostics/`,
   gerando-os em uma thread separada de baixa prioridade (sem callbacks do host a partir de threads de trabalho; uma
   exportação por vez). O script Lua apenas lê `catalog.json`/`status.json` e o estado de seleção local, grava a
   configuração `Enabled` do add-on pela API do host e cria arquivos de sinal
   `apply.request`/`rescan.request`/`diagnostics.request`; ele não grava arquivos `.cg`/`.pal` nem executa comandos
   externos.

## O que ainda pode dar errado

- **Pacotes maliciosos**: qualquer pessoa pode construir um `.cg` com estrutura válida, mas com arte indesejada, ou um
  `palette.pal` personalizado que recolore o personagem. Instale apenas pacotes em que você confia.
- **Exportações de diagnósticos**: pastas/zips de diagnósticos contêm renders derivados de sprites e índices de
  paleta de conteúdo do jogo. Mantenha-os fora do repositório e compartilhe-os deliberadamente.
- **Binários de add-on de terceiros**: os releases do Mod incluem `Uni2ModSpritesAddon.dll` e `menu.lua` de
  `src/addon/`; verifique o `SHA256SUMS.txt` do release. Não use DLLs/scripts de fontes desconhecidas. O próprio
  UNI2-IM não é incluído.
- **Permissões de arquivo locais**: a CLI/editor grava onde você apontar `--out`/`--project`. Use pastas de saída
  dedicadas e mantenha backups da pasta `UNI2-IM/` do jogo antes de instalar qualquer coisa.
- **Divergência da API de add-on**: o add-on tem como alvo a API de add-on v7 do UNI2-IM. Se o UNI2-IM mudar ou rejeitar
  a versão da API, o host ignora o add-on; verifique o log do UNI2-IM após atualizar o UNI2-IM.

## Segredos, privacidade e tratamento de dados

- A ferramenta não tem código de rede, telemetria nem contas.
- Os logs de auditoria do MCP armazenam nome da ferramenta, carimbo de data/hora, indicador de sucesso e resumo dos argumentos; `script_text` é redigido
  (comprimento + SHA-256). Os logs ficam em `$UNI2_SPRITE_STATE_DIR` (padrão `~/.local/state/Uni2-ModSprites-Addon` no
  Linux, `%LOCALAPPDATA%/Uni2-ModSprites-Addon` no Windows) ou em `$UNI2_MCP_AUDIT_LOG`. Desative com `--no-audit`
  ou `--audit-log ""`.
- Nunca coloque credenciais ou chaves de API em arquivos de projeto, configurações MCP commitadas aqui ou prompts.

## Relatando uma vulnerabilidade

Entre em contato com o mantenedor **MrWest** em particular. Inclua passos de reprodução e arquivos afetados; não anexe
binários do jogo.

## Higiene do repositório

`.gitignore` exclui arquivos de jogo, builds, binários, pacotes e conteúdos de inbox. A CI executa `tools/check_repo.py`,
que rejeita arquivos de jogo `.cg/.pat/.ha6/.pal`, binários, arquivos grandes e conteúdos inesperados de pacotes no
repositório. Os artefatos de release são compilados pelo GitHub Actions a partir do código-fonte; nenhum asset de jogo é enviado.
