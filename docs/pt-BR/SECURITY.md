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
3. **Os pacotes de variação são restritos a uma lista de permissão e os pacotes atuais não têm PNG.** Pacotes formato 2
   podem conter apenas `manifest.json`, `palette.pal` opcional e `sprites/chrNNN.cg`; qualquer `.png` ou arquivo extra é
   rejeitado. Pacotes legados formato 1 podem conter adicionalmente apenas os `sprites/*.png` editados declarados pelo
   manifesto. O único destino permitido é `data/chrNNN/chrNNN.cg`; destinos `.pat` são rejeitados.
   As flags de segurança devem declarar `gameplayDataModified=false`, `ha6Modified=false`, `scriptFilesModified=false`,
   `allowedTargetsOnly=true`. Caminhos relativos são verificados quanto a travessia/caminhos absolutos/nomes reservados do Windows;
   tamanhos e hashes SHA-256 são verificados; o `.cg` reconstruído é analisado novamente e IDs/dimensões de sprites do formato 2
   devem corresponder aos slots de imagem. O formato legado 1 também verifica hash/decode e round-trip de píxeis de cada PNG
   declarado. Uma paleta opcional do manifesto deve ser exatamente `palette.pal`, corresponder ao tamanho/SHA-256 declarados e
   analisar como `.pal`.
4. **Guardas de escrita no MCP.** `reconstruct_build` recusa caminhos de saída em `original/`, `data/chrNNN` e `.ha6`/`.pat`,
   e exige sobrescrita explícita e confirmação. `variation_install` e `variation_restore_backup` exigem
   `confirm=true` e operam apenas em `<UNI2-IM>/Palettes/`; uma sobrescrita cria primeiro um backup em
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
6. **Sem injeção no processo do jogo ou patch de memória.** A cadeia de ferramentas produz arquivos (variantes `.cg` e
   paletas `.pal`) e um add-on híbrido do UNI2-IM compilado de `src/addon/` contra a API pública de add-on v7 e a
   API de UI Lua (`addon.ini`, `menu.lua`, `Uni2ModSpritesAddon.dll`). Ele nunca aplica patches em binários do UNI2-IM
   nem injeta no processo do jogo. A DLL nativa valida pacotes, grava `catalog.json`, copia o `.cg` de um pacote
   validado para `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` e, quando o pacote declara uma paleta válida, sintetiza e
   instala `UNI2-IM/Mods/data/chrNNN/chrNNN.pal` atomicamente com ele (nunca paletas `_csel`/`_coloredit`), e
   registra os overrides `.cg`/`.pal` gerenciados em `state.json`, para nunca sobrescrever nem remover arquivos não
   gerenciados pré-existentes (um `.cg` ou `.pal` não gerenciado bloqueia o par). Ele também consome
   `diagnostics.request` e grava diagnósticos apenas sob sua própria pasta `diagnostics/`, gerando-os em uma thread
   de trabalho em segundo plano de baixa prioridade (sem callbacks do host na thread; uma exportação por vez). O script Lua apenas lê
   `catalog.json`/`state.json`, grava as configurações do add-on pela API do host e cria arquivos de sinal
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
