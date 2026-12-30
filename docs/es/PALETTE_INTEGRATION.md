> Documento en español (es). La versión canónica en inglés está en [../PALETTE_INTEGRATION.md](../PALETTE_INTEGRATION.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Paletas e Integración con UNI2-IM

Este documento cubre las primitivas de paleta que existen actualmente y cómo **Uni2-ModSprites-Addon** integra
variaciones de sprites con [UNI2-IM (UNI2-Improvement-Mod)](https://github.com/Zanaylo/UNI2-Improvement-Mod). Un
estudio completo de edición de paletas (PAL Color Studio) es un módulo separado planificado; consulte
[ROADMAP.md](ROADMAP.md).

## Formatos de paleta

| Archivo | Estructura | Usado por |
|---|---|---|
| `chrNNN.pal` (original) | encabezado de 16 bytes + 130 filas × 256 colores × 4 bytes (133136 bytes) | paletas originales del juego; la fila 0 es la paleta de vista previa predeterminada |
| `.pal` de 1024 bytes | 256 entradas RGBA (+ bloque de metadatos en las paletas de UNI2-IM) | paletas personalizadas en `UNI2-IM/Palettes/<Character>/`; paleta del proyecto |
| Paletas integradas de `.cg` | ocho paletas de 1024 bytes en el desplazamiento `0x14`, B,G,R,A | paleta de vista previa de respaldo |

El índice 0 siempre es transparente (el byte alfa de las paletas originales no se usa como transparencia del sprite).

### Comandos de paleta del proyecto

- CLI: `uni2-sprite palette set --project DIR --pal FILE.pal`, `palette reset`, `palette info`.
- MCP: `palette_write_custom` (escribe una paleta de 1024 bytes en el proyecto), `palette_set_project` (la adjunta y
  usa para las vistas previas), `palette_clear_project`, `palette_project_info`.
- Las vistas previas renderizadas vía CLI/MCP/editor usan la paleta personalizada si está adjunta; si no, la fila 0
  original; si no, la paleta integrada del `.cg`.

## Variaciones Type B y el add-on nativo

Un paquete Type B (consulte [FORMAT_SUPPORT.md](FORMAT_SUPPORT.md)) es una carpeta dentro de
`Palettes/<CharacterFolder>/`:

```
UNI2-IM/Palettes/<CharacterFolder>/<VariationName>/
  manifest.json
  sprites/chrNNN.cg
  palette.pal (opcional)
```

Los paquetes actuales usan manifiesto formato 2. Los paquetes heredados formato 1 con vistas previas
`sprites/NNNN.png` editadas siguen siendo legibles por la validación y pueden migrarse con `tools/assemble_mod.py`,
que solo escribe `manifest.json`, el `.cg` y el `palette.pal` opcional en `Palettes`.

### Add-on de UNI2-IM (`Uni2-ModSprites-Addon`)

El proyecto incluye un add-on híbrido para la API de add-on v7 y la API de UI Lua de UNI2-IM, instalado en
`UNI2-IM/Addons/Uni2-ModSprites-Addon/`:

- `addon.ini` — manifiesto con `Id = uni2-modsprites-addon`, `Entry = menu.lua`,
  `Native = Uni2ModSpritesAddon.dll`, y las configuraciones `Enabled` (toggle, predeterminado `true`) y
  `Variation` (selector de texto, predeterminado vacío) en la sección `Addon.uni2-modsprites-addon`.
- `menu.lua` — companion de UI Lua que se carga primero. Registra la ventana **Sprite Variations** en las tarjetas
  del launcher `F1 -> Mod` de UNI2-IM, lista los paquetes de `catalog.json` por personaje (con el formato del
  manifiesto de cada paquete y los candidatos inválidos con su problema), muestra el marcador activo de `state.json` y ofrece **Usar** por variación, **Usar
  ninguna (original)** por personaje, **Automático** / **Ninguna** globales, el botón **Activar variaciones de
  sprites** y **Actualizar paquetes**. Escribe `Enabled` / `Variation` mediante `uni2.config` y crea
  `apply.request` / `rescan.request`; un botón **Diagnostics** por variación escribe `diagnostics.request`. Nunca
  valida paquetes ni escribe archivos `.cg`/`.pal` por sí mismo.
- `Uni2ModSpritesAddon.dll` — exporta `UNI2_AddonInit` y `UNI2_AddonShutdown`; no se usa ningún hook de UNI2-IM ni
  parche del juego.

Al iniciar el juego (`UNI2_AddonInit`) el add-on nativo:

1. Lee su configuración del host de UNI2-IM (`Addon.uni2-modsprites-addon` / `Enabled`, `Variation`).
2. Escanea `UNI2-IM/Palettes/<CharacterFolder>/<VariationFolder>/` con la misma validación Type B usada por la CLI
   (manifiesto `uni2-sprite-variant` formato 2, o formato heredado 1, personaje correspondiente, flags de
   seguridad `gameplayDataModified=false`, `ha6Modified=false`, `scriptFilesModified=false`,
   `allowedTargetsOnly=true`, destino de asset `data/chrNNN/chrNNN.cg`, metadatos de sprites compatibles con los
   límites del `.cg`, rutas relativas seguras, verificación de tamaño, SHA-256 verificado de nuevo antes de
   instalar; un `manifest.palette` opcional debe tener `path` exactamente `palette.pal`, tamaño y SHA-256 válidos y
   analizarse con el analizador `.pal`). Los paquetes inválidos se registran en el log y se conservan en
   `catalog.json` con `valid=false` y su problema.
3. Elige paquetes por personaje:
   - Si `Variation` está vacío, el paquete de un personaje se aplica automáticamente solo cuando existe
     **exactamente un** paquete válido para ese personaje; varios paquetes sin selector producen un aviso y no se
     aplica ninguno. El valor explícito `none` no aplica variaciones.
   - Si `Variation` está definido, acepta selectores separados por coma/punto y coma/barra que coinciden con
     `<CharacterFolder>/<VariationFolder>`, `<CharacterFolder>/<manifest.id>`,
     `<CharacterFolder>/<manifest.name>`, `<chrNNN>/<...>`, o una carpeta/ID/nombre de variación único. Las
     coincidencias ambiguas se ignoran con un aviso.
4. Escribe `UNI2-IM/Addons/Uni2-ModSprites-Addon/catalog.json` (personajes, carpetas/etiquetas/ids de variación,
   validez, `manifestFormat` y `palette` / `paletteTarget`), usado por `menu.lua`, y materializa el `sprites/chrNNN.cg` de cada
   paquete seleccionado en `UNI2-IM/Mods/data/chrNNN/chrNNN.cg`. Cuando el paquete declara `palette.pal`, el add-on
   sintetiza una paleta de juego contada de 130 filas (cabecera de 16 bytes `{0x0000ffff,1,0,130}` + 130 filas
   idénticas con alfa 255, 133136 bytes) y la instala atómicamente junto con el `.cg` en
   `UNI2-IM/Mods/data/chrNNN/chrNNN.pal` (archivo temporal + rename atómico), donde la capa de overrides de archivos
   ya existente de UNI2-IM lo carga. Solo se sobrescribe la paleta de batalla `data/chrNNN/chrNNN.pal`;
   `_csel/chrNNN.pal` y `_coloredit/chrNNN.pal` nunca se escriben. El destino de la paleta se deriva del destino
   `.cg` sustituyendo `.cg` por `.pal` y debe ser un destino gestionado; los candidatos cuyo destino de paleta
   entra en conflicto con el destino `.cg` o `.pal` de otro candidato se omiten.
5. Registra los archivos gestionados en `UNI2-IM/Addons/Uni2-ModSprites-Addon/state.json` (`target`, `sha256`,
   `size`, `variant`). Cuando el add-on se desactiva, un paquete se deselecciona/se elimina o su manifiesto cambia,
   el add-on elimina solo archivos `Mods/data/chrNNN/chrNNN.cg` / `.pal` que él mismo instaló y cuyo SHA-256 actual
   sigue coincidiendo con el hash registrado (la eliminación de paleta gestionada registra `removed managed
   palette`). Los archivos `.cg` o `.pal` no gestionados preexistentes nunca se sobrescriben ni se eliminan; un
   `.cg` o `.pal` no gestionado bloquea el par completo (`skipped == 2`) con un aviso, y los archivos modificados
   fuera del add-on se dejan intactos con un aviso.

Mientras el juego se ejecuta, el callback nativo `OnFrame` consulta `apply.request`, `rescan.request` y
`diagnostics.request` cada ~400 ms y los consume: `apply` relee la configuración y reaplica las selecciones de
inmediato; `rescan` regenera el catálogo y reaplica; `diagnostics.request` (`<selector>|<language>`) resuelve el
selector a un paquete válido y entrega la exportación a un hilo de trabajo en segundo plano de baja prioridad. El
hilo escribe una carpeta genérica de diagnósticos en
`UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/` con `paletteMode=original` y nunca llama
a APIs del host; `OnFrame` recoge la finalización en el hilo del juego, registra el resultado o error en el log,
muestra un toast y el archivo de petición ya se consumió cuando arranca el hilo. Solo se ejecuta una exportación a
la vez (una nueva solicitud se consume y se ignora con un aviso) y el hilo se espera al cerrar, así que el bucle de
frames del juego nunca se bloquea por la exportación de imágenes/máscaras que tarda varios segundos. El menú recarga
`state.json` cada ~250 ms para actualizar marcadores y el recuento de overrides sin reiniciar el juego.

### Comportamiento y límites

- El add-on **no** añade entradas a la lista **Palettes** del juego de UNI2-IM. La selección de variación se hace
  en el menú **Sprite Variations** o mediante `Enabled` / `Variation` del add-on. Cuando un paquete seleccionado
  incluye un `palette.pal` válido, el add-on sobrescribe además la paleta de batalla
  `Mods/data/chrNNN/chrNNN.pal` (paleta de juego sintetizada de 130 filas instalada atómicamente con el `.cg`); las
  paletas `_csel` y `_coloredit` quedan intactas, y un `.cg` o `.pal` no gestionado bloquea el par. Cada variación
  válida tiene también un botón **Diagnostics** que solicita una exportación de diagnósticos en segundo plano en la
  carpeta `diagnostics/` del add-on sin bloquear el juego.
- Cambiar `Enabled` o `Variation` desde el menú (o editando la configuración) lo detecta en vivo la consulta de
  peticiones nativa y se aplica en alrededor de un segundo; no hace falta reiniciar el juego.
- Un `.cg` se carga cuando el juego carga un personaje en la selección de personajes; los cambios de selección se
  aplican en la siguiente carga de personaje, no a mitad de partida, así que recargue el personaje si ya estaba
  cargado.
- El archivo de sprites es por personaje (global), mientras que las paletas normales son por jugador. Si P1 y P2
  eligen el mismo personaje, ambos comparten el `.cg` instalado; no pueden estar activas dos variaciones de sprite
  distintas de un personaje a la vez.
- El add-on solo instala `Mods/data/chrNNN/chrNNN.cg` y, para paquetes con `palette.pal` válido, el
  `Mods/data/chrNNN/chrNNN.pal` sintetizado; `.ha6`, `.pat`, datos de gameplay y scripts no se tocan. Los binarios
  de UNI2-IM no se reemplazan ni modifican por este proyecto.
- `UNI2_AddonShutdown` deja los overrides gestionados instalados en `Mods/data` para que recargar el add-on no
  muestre el arte original; se eliminan en la siguiente aplicación o inicio cuando están desactivados/deseleccionados
  o cuando se quita el paquete.
- Como `addon.ini` declara `Entry = menu.lua`, el script Lua se carga antes de la DLL nativa; un error de
  sintaxis/ejecución Lua impediría cargar la parte nativa. El contrato unitario, `luac -p` y
  `tools/check_repo.py` protegen el script.

### Instalación (manual, con copia de seguridad)

Compile el add-on con el objetivo CMake `uni2_modsprites_addon` (Win32) o `tools/build_mod.ps1`, y después copie la
carpeta preparada en una instalación existente de UNI2-IM:

```text
UNI2-IM/Addons/Uni2-ModSprites-Addon/
  addon.ini
  menu.lua
  Uni2ModSpritesAddon.dll
```

Instale un paquete en la misma raíz de UNI2-IM con
`uni2-sprite package install --package <dir> --root <UNI2-IM>` o el diálogo de instalación del editor (ambos
requieren una raíz de UNI2-IM existente, escriben solo en `UNI2-IM/Palettes/<Character>/<Variation>/` y nunca
sobrescriben sin `--force`). Haga una copia de seguridad de `UNI2-IM/` antes de instalar contenido personalizado.
Inicie el juego, abra `F1 -> Mod -> Sprite Variations` (o defina `Enabled` / `Variation` en
`UNI2-IM/Config/Mod.ini`) y elija la variación; el add-on la aplica en vivo. El mismo menú tiene **Diagnostics**
por variación válida; las salidas van a la carpeta `diagnostics/` del add-on.

### Estado de verificación

| Comprobación | Estado |
|---|---|
| Prueba unitaria `addon_apply_variation` (Linux) | aprobada, cubriendo aplicación, idempotencia, desactivación/eliminación, protección de archivos no gestionados y comportamiento de selectores |
| Prueba unitaria `addon_catalog_and_none_selector` (Linux) | aprobada, cubriendo la escritura de `catalog.json`, candidatos inválidos con problemas, selector `none` y tratamiento de peticiones del menú |
| Prueba unitaria `addon_palette_override` (Linux) | aprobada, cubriendo validación de `manifest.palette`, síntesis de `.pal` de 130 filas, par atómico `.cg`+`.pal`, bloqueo por archivo no gestionado, conflictos de destino y eliminación de paleta gestionada |
| Prueba unitaria `addon_diagnostics_export` (Linux) | aprobada, cubriendo la lectura con `takeDiagnosticsRequest` (recorte del selector, idioma predeterminado, eliminación de la petición), selectores desconocidos, nombres de artefactos y README localizado en `diagnostics/` |
| Cableado del hilo de trabajo Win32 (`AddonEntry.cpp`) | compilado en cross-build; tabla de importaciones comprobada para `CreateThread`, `SetThreadPriority`, `WaitForSingleObject` y APIs de sección crítica. El comportamiento sin bloqueo dentro del juego está **En investigación** |
| Prueba unitaria `addon_menu_lua_contract` (Linux, stub de host Lua 5.4) | aprobada, cubriendo registro de la ventana, botones Usar/Ninguna por personaje, Automático/Ninguna, actualización, escritura del botón/petición de Diagnostics y ruta de instalación/peticiones |
| Comprobación de sintaxis Lua (`luac -p src/addon/menu.lua`) | aprobada con Lua 5.4 |
| Prueba de humo materializando un paquete Type B en un diseño desechable de UNI2-IM | aprobada (instaló `Mods/data/chrNNN/chrNNN.cg` y, con paleta, `.pal` sintetizado; el SHA-256 coincidió; segunda ejecución idempotente) |
| Cross-build MinGW i686 de `Uni2ModSpritesAddon.dll` + `tools/verify_addon.py` | aprobada (DLL PE32 i386, exporta `UNI2_AddonInit`, `UNI2_AddonShutdown`, importa solo `KERNEL32.dll`/`msvcrt.dll`) |
| Compilación MSVC de la DLL del add-on | realizada por el CI de Windows; no realizada en el entorno de desarrollo Linux |
| Carga en el host real de UNI2-IM, renderizado en partida, captura de paleta y clic en Diagnostics del menú | no realizada aquí (lista de verificación manual en [MOD_BUILDING.md](MOD_BUILDING.md)); estado **En investigación** |

## PAL Color Studio planificado

El flujo de paletas más rico (biblioteca de paletas, editor de colores indexados, vista previa en vivo sobre los
sprites, variaciones automáticas, historial/undo-redo, proyectos de paleta, herramientas MCP de paleta, Skills) está
especificado en el prompt del módulo restante y aún no está implementado más allá de las primitivas anteriores.
Consulte [ROADMAP.md](ROADMAP.md).
