> Documento en español (es). La versión canónica en inglés está en [../EDITOR_GUIDE.md](../EDITOR_GUIDE.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Guía del editor

Uni2-ModSprites-Addon tiene dos interfaces de escritorio que comparten `EditorModel`:

- **GTK 3** en Linux (`uni2-sprite-editor`)
- **Win32/GDI** en Windows (`uni2-sprite-editor.exe`)

Ambas editan píxeles indexados reales dentro de un proyecto. Las funciones ausentes en alguna de las interfaces se enumeran al final.

## Idioma e inglés predeterminado

Todo el repositorio está escrito en **inglés de forma predeterminada**; la documentación en portugués (`pt-BR`) y español (`es`) está disponible en `docs/pt-BR/` y `docs/es/` y en los enlaces de idioma del README.

La interfaz de escritorio está en inglés de forma predeterminada. Puede cambiar las etiquetas de la interfaz a portugués o español con la variable de entorno `UNI2_UI_LANG` (valores `en`, `pt-BR` / `pt`, `es`). Si no está definida, se usa `LC_ALL`/`LANG` que empiece por `pt` o `es`; en caso contrario, inglés.

```bash
UNI2_UI_LANG=pt-BR ./build/uni2-sprite-editor
UNI2_UI_LANG=es ./build/uni2-sprite-editor
```

La CLI, los esquemas MCP y los nombres de campos JSON están siempre en inglés (contrato de máquina). La documentación de usuario localizada está en [pt-BR](../pt-BR/README.md) y [es](README.md) cuando se consulta el conjunto completo de documentación.

## Modo oscuro (GTK 3)

El editor GTK 3 usa el tema Adwaita incluido y admite una variante clara y una oscura:

- **Ver → Modo oscuro** cambia toda la interfaz entre claro y oscuro en tiempo de ejecución.
- El AppImage de Linux usa **oscuro** de forma predeterminada, salvo que el escritorio informe explícitamente la preferencia `prefer-light` de esquema de colores (el hook GTK de linuxdeploy normalmente recurre al claro cuando no se informa ninguna preferencia).
- Defina `UNI2_UI_THEME=dark` o `UNI2_UI_THEME=light` para forzar el tema inicial (sobrescribe la preferencia del escritorio y funciona tanto en compilaciones locales como en el AppImage). Sin definirlo, una compilación local conserva el tema GTK del sistema y el elemento de menú refleja su brillo; al activar la opción, el editor pasa a usar Adwaita.
- La interfaz Win32 usa controles nativos y no tiene conmutador de tema claro/oscuro.

```bash
UNI2_UI_THEME=light ./Uni2-ModSprites-Addon-0.3.0-x86_64.AppImage
UNI2_UI_THEME=dark ./build/uni2-sprite-editor
```

La lista *Background* de la barra de herramientas es independiente: solo cambia el fondo del lienzo del sprite para inspección.

## Inicio rápido

1. **Nuevo proyecto** (`Ctrl+N` en Win32 / botón *Nuevo* de la barra de herramientas): elija una carpeta de proyecto, un nombre de proyecto, el `chrNNN.cg` obligatorio y, opcionalmente, `chrNNN.pal` (de serie), `chrNNN.pat`, `chrNNN.ha6` y un `.pal` personalizado. Deje marcada *Extraer todos los sprites inmediatamente* (predeterminado).
2. La lista de sprites se llena con ID, dimensiones, formato, indicador de paleta, fotogramas, animaciones y estado de modificación. Las miniaturas son vistas previas indexadas de 8 bits renderizadas con la paleta activa.
3. Seleccione un sprite. El lienzo renderiza el sprite de trabajo con el fondo seleccionado (ajedrezado de forma predeterminada).
4. Pinte con el botón izquierdo del ratón (presione y arrastre para dibujar una línea), elija un índice con el botón derecho del ratón o haga clic en una muestra de color del panel de paleta activa.
5. **Guardar sprite** (`Ctrl+S` en Win32) escribe el PNG indexado editado en `edits/sprites/NNNN.png` y actualiza `edits/edits.json`. Al guardar, se valida primero el mapa de bits frente a los spans del `.cg` original; las ediciones no representables se rechazan y nunca se registran.
6. **Validar** comprueba la integridad del proyecto, reconstruye el `.cg` en memoria, lo vuelve a analizar y verifica los datos no editados y el round-trip.
7. **Construir paquete** escribe un paquete de variación Tipo B (manifiesto formato 2: `manifest.json`, `.cg` reconstruido, `palette.pal` opcional) para UNI2-IM.
8. **Instalar paquete** (diálogo de confirmación) copia un paquete validado en `<UNI2-IM>/Packs/ModSprites/<CharacterFolder>/<VariationName>/`; nunca escribe en la carpeta `data/` del juego (el add-on genera la `Palettes/<CharacterFolder>/<VariationName>.pal` seleccionable).

## Controles del lienzo

| Acción | Efecto |
|---|---|
| Clic izquierdo / arrastrar | pinta el índice de paleta actual (índice 0 = transparente) |
| Clic derecho | toma la muestra del índice de paleta bajo el cursor |
| Zoom + / − / 1x | escalado del lienzo por vecino más cercano |
| Fondo | ajedrezado, transparente, oscuro, claro (solo visualización) |
| Comparar | original frente al sprite de trabajo, lado a lado |
| Filtro | filtro de subcadena sobre ID/nombres de sprites; *Solo sprites modificados* |
| Deshacer / Rehacer | historial de píxeles en memoria (no se guarda hasta *Guardar sprite*) |
| Revertir | elimina la edición guardada del sprite seleccionado |
| Importar PNG | importa un PNG indexado de 8 bits (se comprueban dimensiones y spans) |
| Editor externo | exporta el PNG indexado de trabajo, lo abre en el editor del sistema operativo y luego use *Importar externo* |
| Paleta | elige un `.pal` personalizado para el proyecto o restablece a la fila 0 de la paleta de serie / paleta integrada |

El índice de píxel 0 siempre es transparente. La pintura usa índices de paleta, nunca RGB, de modo que los intercambios de paleta del juego siguen funcionando. Los píxeles fuera de los spans de alineación almacenados son implícitamente transparentes y no se pueden pintar: la llamada de pintura se ignora y el error de importación explica la coordenada exacta.

## Uso del panel de paleta

- La paleta activa se resuelve en este orden: `palette/palette.pal` personalizada del proyecto → fila 0 del `.pal` de serie → paleta integrada de `.cg` (alfa forzado a opaco).
- Hacer clic en una muestra selecciona el índice de pincel mostrado en el panel de paleta.
- *Elegir .pal* carga un `.pal` personalizado de UNI2-IM (1024 bytes sin formato, `UIPL` heredado, contenedor con contador y bloque/cola de efectos `UI2E` opcional) o la fila 0 de un `.pal` de serie; *Restablecer* restaura la paleta de serie/integrada.
- Cambiar la paleta afecta a las vistas previas y a las tablas de paleta de los PNG indexados que se escriben al guardar; no reescribe los píxeles de los sprites. Para colorear sprites dentro del juego, incluya `palette.pal` en el paquete de variación o distribuya un `.pal` por separado (consulte [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md)).

Nota: los controles actuales de paleta son primitivas de la paleta del proyecto. El PAL Color Studio más completo (biblioteca de paletas, editor de color, vista previa en vivo, variaciones, historial) está documentado como planificado en [PALETTE_STUDIO.md](PALETTE_STUDIO.md) y [ROADMAP.md](ROADMAP.md); todavía no está implementado en la interfaz de escritorio.

## Guardado y límites

- Guardar no modifica `original/` ni ningún archivo del juego.
- Las dimensiones del PNG importado deben ser exactamente iguales a las del sprite extraído (sin redimensionar, sin spans nuevos).
- La importación de PNG RGBA solo se acepta cuando cada color opaco se asigna de forma inequívoca a un índice de la paleta activa; el resultado se sigue almacenando como PNG indexado (sin cuantización).
- En GTK 3, el editor admite deshacer/rehacer, zoom, fondo, comparación, selección de paleta, importación, editor externo y diálogos de construcción/instalación de paquetes. La interfaz Win32 construye sus formularios con controles comunes y diálogos de archivo nativos; las pruebas automatizadas ejercitan el `EditorModel` compartido.
- La selección y el renderizado dentro del juego de una variación construida deben probarse manualmente con el add-on nativo de UNI2-IM; consulte la lista de verificación manual en [MOD_BUILDING.md](MOD_BUILDING.md).

## Atajos de teclado (interfaz Win32)

| Atajo | Acción |
|---|---|
| `Ctrl+O` | abrir carpeta de proyecto |
| `Ctrl+S` | guardar sprite |
| `Ctrl+Z` / `Ctrl+Y` | deshacer / rehacer |
| `Page Up` / `Page Down` | sprite anterior / siguiente |
| `Ctrl++` / `Ctrl+-` | acercar / alejar |

## Documentación relacionada

- [PROJECT_FORMAT.md](PROJECT_FORMAT.md) — archivos que lee y escribe el editor
- [SPRITE_EXTRACTION.md](SPRITE_EXTRACTION.md), [SPRITE_RECONSTRUCTION.md](SPRITE_RECONSTRUCTION.md)
- [MOD_BUILDING.md](MOD_BUILDING.md) — ensamblar el Mod a partir de paquetes construidos
- [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md) — formatos de paleta e integración con Palettes de UNI2-IM
