> Documento en español (es). La versión canónica en inglés está en [../FORMAT_SUPPORT.md](../FORMAT_SUPPORT.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Soporte de formatos

Niveles de soporte: **Completo** = analizado y escrito bajo reglas de seguridad definidas; **Solo lectura** = analizado solo para información; **No soportado** = catalogado/bloqueado.

| Formato | Lectura | Escritura | Notas |
|---|---|---|---|
| `.cg` (banco de sprites de batalla BMP Cutter3) | Completo | Completo para imágenes 8bpp con spans inline `typeId == 0` | solo escrituras de píxeles in-place; idéntico byte a byte cuando no hay ediciones |
| `.pal` (paleta de stock, p. ej. `chrNNN.pal`) | Completo | Solo lectura en el núcleo; el add-on genera archivos `.pal` seleccionables de UNI2-IM bajo `Palettes/` desde la paleta del paquete o el respaldo incrustado del `.cg` | Cabecera de 16 bytes + 130 filas × 1024 bytes |
| `.pal` (paleta personalizada UNI2-IM) | Completo | Mediante paleta del paquete (1024 bytes) | creada con `palette_write_custom` / `palette set` |
| `.pat` | Estructural/estadísticas | Nunca | Atlas por capas de color verdadero DXT5; solo lectura |
| `.ha6` | Secuencias/fotogramas/referencias de capas | Nunca | los nombres conservan solo una vista previa ASCII (Shift-JIS no se decodifica) |
| `.png` | Indexado 8 bits + RGBA 8 bits | Indexado 8 bits + vista previa RGBA estricta | el indexado conserva los índices de paleta |
| `project.json` | Completo | Completo | formato 1 |
| `manifest.json` (paquete de variación) | Completo | Completo | formato 2, formato heredado 1 legible, kind `uni2-sprite-variant` |

## Detalles de `.cg`

- Cabecera: paletas incrustadas en `0x14` (ocho paletas de 1024 bytes, R,G,B,A), tabla de imágenes en `0x2014`.
- Cada imagen: nombre, tamaño de lienzo, rectángulo de límites, id de tipo, bpp, lista de alineación (spans).
- Los píxeles dentro de los spans son índices de paleta sin procesar; los píxeles fuera de los spans son implícitamente transparentes (índice 0) y no tienen almacenamiento. El índice 0 es siempre transparente.
- Editable solo cuando: `bpp == 8`, `typeId == 0`, todos los spans son inline, `copyFlag == 0`, sin superposiciones, sin fuera de límites. En caso contrario `inPlaceSafe` es false y se rechaza la reconstrucción/empaquetado.
- Resultado de stock en los 28 personajes: 603–1598 imágenes por archivo, 0 imágenes no soportadas, 0 imágenes sin usar, 0 superposiciones, 0 spans fuera de límites, `inPlaceSafe=true`.

## `.pat` y `.ha6`

Ambos se analizan en modo de solo lectura. `.pat` aporta estadísticas `pat_layer_uses`. `.ha6` aporta secuencias (`id`, vista previa ASCII del nombre, recuento de fotogramas, duración total, recuentos de capas cg/pat, ids de sprites). Etiquetas `.ha6` conocidas: `ATBC`, `ATRF` (carga útil de 4 bytes), `ATS3`, `ATS5`, `ATS6` (carga útil de 0 bytes). `PPTP` (visto en las partes 992+) se cuenta pero su semántica no se decodifica. Los nombres no ASCII sin procesar no se emiten directamente en JSON (para mantener UTF-8 válido).

## No soportado / desconocido

- Codificaciones `.cg` distintas de 8bpp typeId 0 spans inline.
- Decodificación Shift-JIS/CP932 de nombres `.ha6`.
- Semántica de `PPTP`.
- Edición de `.pat` (fuera de alcance; nunca permitida).
- Cualquier archivo de juego (`.txt`, scripts, datos de movimientos) — nunca se lee ni se escribe como destino de edición. Los paquetes de variación aceptan solo tres destinos de recursos propiedad de la batalla: `data/chrNNN/chrNNN.cg` (obligatorio, primer activo), `data/_csel/csel_chrNNN.cg` (opcional) y `grpdat/Network/new/avater/ava_chrNNN.cg` (opcional); `.pat`, `.ha6` y cualquier otro destino se rechazan.

## Diseño del paquete (Tipo B)

```
<outputRoot>/<CharacterFolder>/<VariantName>/
  manifest.json
  sprites/<chrNNN>.cg           (required battle archive, target data/chrNNN/chrNNN.cg)
  sprites/csel_chrNNN.cg        (optional, target data/_csel/csel_chrNNN.cg)
  sprites/ava_chrNNN.cg         (optional, target grpdat/Network/new/avater/ava_chrNNN.cg)
  palette.pal                   (optional, UNI2-IM palette)
```

Los paquetes actuales usan manifiesto formato 2 (`manifest.json`, activos `sprites/...` y `palette.pal` opcional). Los archivos opcionales `csel`/`ava` se derivan de plantillas originales opcionales suministradas al crear el proyecto (`--csel`/`--ava`): las ediciones coincidentes se aplican a sus imágenes mientras se preserva cada imagen sin coincidencia de la plantilla. Los paquetes heredados formato 1 (con vistas previas editadas `sprites/<NNNN>.png`) siguen siendo legibles por la validación y `tools/assemble_mod.py` los compila a manifiesto formato 2 antes de prepararlos en `UNI2-IM/Packs/ModSprites/<Character>/<Variation>/`; el formato 1 es solo de batalla. No se aceptan archivos `.png` en `Packs/ModSprites` ni en `Palettes` en la salida.

Diseño instalado de UNI2-IM (cuando el usuario confirma la instalación):

```
<UNI2-IM>/Packs/ModSprites/<CharacterFolder>/<VariantName>/{manifest.json,sprites/...,palette.pal?}
<UNI2-IM>/Palettes/<CharacterFolder>/<VariantName>.pal    (generated selectable palette, 1176 bytes)
```

Para cada paquete válido el add-on híbrido genera una paleta contada seleccionable de UNI2-IM en `Palettes/<CharacterFolder>/<VariantName>.pal` (cabecera de 16 bytes `{0x0000ffff,1,0,1}`, una fila RGBA de 1024 bytes, tráiler `UNI2IMPL` con nombre = carpeta de la variación). La fila proviene de la `palette.pal` del paquete cuando está presente; si no, de la paleta incrustada del `.cg` con índice 0 normalizado a `(0,140,74,255)` y alfa forzado opaco. Las paletas existentes idénticas se adoptan, las paletas gestionadas anteriormente se actualizan solo si no cambiaron, y cualquier colisión con un `.pal` no relacionado o modificado bloquea ese paquete y preserva el archivo. El add-on actual nunca instala `Mods/data/<chrNNN>/<chrNNN>.pal` ni `.cg`; los overrides `.pal`/`.cg` heredados gestionados en `Mods` del estado formato 1 (o de un estado formato 2 anterior) se eliminan verificados por hash durante la migración/aplicación.

El add-on híbrido de UNI2-IM (`UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}`) captura la selección local de paleta en el juego (hooks en `PaletteChoice::Apply`/`RememberFor`/`ForgetFor` y `ColourSlotMemory::Remember` más sondeo de INI/worn) y, solo durante la batalla, intercambia el `sprites/<chrNNN>.cg` validado correspondiente en memoria mediante un propietario de paleta en la sombra para el lado que lleva esa paleta generada lista (véase [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md)). Las selecciones stock, ajenas o vacías, los propietarios no jugadores y el lado online no local conservan el archivo original; la selección, la selección de personaje, el lobby y las vistas previas del selector siempre permanecen originales, y los archivos opcionales `csel`/`ava` se validan pero nunca se materializan. P1 y P2 resuelven por slot de personaje/propietario, así que cada lado puede llevar una variación distinta del mismo personaje. Un único hilo de trabajo en segundo plano escanea paquetes, verifica SHA-256, genera paletas, precarga los archivos de batalla seleccionados y escribe `catalog.json`/`status.json`/`state.json` formato 2 (los registros de paleta incluyen `battleTarget`, `battleSource`, `battleSha256`, `battleSize`, `active`); los archivos no gestionados preexistentes nunca se sobrescriben ni eliminan. Las paletas generadas se suprimen del intercambio online de paleta/lobby y solo el lado local puede activar una variación online. Cada variación válida tiene un botón **Diagnostics** que exporta una carpeta de diagnósticos bajo el directorio del add-on (consulte [DIAGNOSTICS_EXPORT.md](DIAGNOSTICS_EXPORT.md)).
