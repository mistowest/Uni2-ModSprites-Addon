> Documento em português (pt-BR). A versão canônica em inglês está em [../AI_WORKFLOWS.md](../AI_WORKFLOWS.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Fluxos de trabalho de IA

Procedimentos ponta a ponta que um agente pode seguir com as ferramentas MCP. Cada um corresponde a uma Skill em
`skills/` e usa apenas ferramentas validadas por schema do núcleo compartilhado. As etapas de escrita e instalação exigem
aprovação explícita do usuário.

## Fluxo de trabalho 1 — Inspecionar um personagem antes de editar

**Objetivo:** entender os arquivos de um personagem e escolher sprites editáveis.

1. `knowledge_get_character` com `character_id` `chrNNN` (ou leia `characters/chrNNN-Name/`).
2. `character_list` para confirmar IDs e pastas; `character_inspect` na sua própria pasta de assets retorna tamanhos,
   SHA-256, contagens do catálogo e editabilidade.
3. `project_create` com `name`, `cg_path` (mais `pal_path`/`pat_path`/`ha6_path` se não forem inferidos dos arquivos
   irmãos) e um `project_dir` vazio. Alternativamente, chame `game_list_characters` em uma raiz local do jogo e
   `game_import_character` com `character_id`, um `source` opcional (rótulo ou caminho do candidato) e um
   `project_dir` vazio fora da raiz do jogo.
4. `sprite_list` com `editable_only=true` e filtros opcionais; `sprite_info` para limites, editabilidade, arquivos e
   usos de `.ha6`; `format_inspect_cg_image` para estrutura bruta e spans.
5. `sprite_render` com a paleta ativa para inspecionar visualmente um candidato.

**Cuidados:** copie apenas os originais; nunca aponte a saída para a pasta `data/chrNNN` do jogo.

## Fluxo de trabalho 2 — Editar um sprite e reconstruir

1. `sprite_export_png` (`indexed=true`) para `work/NNNN.png`.
2. Edite píxeis usando apenas índices de paleta; o índice 0 é transparente; fique dentro dos spans graváveis informados
   por `sprite_info` / `format_inspect_cg_image`. Mantenha o PNG indexado de 8 bits.
3. `sprite_import_png` com o mesmo `sprite_id`; a ferramenta rejeita mudanças de dimensão, píxeis não zero fora dos spans
   e cores RGBA ambíguas antes de registrar a edição. Para mudanças pequenas, `sprite_edit_pixels` aceita
   `changes: [{"x": .., "y": .., "index": ..}]` diretamente.
4. `sprite_compare` / `sprite_render` para revisar.
5. `reconstruct_verify` para o round-trip estável em bytes e `project_integrity` para os hashes originais.
6. `reconstruct_build` para um `output_cg_path` seguro explícito (nunca `original/`, `data/`, `.ha6` ou `.pat`).

## Fluxo de trabalho 3 — Construir, validar e instalar um pacote de variação

1. Conclua pelo menos uma edição de sprite salva (edições existentes podem ser reimportadas com `bundle_import`;
   inspecione primeiro e use `dry_run=true`).
2. `variation_build` com `output_root`, `id` e `name` da variação, `palette_override` opcional (`.pal` personalizado)
   e `overwrite` se for substituir. Quando o projeto tem templates opcionais `csel`/`ava` (de `project_create`
   `csel_path`/`ava_path` ou inferidos do layout do jogo), edições de batalha correspondentes também são derivadas
   para os assets opcionais `sprites/csel_chrNNN.cg`/`sprites/ava_chrNNN.cg`.
3. `variation_validate` em `<output_root>/<CharacterFolder>/<Name>`.
4. Opcionalmente `variation_list` contra `<uni2_im_root>` (retorna variações instaladas e backups).
5. Instale com `variation_install` (`confirm=true` somente depois que o usuário autorizar; `overwrite=true` substitui uma
   pasta existente após fazer um backup). `variation_restore_backup` precisa de `backup_dir`, `uni2_im_root` e
   `confirm=true`.
6. Para uso no jogo com o add-on, confirme que `UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}`
   está instalado. O add-on gera uma `<Variation>.pal` selecionável em `UNI2-IM/Palettes/<CharacterFolder>/` para cada
   pacote válido; escolha essa paleta no menu normal de paletas do jogo para ativar a variação correspondente
   para aquele lado. Em batalha o add-on troca o `chrNNN.cg` do pacote em memória por meio de um dono de paleta
   sombra; nenhum `.cg` é gravado em `UNI2-IM/Mods/`. Seleções stock/estrangeiras/vazias mantêm os sprites
   originais, prévias de seleção/lobby sempre permanecem originais, e cada lado P1/P2 segue sua própria paleta
   ativa. Abra `F1 -> Mod -> Sprite Variations — Status` para a visão somente leitura de
   pacotes/paletas/hooks/batalha/colisões, o toggle `Enabled` e **Refresh packages**; não é necessário reiniciar o
   jogo. Saia e entre novamente na partida após trocar, se ela já estava carregada. No mesmo menu, **Diagnostics**
   exporta uma pasta de diagnósticos para uma variação válida.
7. Para distribuição local, coloque o pacote (ou um zip dele) em `inbox/` e execute a montagem do Mod
   (alvo `tools/assemble_mod.py` / `uni2-mod`); veja [MOD_BUILDING.md](MOD_BUILDING.md).

**Limitação:** a aparência/seleção dentro do jogo e a renderização do dono de paleta sombra não foram verificadas no jogo em execução neste ambiente.
Use a lista de verificação manual no jogo em [MOD_BUILDING.md](MOD_BUILDING.md).

## Fluxo de trabalho 4 — Editar um personagem em lote

1. Inspecione os metadados de todos os sprites editáveis (`sprite_list` + `sprite_info` para candidatos).
2. Exporte um bundle (`bundle_export`: diretório, `.zip`, `.tar` ou `.tar.gz`/`.tgz`, opcionalmente `sprite_ids`
   ou `only_modified=true`) ou sprites individuais (`sprite_export_png`, `indexed=true`) e aplique edições
   determinísticas de píxeis offline com um script que lê PNGs indexados e grava PNGs indexados editados usando
   apenas índices de paleta existentes.
3. Execute `bundle_inspect` para registrar avisos de hash do manifesto, depois `bundle_import` com `dry_run=true`
   seguido da importação real; ou importe cada PNG editado com `sprite_import_png`. Flags de overwrite/confirm são
   exigidas para substituir ou remover edições existentes; falhas mantêm as edições anteriores intactas.
4. Valide com `reconstruct_validate` / `reconstruct_verify` e construa um pacote de variação.

## Fluxo de trabalho 5 — Análise Lua em sandbox

1. `script_lua_capabilities` para confirmar o suporte a Lua, a API e os limites.
2. `script_lua_run` com `script_text` ou `script_path` é somente leitura: inspecione sprites, resumos de paleta e flags,
   registre resultados. Sem escrita de arquivos.

## Fluxo de trabalho 6 — Montar o Mod com novos pacotes

1. Reúna pacotes validados em `inbox/` (pastas ou zips).
2. Compile e verifique o add-on híbrido (alvo `uni2_modsprites_addon`, `tools/verify_addon.py`), depois execute
   `tools/build_mod.ps1` no Windows ou `python3 tools/assemble_mod.py --addon-dir <staged> --inbox inbox
   --out dist/... --cli build/uni2-sprite` em outros sistemas.
3. Revise o resumo impresso, os avisos (`no packages`) e o `BUILD_INFO.json` (hashes do add-on e layout dos pacotes).
4. Verifique a área de staging com `uni2-sprite package list --root <out>/UNI2-IM`.

## Fluxo de trabalho 7 — Importar um personagem diretamente da instalação do jogo

Skill: `bundle-and-game-transfer`.

1. `game_list_characters` com `game_root` (e `include_hashes=true` quando hashes importam) varre `<root>/chrNNN`,
   `<root>/data/chrNNN` e `<root>/UNI2-IM/Packs/*/data/chrNNN`; `UNI2-IM/`, `Packs/`, `data/` ou uma pasta direta
   `chrNNN` também são aceitos. Apenas pastas contendo `chrNNN.cg` são relatadas; arquivos opcionais
   `.pal`/`.pat`/`.ha6` ausentes são tolerados.
2. Revise `candidates[]`: cada entrada traz `source` (`data`, `pack:<name>` ou `custom`),
   `relative_directory`, flags de disponibilidade, tamanhos e `cg_sha256` opcional.
3. Chame `game_import_character` com `game_root`, `character_id`, um `project_dir` vazio fora da raiz do jogo e
   opcionalmente `name`, `source` (rótulo, caminho relativo ou pasta absoluta do candidato), `palette_path` e
   `extract` (padrão `true`). Sem `source`, o candidato `data` é preferido.
4. Confirme `game_data_modified=false` e a origem no resultado, depois continue editando ou exporte um bundle.

**Cuidados:** arquivos do jogo são somente leitura; projetos dentro da raiz do jogo, `data/chrNNN` ou `UNI2-IM`
são recusados.

## Fluxo de trabalho 8 — Exportar, editar em outro local e reimportar um bundle de sprites

Skill: `bundle-and-game-transfer` (detalhes em [BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md)).

1. `bundle_export` com `project_dir` e um novo `output_path`; escolha `format` (`directory`, `zip`, `tar`,
   `tar.gz`/`tgz`) ou deixe a extensão do caminho decidir. `sprite_ids`, `only_modified=true` e
   `include_palette=false` opcionais restringem o bundle. Saída existente exige `overwrite=true` e
   `confirm_overwrite=true` (nunca caminhos do jogo ou `original/`).
2. Mova o bundle para a outra máquina e edite `sprites/NNNN.png` com um editor de PNG indexado, mantendo dimensões,
   índices de paleta e spans graváveis. Edite `palette/palette.pal` apenas se o bundle deve carregar outra paleta
   para revisão/distribuição: na importação uma paleta declarada é autoritativa e troca a paleta do projeto
   (`palette_applied`); sem paleta declarada, diferenças consistentes de PLTE nos índices usados são capturadas
   quando a paleta do projeto é stock.
3. `bundle_inspect` para verificar a estrutura do bundle e ver `modified_since_export` / avisos de hash do
   manifesto para PNGs editados externamente.
4. `bundle_import` com `dry_run=true` para pré-visualizar `edited_ids`, `reverted_ids`, `unchanged_ids`,
   `changed_pixels`, `palette_present`, `palette_applied` e `writes_performed`; depois chame `bundle_import`
   novamente sem `dry_run` para aplicar (incluindo a paleta alvo declarada ou capturada). Se uma edição salva
   existente seria substituída ou removida, a chamada é recusada até que `allow_overwrite=true` e
   `confirm_overwrite=true` sejam fornecidos.
5. Execute `project_integrity`, `sprite_compare` e `palette_project_info`, depois `reconstruct_verify` e o
   empacotamento de variação (use `palette_override` ou a linha exata de paleta necessária para o pacote
   reconstruído), ou exporte o bundle atualizado novamente.

**Cuidados:** a importação do bundle valida cada entrada antes de gravar, roda a pré-passagem de paleta antes do
mapeamento RGBA, rejeita `palette_mismatch` / `palette_inconsistent` e character ids divergentes, entradas com
traversal/duplicatas/symlink/criptografia, ZIP64 e dados gzip inseguros, faz rollback de edições e paleta em falha
de escrita, e nunca modifica arquivos do jogo ou `.ha6`/`.pat`.

## Fluxo de trabalho 9 — Validar cada sprite de um bundle antes de importar

Skill: `validate-bundle` (regras, códigos de problema e campos por sprite em
`skills/workflows/validate-bundle/SKILL.md` e [BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md)).

1. Execute `bundle_validate` (CLI `uni2-sprite bundle validate --project DIR --bundle PATH [--format F]
   [--accept-rgba] [--json]`) contra o projeto de destino. É somente leitura (`writes_performed=false` /
   `writesPerformed=false`) e relata todos os problemas em vez de parar na primeira falha.
2. Revise os problemas de nível de bundle (`archive_invalid`, `duplicate_entry`, `unexpected_entry`,
   `manifest_missing`, `manifest_invalid`, `character_mismatch`, `no_sprites`, `palette_*`) e depois cada entrada
   de `sprites[]`: dimensões, tipo de cor/profundidade, `outside_span_nonzero`, `semi_transparent_pixels`, cores
   RGBA sem correspondência/ambíguas e amostras, `representable` e `changed_pixels`.
3. Corrija os sprites ou o bundle de origem para cada problema `error` (os avisos `manifest_size_mismatch` e
   `manifest_hash_mismatch` não bloqueiam a importação); use as coordenadas e amostras de cor relatadas para
   localizar píxeis fora dos spans de alinhamento armazenados, cores que não são um índice exato da paleta alvo
   ou problemas de paleta (`palette_mismatch` contra uma paleta declarada, `palette_inconsistent` entre
   sprites).
4. Execute `bundle_validate` novamente até `valid=true`, `error_count=0` e `invalid_sprite_count=0`, depois siga o
   Fluxo de trabalho 8 (`bundle_inspect` → `bundle_import --dry-run` → `bundle_import`).

**Cuidados:** a validação verifica o bundle contra o `.cg` de um projeto; nunca modifica arquivos do projeto, do
bundle ou do jogo, roda a pré-passagem de paleta somente leitura (relatando `palette_mismatch` /
`palette_inconsistent` sem trocar a paleta do projeto) e não valida `.pat`/`.ha6` (bundles não podem contê-los).
Passar na validação não é validação dentro do jogo.

## Fluxo de trabalho 10 — Exportar diagnósticos de paleta orientados a IA

Skill: `export-diagnostics` (saídas, modos de paleta e segurança em
[DIAGNOSTICS_EXPORT.md](DIAGNOSTICS_EXPORT.md)).

1. Escolha uma origem somente leitura, exatamente uma entre `project_dir` ou `package_dir`, e um novo `output_dir`
   fora da origem e dos dados do jogo.
2. Escolha `palette_mode` (`original` padrão, `active`, `embedded` ou `custom` com `palette_file`), `source`
   opcional (`working` / `original`, padrão `working`), `label`, `language` (`en`, `pt-BR`, `es`) e
   `create_zip` / `zip_path` opcionais.
3. Chame `diagnostics_export` (CLI `uni2-sprite diagnostics export (--project DIR | --package DIR) --out DIR
   [--palette original|active|embedded|custom] [--palette-file FILE.pal] [--zip] [--force] [--json]`) ou clique
   em **Diagnostics** para uma variação válida no menu **Sprite Variations** do add-on (exportação somente pasta
   em `diagnostics/<Character>_<Variation>/` do add-on com a paleta original, gerada em uma thread de trabalho em
   segundo plano sem bloquear o jogo; o log/toast informa a conclusão).
4. Revise `<label>_UsedIndices.png`, `<label>_DiagnosticSprites.png`, `<label>_IndexCounts.csv`, o
   `<label>_Diagnostic.pal` contado, `masks/index_NNN.png`, `layout.json`, `manifest.json` e `README.txt`. Use
   `used_index_list`, `mask_files` e `palette_description` / `palette_rows` para ver quais índices cada sprite usa
   e qual linha de paleta é visualizada.
5. Execute novamente com outro modo de paleta sem modificar a origem. Uma saída não vazia existente é recusada a
   menos que a sobrescrita seja confirmada (`overwrite=true` + `confirm_overwrite=true` no MCP, `--force` na
   CLI); gravar na origem ou em caminhos `data/chrNNN` do jogo nunca é permitido.

**Cuidados:** exportações de diagnósticos contêm renders derivados de sprites e índices de paleta de conteúdo do
jogo; mantenha-as fora do repositório e não as redistribua sem critério. O clique no menu do add-on, o consumo de
`diagnostics.request`, a exportação em segundo plano sem bloquear o jogo e a pasta de saída `diagnostics/`
permanecem em investigação até verificação manual no jogo real.

## Proteções para cada fluxo de trabalho

- Nunca grave na pasta do jogo, exceto em um alvo `variation_install` confirmado pelo usuário em `UNI2-IM/Palettes/`.
- A exportação de diagnósticos (`diagnostics_export` e o botão **Diagnostics** do add-on) lê a origem somente
  leitura e grava apenas na pasta/zip de saída explícita fora da origem e dos dados do jogo; saídas não vazias
  exigem sobrescrita mais confirmação.
- A descoberta/importação do jogo é somente leitura para arquivos do jogo e recusa pastas de projeto dentro da raiz
  do jogo, `data/chrNNN` ou `UNI2-IM`.
- Exportação/importação de bundle recusa caminhos do jogo/original; saídas existentes e edições existentes exigem
  flags explícitas de overwrite + confirmação (`overwrite`/`allow_overwrite` + `confirm_overwrite`).
- Nunca peça ou exponha credenciais; os servidores não fazem chamadas de rede.
- Relate erros de ferramenta literalmente; não contorne uma importação ou validação rejeitada.
- Mantenha as afirmações honestas: testes automatizados, testes unitários/smoke do add-on e verificação PE não são validação dentro do jogo.
