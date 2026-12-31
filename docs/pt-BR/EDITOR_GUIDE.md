> Documento em português (pt-BR). A versão canônica em inglês está em [../EDITOR_GUIDE.md](../EDITOR_GUIDE.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Guia do Editor

O Uni2-ModSprites-Addon tem dois frontends desktop que compartilham o `EditorModel`:

- **GTK 3** no Linux (`uni2-sprite-editor`)
- **Win32/GDI** no Windows (`uni2-sprite-editor.exe`)

Ambos editam píxeis indexados reais dentro de um projeto. Os recursos ausentes em um frontend estão listados no final.

## Idioma e inglês padrão

Todo o repositório é escrito em **inglês por padrão**; a documentação em português (`pt-BR`) e espanhol (`es`) está disponível em `docs/pt-BR/` e `docs/es/` e nos links de idioma do README.

A UI desktop é em inglês por padrão. Você pode trocar os rótulos da UI para português ou espanhol com a variável de ambiente `UNI2_UI_LANG` (valores `en`, `pt-BR` / `pt`, `es`). Se não definida, `LC_ALL`/`LANG` começando com `pt` ou `es` é usado, caso contrário inglês.

```bash
UNI2_UI_LANG=pt-BR ./build/uni2-sprite-editor
UNI2_UI_LANG=es ./build/uni2-sprite-editor
```

CLI, schemas MCP e nomes de campos JSON são sempre em inglês (contrato de máquina). A documentação localizada do usuário está em [pt-BR](README.md) e [es](../es/README.md) ao visualizar o conjunto completo de documentos.

## Modo escuro (GTK 3)

O editor GTK 3 usa o tema Adwaita embutido e suporta uma variante clara e uma escura:

- **Exibir → Modo escuro** alterna toda a interface entre claro e escuro em tempo de execução.
- O AppImage Linux usa **escuro** por padrão, a menos que a área de trabalho informe explicitamente a preferência `prefer-light` de esquema de cores (o hook GTK do linuxdeploy normalmente recorre ao claro quando nenhuma preferência é informada).
- Defina `UNI2_UI_THEME=dark` ou `UNI2_UI_THEME=light` para forçar o tema inicial (sobrepõe a preferência da área de trabalho e funciona tanto em builds locais quanto no AppImage). Sem isso, um build local mantém o tema GTK do sistema e o item de menu reflete o brilho dele; ao ativar a opção, o editor passa a usar Adwaita.
- O frontend Win32 usa controles nativos e não tem alternância de tema claro/escuro.

```bash
UNI2_UI_THEME=light ./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage
UNI2_UI_THEME=dark ./build/uni2-sprite-editor
```

A lista *Background* na barra de ferramentas é separada: ela só muda o fundo da tela do sprite para inspeção.

## Início rápido

1. **Novo projeto** (`Ctrl+N` no Win32 / botão *New* da barra de ferramentas): escolha uma pasta de projeto, nome do projeto, o `chrNNN.cg` obrigatório e, opcionalmente, `chrNNN.pal` (original), `chrNNN.pat`, `chrNNN.ha6` e um `.pal` personalizado. Deixe *Extract all sprites immediately* marcado (padrão).
2. A lista de sprites é preenchida com ID, dimensões, formato, flag de paleta, quadros, animações e status de modificação. As miniaturas são pré-visualizações indexadas de 8 bits renderizadas com a paleta ativa.
3. Selecione um sprite. A tela desenha o sprite de trabalho com o fundo selecionado (xadrez por padrão).
4. Pinte com o botão esquerdo do mouse (pressione e arraste para desenhar uma linha), escolha um índice com o botão direito do mouse ou clique em uma amostra no painel de paleta ativa.
5. **Salvar sprite** (`Ctrl+S` no Win32) grava o PNG indexado editado em `edits/sprites/NNNN.png` e atualiza `edits/edits.json`. O salvamento valida o bitmap contra os intervalos do `.cg` original primeiro; edições não representáveis são rejeitadas e nunca registradas.
6. **Validar** verifica a integridade do projeto, reconstrói o `.cg` em memória, reinterpreta-o e verifica dados não editados e round-trip.
7. **Construir pacote** grava um pacote de variação Tipo B (manifesto formato 2: `manifest.json`, `.cg` reconstruído, `palette.pal` opcional) para o UNI2-IM.
8. **Instalar pacote** (diálogo de confirmação) copia um pacote validado para `<UNI2-IM>/Packs/ModSprites/<CharacterFolder>/<VariationName>/`; nunca grava na pasta `data/` do jogo (o add-on gera a `Palettes/<CharacterFolder>/<VariationName>.pal` selecionável).

## Controles da tela

| Ação | Efeito |
|---|---|
| Clique esquerdo / arrastar | pinta o índice de paleta atual (índice 0 = transparente) |
| Clique direito | coleta o índice de paleta sob o cursor |
| Zoom + / − / 1x | escala nearest-neighbour da tela |
| Fundo | xadrez, transparente, escuro, claro (somente visualização) |
| Comparar | sprite original vs. de trabalho lado a lado |
| Filtro | filtro de substring sobre IDs/nomes de sprites; *Only modified* |
| Desfazer / Refazer | histórico de píxeis em memória (não salvo até *Save sprite*) |
| Reverter | remove a edição salva do sprite selecionado |
| Importar PNG | importa um PNG indexado de 8 bits (dimensões e intervalos são verificados) |
| Editor externo | exporta o PNG indexado de trabalho, abre-o no editor do SO e depois *Import external* |
| Paleta | escolhe um `.pal` personalizado para o projeto ou volta à linha 0 original / paleta embutida |

O índice de píxel 0 é sempre transparente. A pintura usa índices de paleta, nunca RGB, então as trocas de paleta do jogo continuam funcionando. Píxeis fora dos intervalos de alinhamento armazenados são implicitamente transparentes e não podem ser pintados: a chamada de pintura é ignorada e o erro de importação explica a coordenada exata.

## Trabalhando com o painel de paleta

- A paleta ativa é resolvida nesta ordem: `palette/palette.pal` personalizada do projeto → linha 0 do `.pal` original → paleta embutida no `.cg` (alfa forçado opaco).
- Clicar em uma amostra seleciona o índice de pincel exibido no painel de paleta.
- *Choose .pal* carrega um `.pal` personalizado do UNI2-IM (1024 bytes brutos, `UIPL` legado, contêiner contado com bloco/rodapé de efeito `UI2E` opcional) ou a linha 0 de um `.pal` original; *Reset* restaura a paleta original/embutida.
- Alterar a paleta afeta as pré-visualizações e as tabelas de paleta dos PNGs indexados gravados ao salvar; não regrava os píxeis do sprite. Para colorir sprites no jogo, inclua `palette.pal` no pacote de variação ou distribua um `.pal` separadamente (veja [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md)).

Nota: os controles de paleta atuais são primitivas de paleta de projeto. O PAL Color Studio mais completo (biblioteca de paletas, editor de cores, pré-visualização ao vivo, variações, histórico) está documentado como planejado em [PALETTE_STUDIO.md](PALETTE_STUDIO.md) e [ROADMAP.md](ROADMAP.md); ainda não está implementado na UI desktop.

## Salvamento e limites

- Salvar não modifica `original/` nem qualquer arquivo do jogo.
- As dimensões do PNG importado devem ser exatamente iguais às dimensões do sprite extraído (sem redimensionamento, sem novos intervalos).
- A importação de PNG RGBA só é aceita quando cada cor opaca mapeia de forma inequívoca para um índice da paleta ativa; o resultado ainda é armazenado como PNG indexado (sem quantização).
- No GTK 3, o editor suporta desfazer/refazer, zoom, fundo, comparar, seleção de paleta, importação, editor externo e diálogos de construir/instalar pacote. O frontend Win32 constrói seus formulários com controles comuns e diálogos de arquivo nativos; testes automatizados exercitam o `EditorModel` compartilhado.
- A seleção/renderização no jogo de uma variação construída deve ser testada manualmente com o add-on nativo do UNI2-IM; veja a lista de verificação manual em [MOD_BUILDING.md](MOD_BUILDING.md).

## Atalhos de teclado (frontend Win32)

| Atalho | Ação |
|---|---|
| `Ctrl+O` | abrir pasta de projeto |
| `Ctrl+S` | salvar sprite |
| `Ctrl+Z` / `Ctrl+Y` | desfazer / refazer |
| `Page Up` / `Page Down` | sprite anterior / próximo |
| `Ctrl++` / `Ctrl+-` | aumentar / diminuir zoom |

## Documentação relacionada

- [PROJECT_FORMAT.md](PROJECT_FORMAT.md) — arquivos que o editor lê e grava
- [SPRITE_EXTRACTION.md](SPRITE_EXTRACTION.md), [SPRITE_RECONSTRUCTION.md](SPRITE_RECONSTRUCTION.md)
- [MOD_BUILDING.md](MOD_BUILDING.md) — monta o Mod a partir dos pacotes construídos
- [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md) — formatos de paleta e integração de Palettes do UNI2-IM
