> Documento em português (pt-BR). A versão canônica em inglês está em [../PALETTE_INTEGRATION.md](../PALETTE_INTEGRATION.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Paletas e Integração com o UNI2-IM

Este documento cobre as primitivas de paleta que existem hoje e como o **Uni2-ModSprites-Addon** integra variações
de sprites ao [UNI2-IM (UNI2-Improvement-Mod)](https://github.com/Zanaylo/UNI2-Improvement-Mod). Um estúdio
completo de edição de paletas (PAL Color Studio) é um módulo separado planejado; veja [ROADMAP.md](ROADMAP.md).

## Formatos de paleta

| Arquivo | Estrutura | Usado por |
|---|---|---|
| `chrNNN.pal` (original) | cabeçalho de 16 bytes + 130 linhas × 256 cores × 4 bytes (133136 bytes) | paletas originais do jogo; a linha 0 é a paleta padrão de pré-visualização |
| `.pal` de 1024 bytes | 256 entradas RGBA (+ bloco de metadados nas paletas do UNI2-IM) | paletas personalizadas em `UNI2-IM/Palettes/<Character>/`; paleta do projeto |
| Paletas embutidas no `.cg` | oito paletas de 1024 bytes no offset `0x14`, B,G,R,A | paleta de pré-visualização de fallback |

O índice 0 é sempre transparente (o byte alfa nas paletas originais não é usado como transparência de sprite).

### Comandos de paleta do projeto

- CLI: `uni2-sprite palette set --project DIR --pal FILE.pal`, `palette reset`, `palette info`.
- MCP: `palette_write_custom` (grava uma paleta de 1024 bytes no projeto), `palette_set_project` (anexa e usa
  nas pré-visualizações), `palette_clear_project`, `palette_project_info`.
- Pré-visualizações renderizadas via CLI/MCP/editor usam a paleta personalizada se anexada, senão a linha 0
  original, senão a paleta embutida no `.cg`.

## Variações Type B e o add-on nativo

Um pacote Type B (veja [FORMAT_SUPPORT.md](FORMAT_SUPPORT.md)) é uma pasta dentro de `Palettes/<CharacterFolder>/`:

```
UNI2-IM/Palettes/<CharacterFolder>/<VariationName>/
  manifest.json
  sprites/chrNNN.cg
  palette.pal (opcional)
```

Os pacotes atuais usam manifesto formato 2. Pacotes legados formato 1 com pré-visualizações
`sprites/NNNN.png` editadas continuam legíveis pela validação e podem ser migrados com `tools/assemble_mod.py`,
que grava apenas `manifest.json`, o `.cg` e o `palette.pal` opcional em `Palettes`.

### Add-on do UNI2-IM (`Uni2-ModSprites-Addon`)

O projeto inclui um add-on híbrido para a API de add-on v7 e a API de UI Lua do UNI2-IM, instalado em
`UNI2-IM/Addons/Uni2-ModSprites-Addon/`:

- `addon.ini` — manifesto com `Id = uni2-modsprites-addon`, `Entry = menu.lua`,
  `Native = Uni2ModSpritesAddon.dll`, e as configurações `Enabled` (toggle, padrão `true`) e `Variation` (seletor
  de texto, padrão vazio) na seção `Addon.uni2-modsprites-addon`.
- `menu.lua` — companion de UI Lua carregado primeiro. Registra a janela **Sprite Variations** nos cartões do
  launcher `F1 -> Mod` do UNI2-IM, lista os pacotes de `catalog.json` por personagem (com o formato do manifesto
  de cada pacote e os candidatos inválidos com seu problema), mostra o marcador ativo de `state.json` e oferece **Usar** por variação, **Usar nenhuma
  (original)** por personagem, **Automático** / **Nenhuma** globais, o botão **Ativar variações de sprites** e
  **Atualizar pacotes**. Grava `Enabled` / `Variation` via `uni2.config` e cria `apply.request` /
  `rescan.request`; um botão **Diagnostics** por variação grava `diagnostics.request`. Nunca valida pacotes nem
  grava arquivos `.cg`/`.pal` por conta própria.
- `Uni2ModSpritesAddon.dll` — exporta `UNI2_AddonInit` e `UNI2_AddonShutdown`; nenhum hook do UNI2-IM ou patch do
  jogo é usado.

Na inicialização do jogo (`UNI2_AddonInit`) o add-on nativo:

1. Lê suas configurações do host do UNI2-IM (`Addon.uni2-modsprites-addon` / `Enabled`, `Variation`).
2. Varre `UNI2-IM/Palettes/<CharacterFolder>/<VariationFolder>/` com a mesma validação Type B usada pela CLI
   (manifesto `uni2-sprite-variant` formato 2, ou formato legado 1, personagem correspondente, flags de
   segurança `gameplayDataModified=false`, `ha6Modified=false`, `scriptFilesModified=false`,
   `allowedTargetsOnly=true`, alvo de asset `data/chrNNN/chrNNN.cg`, metadados de sprites compatíveis com os
   limites do `.cg`, caminhos relativos seguros, verificação de tamanho, SHA-256 verificado novamente antes de
   instalar; um `manifest.palette` opcional deve ter `path` exatamente `palette.pal`, tamanho e SHA-256 válidos e
   analisar com o parser `.pal`). Pacotes inválidos são registrados no log e mantidos em `catalog.json` com
   `valid=false` e o problema.
3. Escolhe pacotes por personagem:
   - Se `Variation` estiver vazio, o pacote de um personagem é aplicado automaticamente apenas quando existe
     **exatamente um** pacote válido para aquele personagem; múltiplos pacotes sem seletor geram um aviso e nenhum é
     aplicado. O valor explícito `none` não aplica variações.
   - Se `Variation` estiver definido, aceita seletores separados por vírgula/ponto e vírgula/pipe correspondendo a
     `<CharacterFolder>/<VariationFolder>`, `<CharacterFolder>/<manifest.id>`,
     `<CharacterFolder>/<manifest.name>`, `<chrNNN>/<...>`, ou uma pasta/ID/nome de variação único. Correspondências
     ambíguas são ignoradas com um aviso.
4. Grava `UNI2-IM/Addons/Uni2-ModSprites-Addon/catalog.json` (personagens, pastas/rótulos/ids de variação,
   validade, `manifestFormat` e `palette` / `paletteTarget`), usado por `menu.lua`, e materializa o `sprites/chrNNN.cg` de cada
   pacote selecionado em `UNI2-IM/Mods/data/chrNNN/chrNNN.cg`. Quando o pacote declara `palette.pal`, o add-on
   sintetiza uma paleta de jogo contada com 130 linhas (cabeçalho de 16 bytes `{0x0000ffff,1,0,130}` + 130 linhas
   idênticas com alpha 255, 133136 bytes) e a instala atomicamente junto com o `.cg` em
   `UNI2-IM/Mods/data/chrNNN/chrNNN.pal` (arquivo temporário + rename atômico), onde a camada de overrides de
   arquivos já existente do UNI2-IM o carrega. Apenas a paleta de batalha `data/chrNNN/chrNNN.pal` é
   sobrescrita; `_csel/chrNNN.pal` e `_coloredit/chrNNN.pal` nunca são gravadas. O alvo da paleta é derivado do
   alvo `.cg` trocando `.cg` por `.pal` e deve ser um alvo gerenciado; candidatos cujo alvo de paleta conflita com
   o alvo `.cg` ou `.pal` de outro candidato são ignorados.
5. Registra os arquivos gerenciados em `UNI2-IM/Addons/Uni2-ModSprites-Addon/state.json` (`target`, `sha256`,
   `size`, `variant`). Quando o add-on é desativado, um pacote é desmarcado/removido, ou seu manifesto muda, o
   add-on remove apenas arquivos `Mods/data/chrNNN/chrNNN.cg` / `.pal` que ele próprio instalou e cujo SHA-256
   atual ainda corresponde ao hash registrado (a remoção de paleta gerenciada registra `removed managed
   palette`). Arquivos `.cg` ou `.pal` não gerenciados pré-existentes nunca são sobrescritos ou removidos; um
   `.cg` ou `.pal` não gerenciado bloqueia o par inteiro (`skipped == 2`) com um aviso, e arquivos modificados
   fora do add-on são deixados intactos com um aviso.

Enquanto o jogo roda, o callback nativo `OnFrame` consulta `apply.request`, `rescan.request` e
`diagnostics.request` a cada ~400 ms e os consome: `apply` relê as configurações e reaplica as seleções
imediatamente; `rescan` regenera o catálogo e reaplica; `diagnostics.request` (`<selector>|<language>`) resolve o
seletor para um pacote válido e entrega a exportação a uma thread de trabalho em segundo plano de baixa prioridade.
A thread grava uma pasta genérica de diagnósticos em
`UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/` com `paletteMode=original` e nunca
chama APIs do host; `OnFrame` recolhe a conclusão na thread do jogo, registra o resultado ou erro no log, mostra um
toast e o arquivo de requisição já foi consumido quando a thread inicia. Só uma exportação roda por vez (uma nova
requisição é consumida e ignorada com um aviso) e a thread é aguardada no encerramento, então o loop de frames do
jogo nunca é bloqueado pela exportação de imagens/máscaras que leva vários segundos. O menu recarrega `state.json`
a cada ~250 ms para atualizar marcadores e contagem de overrides sem reiniciar o jogo.

### Comportamento e limites

- O add-on **não** adiciona entradas à lista **Palettes** do jogo do UNI2-IM. A seleção de variação é feita no
  menu **Sprite Variations** ou pelas configurações `Enabled` / `Variation` do add-on. Quando um pacote
  selecionado traz um `palette.pal` válido, o add-on também sobrescreve a paleta de batalha
  `Mods/data/chrNNN/chrNNN.pal` (paleta de jogo sintetizada de 130 linhas, instalada atomicamente com o `.cg`);
  paletas `_csel` e `_coloredit` ficam intactas, e um `.cg` ou `.pal` não gerenciado bloqueia o par. Cada
  variação válida também tem um botão **Diagnostics** que solicita uma exportação de diagnósticos em segundo plano
  na pasta `diagnostics/` do add-on sem bloquear o jogo.
- Mudar `Enabled` ou `Variation` pelo menu (ou editando as configurações) é detectado ao vivo pela consulta de
  requisições nativa e aplicado em cerca de um segundo; não é preciso reiniciar o jogo.
- Um `.cg` é carregado pelo jogo quando um personagem é carregado na seleção de personagens; mudanças de seleção
  aplicam-se no próximo carregamento de personagem, não no meio de uma partida, então recarregue o personagem se
  ele já estava carregado.
- O arquivo de sprites é por personagem (global), enquanto paletas normais são por jogador. Se P1 e P2 escolherem o
  mesmo personagem, ambos compartilham o `.cg` instalado; não é possível ativar duas variações de sprite diferentes
  de um personagem ao mesmo tempo.
- Apenas `Mods/data/chrNNN/chrNNN.cg` e, para pacotes com `palette.pal` válido, o `Mods/data/chrNNN/chrNNN.pal`
  sintetizado são instalados pelo add-on; `.ha6`, `.pat`, dados de gameplay e scripts não são tocados. Binários do
  UNI2-IM não são substituídos nem modificados por este projeto.
- `UNI2_AddonShutdown` deixa os overrides gerenciados instalados em `Mods/data` para que recarregar o add-on não
  mostre a arte original; eles são removidos na próxima aplicação ou inicialização quando desativados/desmarcados
  ou quando o pacote é removido.
- Como `addon.ini` declara `Entry = menu.lua`, o script Lua é carregado antes da DLL nativa; um erro de
  sintaxe/execução Lua impediria o carregamento da parte nativa. Contrato unitário, `luac -p` e
  `tools/check_repo.py` protegem o script.

### Instalação (manual, com backup)

Compile o add-on com o alvo CMake `uni2_modsprites_addon` (Win32) ou `tools/build_mod.ps1`, depois copie a pasta
preparada para uma instalação existente do UNI2-IM:

```text
UNI2-IM/Addons/Uni2-ModSprites-Addon/
  addon.ini
  menu.lua
  Uni2ModSpritesAddon.dll
```

Instale um pacote na mesma raiz do UNI2-IM com
`uni2-sprite package install --package <dir> --root <UNI2-IM>` ou o diálogo de instalação do editor (ambos exigem
uma raiz do UNI2-IM existente, gravam apenas em `UNI2-IM/Palettes/<Character>/<Variation>/` e nunca sobrescrevem
sem `--force`). Faça backup de `UNI2-IM/` antes de instalar conteúdo personalizado. Inicie o jogo, abra `F1 -> Mod
-> Sprite Variations` (ou defina `Enabled` / `Variation` em `UNI2-IM/Config/Mod.ini`) e escolha a variação; o
add-on aplica ao vivo. O mesmo menu tem **Diagnostics** por variação válida; as saídas vão para a pasta
`diagnostics/` do add-on.

### Status de verificação

| Verificação | Status |
|---|---|
| Teste unitário `addon_apply_variation` (Linux) | passou, cobrindo aplicação, idempotência, desativação/remoção, proteção de arquivos não gerenciados e comportamento de seletores |
| Teste unitário `addon_catalog_and_none_selector` (Linux) | passou, cobrindo a escrita de `catalog.json`, candidatos inválidos com problemas, seletor `none` e tratamento de requisições do menu |
| Teste unitário `addon_palette_override` (Linux) | passou, cobrindo validação de `manifest.palette`, síntese de `.pal` de 130 linhas, par atômico `.cg`+`.pal`, bloqueio por arquivo não gerenciado, conflitos de alvo e remoção de paleta gerenciada |
| Teste unitário `addon_diagnostics_export` (Linux) | passou, cobrindo leitura por `takeDiagnosticsRequest` (remoção de espaços do seletor, idioma padrão, exclusão da requisição), seletores desconhecidos, nomes de artefatos e README localizado em `diagnostics/` |
| Ligação da thread de trabalho Win32 (`AddonEntry.cpp`) | compilada em cross-build; tabela de importações verificada para `CreateThread`, `SetThreadPriority`, `WaitForSingleObject` e APIs de seção crítica. O comportamento sem travar dentro do jogo está **Em investigação** |
| Teste unitário `addon_menu_lua_contract` (Linux, stub de host Lua 5.4) | passou, cobrindo registro da janela, botões Usar/Nenhuma por personagem, Automático/Nenhuma, atualização, gravação do botão/requisição de Diagnostics e caminho de instalação/requisições |
| Checagem de sintaxe Lua (`luac -p src/addon/menu.lua`) | passou com Lua 5.4 |
| Smoke test materializando um pacote Type B em um layout descartável do UNI2-IM | passou (instalou `Mods/data/chrNNN/chrNNN.cg` e, com paleta, `.pal` sintetizado; SHA-256 correspondeu; segunda execução idempotente) |
| Cross-build MinGW i686 de `Uni2ModSpritesAddon.dll` + `tools/verify_addon.py` | passou (DLL PE32 i386, exporta `UNI2_AddonInit`, `UNI2_AddonShutdown`, importa apenas `KERNEL32.dll`/`msvcrt.dll`) |
| Compilação MSVC da DLL do add-on | executada pelo CI do Windows; não executada no ambiente de desenvolvimento Linux |
| Carregamento no host real do UNI2-IM, renderização em partida, captura de paleta e clique em Diagnostics do menu | não executado aqui (checklist manual em [MOD_BUILDING.md](MOD_BUILDING.md)); status **Em investigação** |

## PAL Color Studio planejado

O fluxo de paletas mais rico (biblioteca de paletas, editor de cores indexadas, pré-visualização ao vivo nos
sprites, variações automáticas, histórico/undo-redo, projetos de paleta, ferramentas MCP de paleta, Skills) está
especificado no prompt do módulo restante e ainda não está implementado além das primitivas acima. Veja
[ROADMAP.md](ROADMAP.md).
