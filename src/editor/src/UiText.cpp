// Generated UI translation table for Uni2-ModSprites-Addon. English is the
// default; Portuguese (pt-BR) and Spanish (es) are selected at runtime.
#include "sprite/UiText.h"

#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace uni2 {
namespace ui {
namespace {

struct Entry { const char* en; const char* pt; const char* es; };

const Entry kEntries[] = {
	{"Checker", "Xadrez", "Ajedrez"},
	{"Transparent", "Transparente", "Transparente"},
	{"Dark", "Escuro", "Oscuro"},
	{"Light", "Claro", "Claro"},
	{"Error", "Erro", "Error"},
	{"Uni2-ModSprites-Addon - ", "Uni2-ModSprites-Addon - ", "Uni2-ModSprites-Addon - "},
	{"All files", "Todos os arquivos", "Todos los archivos"},
	{"The selected sprite has unsaved changes.", "O sprite selecionado tem alterações não salvas.", "El sprite seleccionado tiene cambios sin guardar."},
	{"Save before continuing? If you discard, the current painting will be lost.", "Salvar antes de continuar? Se descartar, a pintura atual será perdida.", "¿Guardar antes de continuar? Si lo descarta, se perderá el dibujo actual."},
	{"Could not save", "Não foi possível salvar", "No se pudo guardar"},
	{"Choose palette (.pal) for the project", "Escolher paleta (.pal) para o projeto", "Elegir paleta (.pal) para el proyecto"},
	{"UNI2-IM palettes (*.pal)", "Paletas UNI2-IM (*.pal)", "Paletas UNI2-IM (*.pal)"},
	{"Invalid palette", "Paleta inválida", "Paleta no válida"},
	{"Palette applied to the project (preview recalculation; working PNGs use the new palette when saved).", "Paleta aplicada ao projeto (recálculo de preview; PNGs de trabalho usam a nova paleta ao salvar).", "Paleta aplicada al proyecto (recálculo de vista previa; los PNG de trabajo usan la nueva paleta al guardar)."},
	{"Could not reset the palette", "Não foi possível redefinir a paleta", "No se pudo restablecer la paleta"},
	{"Project palette removed; using the stock/embedded palette.", "Paleta do projeto removida; usando a paleta stock/embutida.", "Paleta del proyecto eliminada; usando la paleta stock/incrustada."},
	{"New sprite project", "Novo projeto de sprites", "Nuevo proyecto de sprites"},
	{"_Create project", "_Criar projeto", "_Crear proyecto"},
	{"_Cancel", "_Cancelar", "_Cancelar"},
	{"_Select", "_Selecionar", "_Seleccionar"},
	{"_Open", "_Abrir", "_Abrir"},
	{"_Discard", "_Descartar", "_Descartar"},
	{"_Save", "_Salvar", "_Guardar"},
	{"_Install", "_Instalar", "_Instalar"},
	{"_Build package", "_Construir pacote", "_Construir paquete"},
	{"Cancel", "Cancelar", "Cancelar"},
	{"Project name:", "Nome do projeto:", "Nombre del proyecto:"},
	{"Project folder:", "Pasta do projeto:", "Carpeta del proyecto:"},
	{"Choose project folder", "Escolher pasta do projeto", "Elegir carpeta del proyecto"},
	{".cg file (required):", "Arquivo .cg (obrigatório):", "Archivo .cg (obligatorio):"},
	{"Choose .cg file", "Escolher arquivo .cg", "Elegir archivo .cg"},
	{"csel template .cg (optional):", "Template csel .cg (opcional):", "Plantilla csel .cg (opcional):"},
	{"Choose csel template .cg", "Escolher template csel .cg", "Elegir plantilla csel .cg"},
	{"ava template .cg (optional):", "Template ava .cg (opcional):", "Plantilla ava .cg (opcional):"},
	{"Choose ava template .cg", "Escolher template ava .cg", "Elegir plantilla ava .cg"},
	{"Stock .pal file (optional):", "Arquivo .pal stock (opcional):", "Archivo .pal stock (opcional):"},
	{"Choose stock .pal file", "Escolher arquivo .pal stock", "Elegir archivo .pal stock"},
	{".pat file (optional):", "Arquivo .pat (opcional):", "Archivo .pat (opcional):"},
	{"Choose .pat file", "Escolher arquivo .pat", "Elegir archivo .pat"},
	{".ha6 file (optional):", "Arquivo .ha6 (opcional):", "Archivo .ha6 (opcional):"},
	{"Choose .ha6 file", "Escolher arquivo .ha6", "Elegir archivo .ha6"},
	{"Custom .pal palette (optional):", "Paleta .pal personalizada (opcional):", "Paleta .pal personalizada (opcional):"},
	{"Choose custom palette", "Escolher paleta personalizada", "Elegir paleta personalizada"},
	{"Extract all sprites immediately", "Extrair todos os sprites imediatamente", "Extraer todos los sprites inmediatamente"},
	{"Generated layout: project.json, original/chrNNN.*, extracted/, edits/, palette/ and automation/.", "Organização gerada: project.json, original/chrNNN.*, extracted/, edits/, palette/ e automation/.", "Estructura generada: project.json, original/chrNNN.*, extracted/, edits/, palette/ y automation/."},
	{"Required fields", "Campos obrigatórios", "Campos obligatorios"},
	{"Fill in all required fields.", "Preencha todos os campos obrigatórios.", "Rellene todos los campos obligatorios."},
	{"Provide at least the project name, the project folder and the .cg file.", "Informe pelo menos o nome do projeto, a pasta do projeto e o arquivo .cg.", "Indique al menos el nombre del proyecto, la carpeta del proyecto y el archivo .cg."},
	{"Failed to create project", "Falha ao criar projeto", "Error al crear el proyecto"},
	{"Project created and sprites extracted. Select a sprite and paint with the left button; right button picks an index.", "Projeto criado e sprites extraídos. Selecione um sprite e pinte com o botão esquerdo; botão direito captura um índice.", "Proyecto creado y sprites extraídos. Seleccione un sprite y pinte con el botón izquierdo; el botón derecho captura un índice."},
	{"Open project folder (contains project.json)", "Abrir pasta de projeto (contém project.json)", "Abrir carpeta de proyecto (contiene project.json)"},
	{"Could not open the project", "Não foi possível abrir o projeto", "No se pudo abrir el proyecto"},
	{"Project opened: ", "Projeto aberto: ", "Proyecto abierto: "},
	{"No pending changes in this sprite.", "Nenhuma alteração pendente neste sprite.", "No hay cambios pendientes en este sprite."},
	{"Could not save the sprite", "Não foi possível salvar o sprite", "No se pudo guardar el sprite"},
	{"Sprite saved to edits/sprites; only edited indices are written to the .cg on reconstruction.", "Sprite salvo em edits/sprites; apenas os índices editados serão gravados no .cg ao reconstruir.", "Sprite guardado en edits/sprites; solo los índices editados se escribirán en el .cg al reconstruir."},
	{"This sprite is already identical to the original.", "Este sprite já está igual ao original.", "Este sprite ya es igual al original."},
	{"Could not revert", "Não foi possível reverter", "No se pudo revertir"},
	{"Edit removed; sprite restored to the original.", "Edição removida; sprite restaurado ao original.", "Edición eliminada; sprite restaurado al original."},
	{"Import RGBA PNG (exact colour mapping)", "Importar PNG RGBA (mapeamento exato de cores)", "Importar PNG RGBA (mapeo exacto de colores)"},
	{"Import 8-bit indexed PNG", "Importar PNG indexado 8-bit", "Importar PNG indexado de 8 bits"},
	{"PNG (*.png)", "PNG (*.png)", "PNG (*.png)"},
	{"Indexed PNG (*.png)", "PNG indexado (*.png)", "PNG indexado (*.png)"},
	{"Import rejected", "Importação recusada", "Importación rechazada"},
	{"PNG imported: ", "PNG importado: ", "PNG importado: "},
	{" differing pixel(s); edit saved.", " pixel(s) diferente(s); edição salva.", " píxel(es) diferente(s); edición guardada."},
	{"PNG identical to the original; no edit needed.", "PNG idêntico ao original; nenhuma edição necessária.", "PNG idéntico al original; no se necesita ninguna edición."},
	{"Turn off Compare before using the external editor.", "Desative a comparação antes de usar o editor externo.", "Desactive la comparación antes de usar el editor externo."},
	{"External editor", "Editor externo", "Editor externo"},
	{"Could not open the default external editor.", "Não foi possível abrir o editor externo padrão.", "No se pudo abrir el editor externo predeterminado."},
	{"Working PNG exported to ", "PNG de trabalho exportado para ", "PNG de trabajo exportado a "},
	{". Edit it in the external editor and use 'Import external changes'.", ". Edite no editor externo e use 'Importar alterações externas'.", ". Edítelo en el editor externo y use 'Importar cambios externos'."},
	{"External file: ", "Arquivo externo: ", "Archivo externo: "},
	{"Import external changes", "Importar alterações externas", "Importar cambios externos"},
	{"No external PNG pending. Use 'Open in external editor' first.", "Nenhum PNG externo pendente. Use 'Abrir no editor externo' primeiro.", "No hay PNG externo pendiente. Use 'Abrir en editor externo' primero."},
	{"External changes imported: ", "Alterações externas importadas: ", "Cambios externos importados: "},
	{" pixel(s).", " pixel(s).", " píxel(es)."},
	{"External PNG has no changes compared to the original.", "PNG externo sem alterações em relação ao original.", "PNG externo sin cambios respecto al original."},
	{"Export working sprite (indexed PNG)", "Exportar sprite de trabalho (PNG indexado)", "Exportar sprite de trabajo (PNG indexado)"},
	{"Export PNG", "Exportar PNG", "Exportar PNG"},
	{"Indexed PNG exported to ", "PNG indexado exportado para ", "PNG indexado exportado a "},
	{"Extraction: ", "Extração: ", "Extracción: "},
	{" new, ", " novo(s), ", " nuevo(s), "},
	{" already present, ", " já existente(s), ", " ya existente(s), "},
	{" unsupported.", " não suportado(s).", " no soportado(s)."},
	{"Build variation", "Construir variação", "Construir variación"},
	{"No saved edited sprite. Paint and save at least one sprite before building the package.", "Nenhum sprite editado salvo. Pinte e salve ao menos um sprite antes de gerar o pacote.", "Ningún sprite editado guardado. Pinte y guarde al menos un sprite antes de generar el paquete."},
	{"Build visual variation package", "Construir pacote de variação visual", "Construir paquete de variación visual"},
	{"New Variation", "Nova Variação", "Nueva Variación"},
	{"New ", "Nova ", "Nuevo "},
	{"Variation name:", "Nome da variação:", "Nombre de la variación:"},
	{"ID (slug):", "ID (slug):", "ID (slug):"},
	{"Output folder:", "Pasta de saída:", "Carpeta de salida:"},
	{"Alternative .pal palette (optional):", "Paleta .pal alternativa (opcional):", "Paleta .pal alternativa (opcional):"},
	{"Visual sprite variation for ", "Variação visual de sprites para ", "Variación visual de sprites para "},
	{"Choose output root folder", "Escolher pasta raiz de saída", "Elegir carpeta raíz de salida"},
	{"Choose alternative .pal palette", "Escolher paleta .pal alternativa", "Elegir paleta .pal alternativa"},
	{"Palette (*.pal)", "Paleta (*.pal)", "Paleta (*.pal)"},
	{"Overwrite package already present in the same folder", "Sobrescrever pacote existente na mesma pasta", "Sobrescribir paquete existente en la misma carpeta"},
	{"The compiled package includes the full rebuilt .cg, sprite metadata in manifest format 2 and the optional palette. No .ha6, gameplay or scripts are included.", "O pacote compilado inclui o .cg completo reconstruído, metadados dos sprites no manifesto formato 2 e a paleta opcional. Nada de .ha6, gameplay ou scripts é incluído.", "El paquete compilado incluye el .cg completo reconstruido, metadatos de sprites en manifiesto formato 2 y la paleta opcional. No se incluye .ha6, gameplay ni scripts."},
	{"Provide the variation name and the output folder.", "Informe o nome da variação e a pasta de saída.", "Indique el nombre de la variación y la carpeta de salida."},
	{"Failed to build package", "Falha ao construir pacote", "Error al construir el paquete"},
	{"Package: ", "Pacote: ", "Paquete: "},
	{"\nSprites included: ", "\nSprites incluídos: ", "\nSprites incluidos: "},
	{"\nPalette: ", "\nPaleta: ", "\nPaleta: "},
	{"none", "nenhuma", "ninguna"},
	{"\nCG: ", "\nCG: ", "\nCG: "},
	{" bytes\nSHA-256: ", " bytes\nSHA-256: ", " bytes\nSHA-256: "},
	{"Variation built and validated", "Variação construída e validada", "Variación construida y validada"},
	{"Package built and validated at ", "Pacote construído e validado em ", "Paquete construido y validado en "},
	{"Install package into UNI2-IM", "Instalar pacote no UNI2-IM", "Instalar paquete en UNI2-IM"},
	{"Package folder:", "Pasta do pacote:", "Carpeta del paquete:"},
	{"UNI2-IM folder:", "Pasta UNI2-IM:", "Carpeta UNI2-IM:"},
	{"Overwrite variation already installed with the same name", "Sobrescrever variação já instalada com o mesmo nome", "Sobrescribir variación ya instalada con el mismo nombre"},
	{"Target: <UNI2-IM>/Packs/ModSprites/<Character>/<Variation name>/. The add-on reads it and generates Palettes/<Character>/<Variation name>.pal. In-game loading is handled by the Uni2-ModSprites-Addon UNI2-IM add-on.", "Destino: <UNI2-IM>/Packs/ModSprites/<Personagem>/<Nome da variação>/. O add-on lê essa pasta e gera Palettes/<Personagem>/<Nome da variação>.pal. O carregamento no jogo é feito pelo add-on Uni2-ModSprites-Addon do UNI2-IM.", "Destino: <UNI2-IM>/Packs/ModSprites/<Personaje>/<Nombre de la variación>/. El add-on lee esa carpeta y genera Palettes/<Personaje>/<Nombre de la variación>.pal. La carga en el juego la realiza el complemento Uni2-ModSprites-Addon de UNI2-IM."},
	{"Choose package folder (contains manifest.json)", "Escolher pasta do pacote (contém manifest.json)", "Elegir carpeta del paquete (contiene manifest.json)"},
	{"Choose UNI2-IM folder", "Escolher pasta UNI2-IM", "Elegir carpeta UNI2-IM"},
	{"Provide the package folder and the UNI2-IM folder.", "Informe a pasta do pacote e a pasta UNI2-IM.", "Indique la carpeta del paquete y la carpeta UNI2-IM."},
	{"Failed to install", "Falha ao instalar", "Error al instalar"},
	{"Package installed", "Pacote instalado", "Paquete instalado"},
	{"Variation installed at:\n", "Variação instalada em:\n", "Variación instalada en:\n"},
	{"\n\nEnable the Uni2-ModSprites-Addon add-on in UNI2-IM to load it into the game.", "\n\nAtive o add-on Uni2-ModSprites-Addon no UNI2-IM para carregá-la no jogo.", "\n\nActive el complemento Uni2-ModSprites-Addon en UNI2-IM para cargarla en el juego."},
	{"Package installed at ", "Pacote instalado em ", "Paquete instalado en "},
	{"Validation failed", "Validação falhou", "Validación fallida"},
	{"Reconstruction failed", "Reconstrução falhou", "Reconstrucción fallida"},
	{"Round-trip failed", "Round-trip falhou", "Round-trip fallido"},
	{"Original integrity: OK\n", "Integridade dos originais: OK\n", "Integridad de los originales: OK\n"},
	{".cg reconstruction: OK\n", "Reconstrução .cg: OK\n", "Reconstrucción .cg: OK\n"},
	{"Total sprites: ", "Sprites totais: ", "Sprites totales: "},
	{"Edited sprites: ", "Sprites editados: ", "Sprites editados: "},
	{"Changed bytes in .cg: ", "Bytes alterados no .cg: ", "Bytes modificados en .cg: "},
	{"Rebuilt SHA-256: ", "SHA-256 reconstruído: ", "SHA-256 reconstruido: "},
	{"Round-trip (second byte-stable pass): OK", "Round-trip (segunda passagem byte-estável): OK", "Round-trip (segunda pasada estable en bytes): OK"},
	{"Project validation", "Validação do projeto", "Validación del proyecto"},
	{"Validation complete: .cg rebuilt and byte-stable round-trip.", "Validação completa: .cg reconstruído e round-trip byte-estável.", "Validación completa: .cg reconstruido y round-trip estable en bytes."},
	{"%04d  %s  %dx%d%s%s", "%04d  %s  %dx%d%s%s", "%04d  %s  %dx%d%s%s"},
	{" [not editable]", " [não editável]", " [no editable]"},
	{"Sprites (", "Sprites (", "Sprites ("},
	{" of ", " de ", " de "},
	{"No sprite selected.\nAdjust the filter or choose an editable sprite in the list.", "Nenhum sprite selecionado.\nAjuste o filtro ou escolha um sprite editável na lista.", "Ningún sprite seleccionado.\nAjuste el filtro o elija un sprite editable en la lista."},
	{"No project open.\nUse Project > New project or Open project.", "Nenhum projeto aberto.\nUse Projeto > Novo projeto ou Abrir projeto.", "Ningún proyecto abierto.\nUse Proyecto > Nuevo proyecto o Abrir proyecto."},
	{"Brush: -", "Pincel: -", "Pincel: -"},
	{"Sprite ", "Sprite ", "Sprite "},
	{"Dimensions: ", "Dimensões: ", "Dimensiones: "},
	{"Bounds: (", "Limites: (", "Límites: ("},
	{"Format: typeId ", "Formato: typeId ", "Formato: typeId "},
	{" bpp\n", " bpp\n", " bpp\n"},
	{"Editable: ", "Editável: ", "Editable: "},
	{"yes", "sim", "sí"},
	{"no", "não", "no"},
	{"Status: ", "Status: ", "Estado: "},
	{"modified (unsaved)", "alterado (não salvo)", "modificado (sin guardar)"},
	{"saved in edits/", "salvo em edits/", "guardado en edits/"},
	{"original", "original", "original"},
	{".ha6 references: ", "Referências .ha6: ", "Referencias .ha6: "},
	{"Animations: ", "Animações: ", "Animaciones: "},
	{"seq ", "seq ", "seq "},
	{"\nProject: ", "\nProjeto: ", "\nProyecto: "},
	{"Character: ", "Personagem: ", "Personaje: "},
	{"Active palette: ", "Paleta ativa: ", "Paleta activa: "},
	{"\nNote: ", "\nObservação: ", "\nObservación: "},
	{"Brush: index 0 (transparent)", "Pincel: índice 0 (transparente)", "Pincel: índice 0 (transparente)"},
	{"Brush: index %d  RGB(%d,%d,%d)", "Pincel: índice %d  RGB(%d,%d,%d)", "Pincel: índice %d  RGB(%d,%d,%d)"},
	{"Zoom: ", "Zoom: ", "Zoom: "},
	{"Select a sprite in the list", "Selecione um sprite na lista", "Seleccione un sprite en la lista"},
	{"Open or create a project", "Abra ou crie um projeto", "Abra o cree un proyecto"},
	{"Could not select the sprite", "Não foi possível selecionar o sprite", "No se pudo seleccionar el sprite"},
	{") selected. Zoom ", ") selecionado. Zoom ", ") seleccionado. Zoom "},
	{"x; background ", "x; fundo ", "x; fondo "},
	{"New project...", "Novo projeto...", "Nuevo proyecto..."},
	{"Open project...", "Abrir projeto...", "Abrir proyecto..."},
	{"Extract all sprites", "Extrair todos os sprites", "Extraer todos los sprites"},
	{"Save sprite (Ctrl+S)", "Salvar sprite (Ctrl+S)", "Guardar sprite (Ctrl+S)"},
	{"Undo (Ctrl+Z)", "Desfazer (Ctrl+Z)", "Deshacer (Ctrl+Z)"},
	{"Redo (Ctrl+Y)", "Refazer (Ctrl+Y)", "Rehacer (Ctrl+Y)"},
	{"Revert sprite to original", "Reverter sprite ao original", "Revertir sprite al original"},
	{"Import indexed PNG...", "Importar PNG indexado...", "Importar PNG indexado..."},
	{"Import RGBA PNG (exact mapping)...", "Importar PNG RGBA (mapeamento exato)...", "Importar PNG RGBA (mapeo exacto)..."},
	{"Export working indexed PNG...", "Exportar PNG indexado de trabalho...", "Exportar PNG indexado de trabajo..."},
	{"Open in external editor", "Abrir no editor externo", "Abrir en editor externo"},
	{"Zoom + (Ctrl++)", "Zoom + (Ctrl++)", "Zoom + (Ctrl++)"},
	{"Zoom - (Ctrl+-)", "Zoom - (Ctrl+-)", "Zoom - (Ctrl+-)"},
	{"Actual size (1x)", "Tamanho real (1x)", "Tamaño real (1x)"},
	{"Next sprite (Page Down)", "Próximo sprite (Page Down)", "Siguiente sprite (Page Down)"},
	{"Previous sprite (Page Up)", "Sprite anterior (Page Up)", "Sprite anterior (Page Up)"},
	{"Choose .pal for the project...", "Escolher .pal para o projeto...", "Elegir .pal para el proyecto..."},
	{"Reset to stock/embedded palette", "Redefinir para paleta stock/embutida", "Restablecer a paleta stock/incrustada"},
	{"Validate project and round-trip", "Validar projeto e round-trip", "Validar proyecto y round-trip"},
	{"Build variation package...", "Construir pacote de variação...", "Construir paquete de variación..."},
	{"Install package into UNI2-IM...", "Instalar pacote no UNI2-IM...", "Instalar paquete en UNI2-IM..."},
	{"New", "Novo", "Nuevo"},
	{"Open", "Abrir", "Abrir"},
	{"Save", "Salvar", "Guardar"},
	{"Undo", "Desfazer", "Deshacer"},
	{"Redo", "Refazer", "Rehacer"},
	{"Revert", "Reverter", "Revertir"},
	{"Import PNG", "Importar PNG", "Importar PNG"},
	{"Import external", "Importar externo", "Importar externo"},
	{"Zoom: 3x", "Zoom: 3x", "Zoom: 3x"},
	{"Compare", "Comparar", "Comparar"},
	{"Background: Transparent", "Fundo: Transparente", "Fondo: Transparente"},
	{"Background: Checker", "Fundo: Xadrez", "Fondo: Ajedrez"},
	{"Background: Dark", "Fundo: Escuro", "Fondo: Oscuro"},
	{"Background: Light", "Fundo: Claro", "Fondo: Claro"},
	{"Background: ", "Fundo: ", "Fondo: "},
	{"Build package", "Construir pacote", "Construir paquete"},
	{"Validate", "Validar", "Validar"},
	{"Filter by ID or name...", "Filtrar por ID ou nome...", "Filtrar por ID o nombre..."},
	{"Only modified sprites", "Somente sprites modificados", "Solo sprites modificados"},
	{"Sprite inspector", "Inspetor do sprite", "Inspector del sprite"},
	{"No project open.", "Nenhum projeto aberto.", "Ningún proyecto abierto."},
	{"Active palette - click to choose the brush index", "Paleta ativa - clique para escolher o índice do pincel", "Paleta activa - haga clic para elegir el índice del pincel"},
	{"Paint with the left button (drag for a line).\n", "Pinte com o botão esquerdo (arraste para linha).\n", "Pinte con el botón izquierdo (arrastre para una línea).\n"},
	{"Right button picks the index under the cursor.\n", "Botão direito captura o índice sob o cursor.\n", "El botón derecho captura el índice bajo el cursor.\n"},
	{"Index 0 is always transparent. Save before building the package.\n", "Índice 0 é sempre transparente. Salve antes de construir o pacote.\n", "El índice 0 siempre es transparente. Guarde antes de construir el paquete.\n"},
	{"Page Up/Page Down switch sprites; Ctrl+Z/Ctrl+Y undo/redo.", "Page Up/Page Down trocam de sprite; Ctrl+Z/Ctrl+Y desfazem/refazem.", "Page Up/Page Down cambian de sprite; Ctrl+Z/Ctrl+Y deshacen/rehacen."},
	{"Save sprite to project", "Salvar sprite no projeto", "Guardar sprite en el proyecto"},
	{"Choose .pal palette...", "Escolher paleta .pal...", "Elegir paleta .pal..."},
	{"Path of the working PNG sent to the external editor.", "Caminho do PNG de trabalho enviado ao editor externo.", "Ruta del PNG de trabajo enviado al editor externo."},
	{"Ready. Create or open a project to start.", "Pronto. Crie ou abra um projeto para começar.", "Listo. Cree o abra un proyecto para empezar."},
	{"Folder...", "Pasta...", "Carpeta..."},
	{"File...", "Arquivo...", "Archivo..."},
	{"Unsaved changes", "Alterações não salvas", "Cambios sin guardar"},
	{"Choose ", "Escolher ", "Elegir "},
	{"Filter:", "Filtrar:", "Filtrar:"},
	{"Create project", "Criar projeto", "Crear proyecto"},
	{"Install", "Instalar", "Instalar"},
	{"not edit.", "não edit.", "no edit."},
	{"&New project...\tCtrl+N", "&Novo projeto...\tCtrl+N", "&Nuevo proyecto...\tCtrl+N"},
	{"&Open project...\tCtrl+O", "&Abrir projeto...\tCtrl+O", "&Abrir proyecto...\tCtrl+O"},
	{"&Extract all sprites", "&Extrair todos os sprites", "&Extraer todos los sprites"},
	{"&Save sprite\tCtrl+S", "&Salvar sprite\tCtrl+S", "&Guardar sprite\tCtrl+S"},
	{"E&xit", "Sai&r", "&Salir"},
	{"&Project", "&Projeto", "&Proyecto"},
	{"&Undo\tCtrl+Z", "&Desfazer\tCtrl+Z", "&Deshacer\tCtrl+Z"},
	{"Re&do\tCtrl+Y", "Re&fazer\tCtrl+Y", "Re&hacer\tCtrl+Y"},
	{"&Revert sprite to original", "&Reverter sprite ao original", "&Revertir sprite al original"},
	{"Import &indexed PNG...", "Importar PNG &indexado...", "Importar PNG &indexado..."},
	{"Import &RGBA PNG (exact mapping)...", "Importar PNG &RGBA (mapeamento exato)...", "Importar PNG &RGBA (mapeo exacto)..."},
	{"&Export working indexed PNG...", "&Exportar PNG indexado de trabalho...", "&Exportar PNG indexado de trabajo..."},
	{"Open in &external editor", "Abrir no &editor externo", "Abrir en &editor externo"},
	{"&Import external changes", "&Importar alterações externas", "&Importar cambios externos"},
	{"&Edit", "&Editar", "&Editar"},
	{"Compare original/edited", "Comparar original/editado", "Comparar original/editado"},
	{"Next sprite\tPage Down", "Próximo sprite\tPage Down", "Siguiente sprite\tPage Down"},
	{"Previous sprite\tPage Up", "Sprite anterior\tPage Up", "Sprite anterior\tPage Up"},
	{"&View", "E&xibir", "&Ver"},
	{"&Palette", "&Paleta", "&Paleta"},
	{"&Variation", "&Variação", "&Variación"},
	{"UNI2 palettes (*.pal)", "Paletas UNI2 (*.pal)", "Paletas UNI2 (*.pal)"},
	{"BMP Cutter3 (*.cg)", "BMP Cutter3 (*.cg)", "BMP Cutter3 (*.cg)"},
	{"PAniDataFile (*.pat)", "PAniDataFile (*.pat)", "PAniDataFile (*.pat)"},
	{"Hantei6DataFile (*.ha6)", "Hantei6DataFile (*.ha6)", "Hantei6DataFile (*.ha6)"},
	{"All files (*.*)", "Todos os arquivos (*.*)", "Todos los archivos (*.*)"},
	{"EDITED", "EDITADO", "EDITADO"},
	{"ORIGINAL", "ORIGINAL", "ORIGINAL"},
	{"_Project", "_Projeto", "_Proyecto"},
	{"_Edit", "_Editar", "_Editar"},
	{"_View", "_Exibir", "_Ver"},
	{"_Palette", "_Paleta", "_Paleta"},
	{"_Variation", "_Variação", "_Variación"},
	{"The selected sprite has unsaved changes.\n\nSave before continuing? If you discard, the current painting will be lost.", "O sprite selecionado tem alterações não salvas.\n\nSalvar antes de continuar? Se descartar, a pintura atual será perdida.", "El sprite seleccionado tiene cambios sin guardar.\n\n¿Guardar antes de continuar? Si lo descarta, se perderá el dibujo actual."},
	{"Dimensions", "Dimensões", "Dimensiones"},
	{"Format", "Formato", "Formato"},
	{"Palette", "Paleta", "Paleta"},
	{"Animations", "Animações", "Animaciones"},
	{"* edited", "* editado", "* editado"},
	{"No visible sprite to select.", "Nenhum sprite visível para selecionar.", "Ningún sprite visible para seleccionar."},
	{"Zoom +", "Zoom +", "Zoom +"},
	{"Zoom -", "Zoom -", "Zoom -"},
	{"Dark mode", "Modo escuro", "Modo oscuro"},
	{"Dark mode enabled.", "Modo escuro ativado.", "Modo oscuro activado."},
	{"Dark mode disabled.", "Modo escuro desativado.", "Modo oscuro desactivado."},
};

std::string normalizeLang(const char* value)
{
	if (value == nullptr || *value == '\0')
		return std::string();
	std::string lang(value);
	for (char& ch : lang)
	{
		if (ch == '_') ch = '-';
		else if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
	}
	return lang;
}

const char* detectLanguage()
{
	const char* env = std::getenv("UNI2_UI_LANG");
	if (env == nullptr || *env == '\0')
	{
		env = std::getenv("LC_ALL");
		if (env == nullptr || *env == '\0')
			env = std::getenv("LC_MESSAGES");
		if (env == nullptr || *env == '\0')
			env = std::getenv("LANG");
	}
	const std::string lang = normalizeLang(env);
	if (lang.rfind("pt", 0) == 0)
		return "pt-BR";
	if (lang.rfind("es", 0) == 0)
		return "es";
	return "en";
}

#ifdef _WIN32
// Win32 frontend uses ANSI APIs; convert UTF-8 translations to the active ANSI
// code page so accented characters display correctly on non-UTF-8 systems.
std::string toAnsi(const std::string& utf8)
{
	if (utf8.empty())
		return utf8;
	const int wideLen = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), nullptr, 0);
	if (wideLen <= 0)
		return utf8;
	std::wstring wide(static_cast<size_t>(wideLen), L'\0');
	MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), &wide[0], wideLen);
	const int ansiLen = WideCharToMultiByte(CP_ACP, 0, wide.c_str(), wideLen, nullptr, 0, nullptr, nullptr);
	if (ansiLen <= 0)
		return utf8;
	std::string ansi(static_cast<size_t>(ansiLen), '\0');
	WideCharToMultiByte(CP_ACP, 0, wide.c_str(), wideLen, &ansi[0], ansiLen, nullptr, nullptr);
	return ansi;
}
#endif

const std::unordered_map<std::string, std::string>& table()
{
	static const std::unordered_map<std::string, std::string> map = [] {
		const std::string lang = detectLanguage();
		std::unordered_map<std::string, std::string> result;
		for (const Entry& entry : kEntries)
		{
			const char* translated = nullptr;
			if (lang == "pt-BR") translated = entry.pt;
			else if (lang == "es") translated = entry.es;
			if (translated == nullptr || std::strcmp(translated, entry.en) == 0)
				continue;
#ifdef _WIN32
			result.emplace(entry.en, toAnsi(translated));
#else
			result.emplace(entry.en, translated);
#endif
		}
		return result;
	}();
	return map;
}

} // namespace

const char* text(const char* english)
{
	if (english == nullptr)
		return "";
	const auto& map = table();
	const auto it = map.find(english);
	return it != map.end() ? it->second.c_str() : english;
}

const char* language()
{
	static const std::string lang = detectLanguage();
	return lang.c_str();
}

} // namespace ui
} // namespace uni2
