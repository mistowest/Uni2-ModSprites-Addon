> Documento en español (es). La versión canónica en inglés está en [../TECHNICAL_DECISIONS.md](../TECHNICAL_DECISIONS.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Decisiones técnicas

## TD-01: Edición de píxeles reales de sprites
**Decisión.** Todas las ediciones cambian índices de paleta en sprites `.cg` reales y se reconstruyen en un paquete `.cg` válido.
**Motivo.** Editar el mapa de bits indexado mantiene sin cambios las animaciones, la temporización de los golpes y la transparencia, y funciona con el flujo existente de Palettes de UNI2-IM, porque cada fotograma lee la misma estructura `.cg` y los mismos índices de paleta del sprite original.
**Consecuencia.** El arte debe caber en las dimensiones de imagen existentes y en los spans de alineación almacenados; se rechazan los píxeles nuevos fuera de los spans.

## TD-02: PNG indexado de 8 bits como formato de trabajo
**Decisión.** Los sprites extraídos son PNG indexados de 8 bits con los índices de paleta preservados. El PNG RGBA es un formato de vista previa/exportación; la importación RGBA solo se acepta cuando cada color se asigna de forma inequívoca a un índice de la paleta activa.
**Motivo.** Los píxeles de `.cg` son índices de paleta; la cuantización RGB cambiaría silenciosamente otros píxeles que comparten una entrada de paleta.
**Consecuencia.** Las herramientas que editan el PNG de trabajo deben preservar la tabla de paleta; el flujo de procesamiento verifica los índices al importar.

## TD-03: Solo reconstrucción en el lugar
**Decisión.** La reconstrucción sobrescribe solo los bytes de los spans de píxeles de las imágenes editadas en una copia del `.cg` original. No crea imágenes nuevas, no cambia dimensiones ni reescribe tablas.
**Motivo.** El archivo original se puede validar byte a byte: sin ediciones, la salida es igual a la entrada; con ediciones, solo difieren los bytes de píxeles modificados (auditado: edición de 2 píxeles → 2 bytes modificados en todos los personajes de serie).
**Consecuencia.** Todos los personajes de serie son `inPlaceSafe`; cualquier archivo con spans solapados o fuera de límites, `copyFlag != 0` u otras codificaciones se cataloga y nunca se escribe.

## TD-04: Trabajar solo con imágenes de 8bpp, `typeId == 0` y spans inline
**Decisión.** Restringir la edición a `bpp == 8`, `typeId == 0`, `copyFlag == 0`, con spans inline dentro del archivo y sin solapamientos. Todo lo demás se informa como no soportado.
**Motivo.** No se observaron otras codificaciones en los archivos de personajes de serie (0 no soportados entre 28 personajes) y haría falta una especificación del formato para escribirlas de forma segura.

## TD-05: Los spans dispersos son una máscara estricta
**Decisión.** Los píxeles fuera de los rectángulos de alineación de una imagen son implícitamente transparentes (índice 0) y no se pueden escribir. `CgFile::writeImage` rechaza cualquier píxel distinto de cero fuera de los spans; `Project::importSpriteImage` valida con `writeImage` antes de registrar una edición.
**Motivo.** Esos píxeles no tienen almacenamiento en el `.cg`; descartarlos silenciosamente corrompería las ediciones y rompería las garantías de round-trip.
**Consecuencia.** El arte debe caber en los rectángulos de alineación almacenados de cada pose revisada; las ediciones que pintarían fuera de ellos se rechazan.

## TD-06: GTK 3 y Win32/GDI como interfaces de escritorio
**Decisión.** Linux usa GTK 3 (pkg-config `gtk+-3.0`); Windows usa Win32/GDI con el subsistema `WIN32`. Ambas se basan en el `EditorModel` compartido.
**Motivo.** Los encabezados de desarrollo de Qt 6 Widgets no estaban disponibles en el entorno; GTK 3 sí estaba y Win32 no necesita dependencias externas. La interfaz de usuario debe funcionar en ambas familias de destino.
**Consecuencia.** Las interfaces son archivos específicos de cada plataforma (`GtkEditor.cpp`, `Win32Editor.cpp`) y no se afirma paridad de funciones más allá de lo que implementa cada una.

## TD-07: Estructura del paquete de variación (Tipo B)
**Decisión.** `<outputRoot>/<CharacterFolder>/<VariantName>/` que contiene `manifest.json`, `sprites/chrNNN.cg` y `palette.pal` opcional. Manifiesto de formato 2, tipo `uni2-sprite-variant`, con SHA-256/tamaño de cada activo, sprites editados solo como metadatos (`{id, width, height}`), información de la paleta e indicadores de seguridad. Los paquetes formato 1 (con vistas previas `sprites/NNNN.png` editadas) siguen siendo legibles para validación y migración heredadas.
**Motivo.** La carpeta se puede colocar directamente bajo `UNI2-IM/Palettes/<Character>/` y listar junto a los archivos `.pal`; conserva el `.cg` reconstruido completo además de un manifiesto revisable por una persona sin duplicar vistas previas de sprites (cientos de PNG por variación) dentro de `UNI2-IM/Palettes/`, donde UNI2-IM no las necesita. `tools/assemble_mod.py` compila entradas formato 1 o 2 a formato 2 para migrar paquetes existentes.
**Consecuencia.** El `.cg` ocupa ~30–143 MB por paquete; ese es el coste de una variante instalable autocontenida. El formato 2 elimina la carga de PNG por variación (hasta ~3,7 MB / 600–620 PNG en las muestras heredadas inspeccionadas) y mantiene la validación estricta: rechaza archivos `.png` y campos desconocidos de sprites, mientras que el formato heredado 1 conserva el hash/decode/round-trip de píxeles de los PNG.

## TD-08: Integración con UNI2-IM mediante un add-on híbrido (API v7 + UI Lua)
**Decisión.** Distribuir `addon.ini` + `menu.lua` + `Uni2ModSpritesAddon.dll` como un add-on híbrido en
`UNI2-IM/Addons/Uni2-ModSprites-Addon/`, usando la API pública de add-on v7 de UNI2-IM (`UNI2_AddonInit` /
`UNI2_AddonShutdown`) y la API de UI Lua. No se usa ningún árbol de código, parche de binario ni hook de UNI2-IM.
**Motivo.** El requisito es un add-on funcional con selector dentro del juego, no una compilación modificada de
UNI2-IM ni configuración editada a mano. La API nativa ofrece `modRootDir`, log, toasts, configuración
(`Addon.<Id>`) y callback de frame del host; la API Lua dibuja la ventana **Sprite Variations** en las tarjetas del
launcher `F1 -> Mod` usando `catalog.json` y `state.json` escritos por la DLL. Mantener la validación y la
materialización de `.cg` en código nativo conserva el núcleo comprobable y evita exponer escrituras de archivos al
script.
**Consecuencia.** Al iniciar, el add-on nativo escanea `UNI2-IM/Palettes/<Character>/<Variation>/`, valida
manifiestos Type B y hashes SHA-256, escribe `catalog.json` (incluidos candidatos inválidos y su problema) y copia
cada `sprites/chrNNN.cg` seleccionado a `UNI2-IM/Mods/data/chrNNN/chrNNN.cg`, donde el watcher de archivos de
UNI2-IM lo detecta. La selección usa las configuraciones `Enabled` y `Variation` (vacío aplica automáticamente
cuando existe exactamente un paquete válido para un personaje; `none` no aplica nada; si no, selectores separados por
coma/punto y coma/barra). El menú escribe esas configuraciones y `apply.request` / `rescan.request`; el callback
nativo `OnFrame` las consulta (~400 ms), así que los cambios se aplican en vivo sin reiniciar el juego. Consume
`diagnostics.request` y despacha la exportación a un hilo de trabajo en segundo plano de baja prioridad, recogiendo
la finalización en el hilo del juego para logs/toasts, de modo que la codificación de imágenes nunca bloquea el
bucle de frames. Cuando un paquete seleccionado declara `palette.pal`, el add-on valida su declaración (ruta,
tamaño, SHA-256, análisis) y sintetiza una paleta de juego contada de 130 filas (133136 bytes) instalada
atómicamente junto con el `.cg` en `UNI2-IM/Mods/data/chrNNN/chrNNN.pal` (solo la paleta de batalla; las paletas
`_csel` y `_coloredit` nunca se tocan). Los destinos `.cg` y `.pal` gestionados se registran en `state.json`;
desactivar/deseleccionar elimina solo overrides gestionados previamente e inalterados, y un `.cg` o `.pal` no
gestionado preexistente bloquea el par sin sobrescribir nada. El add-on no añade entradas a la lista Palettes del
juego de UNI2-IM. Como `Entry = menu.lua` se carga antes de la DLL, el script Lua está cubierto por una prueba de
contrato con stub de host, `luac -p` y comprobaciones del repositorio. Las pruebas unitarias/de humo y la
verificación estática PE con MinGW pasan; la carga en el host/juego real está pendiente.

## TD-09: MCP implementado en C++ sobre stdio, sin herramienta de shell
**Decisión.** Los servidores MCP son binarios en C++ que usan el mismo núcleo y un transporte stdio JSON-RPC 2.0 compatible tanto con JSON delimitado por saltos de línea como con enmarcado `Content-Length`, con validación de esquemas de entrada y salida y un registro de auditoría.
**Motivo.** Mantiene una única implementación (sin analizadores duplicados), funciona sin interfaz gráfica en Linux y Windows, evita el acceso arbitrario a la shell y permite binarios específicos por dominio para clientes con privilegios mínimos.
**Consecuencia.** 51 herramientas en 11 dominios; los esquemas se vuelcan con `uni2-mcp --dump-schemas`; las herramientas de escritura validan los destinos y requieren indicadores de confirmación explícitos para instalaciones o sobrescrituras.

## TD-10: La automatización con Lua es opcional y de solo lectura
**Decisión.** Integrar Lua 5.4 con un sandbox que expone `log`, `fail`, `app.project`, `app.sprites`, `app.edited`, `app.palette`, `app.sprite_stats`; eliminar `os`, `io`, `package`, `debug`, `require`, `load`, `dofile`, etc.; aplicar límites de memoria e instrucciones.
**Motivo.** Los scripts sirven para inspeccionar o generar informes, no para escribir archivos de juego o del proyecto. Las escrituras del núcleo permanecen en API de C++ tipadas con validación.

## TD-11: Registro de auditoría MCP y directorio de estado
**Decisión.** El estado reside en `$UNI2_SPRITE_STATE_DIR`, o en su defecto en `~/.local/state/uni2-sprite-editor` (Linux) o `%LOCALAPPDATA%/uni2-sprite-editor` (Windows). El registro de auditoría usa por defecto `$UNI2_MCP_AUDIT_LOG` o `<stateDir>/mcp-audit.jsonl`; `--no-audit` / `--audit-log ""` lo desactiva. `script_text` se enmascara (longitud + SHA-256).
**Motivo.** Las variantes instaladas deben respaldarse fuera del árbol del juego; un rastro de auditoría predecible es útil para la seguridad de los agentes. El enmascaramiento evita copiar el cuerpo de los scripts en los registros.

## TD-12: Un solo núcleo, CLI JSON sin interfaz gráfica y códigos de salida coherentes
**Decisión.** Los comandos de la CLI admiten `--json` y devuelven 0 si tienen éxito, 1 si falla el comando o la validación y 2 si hay un error de uso. La auditoría se ejecuta por personaje en un proyecto desechable y no escribe nada en la carpeta de activos de origen.
**Motivo.** Los agentes de IA y la CI necesitan resultados deterministas y legibles por máquina con la misma semántica que las herramientas MCP.

## TD-13: Datos de prueba sintéticos en el repositorio
**Decisión.** Las pruebas unitarias, de integración y de MCP usan archivos de prueba sintéticos `.cg/.pal/.pat/.ha6` generados en `tests/fixtures/synthetic`; las pruebas con personajes reales solo se ejecutan contra archivos fuera del repositorio.
**Motivo.** No se pueden incluir en el repositorio datos de juego propietarios.

## TD-14: Compilación cruzada para Windows con MinGW i686 (sin Wine)
**Decisión.** Proporcionar `cmake/toolchain-mingw-i686.cmake` para compilar de forma cruzada binarios PE32 de Windows, enlazando estáticamente `libgcc` y `libstdc++` (`-static-libgcc -static-libstdc++`), con GUI en ON y pruebas en OFF.
**Motivo.** No había disponible una cadena de herramientas MSVC de 32 bits ni Wine; los encabezados y bibliotecas de MinGW estaban disponibles y produjeron ejecutables PE32 funcionales. La ejecución en Windows sigue sin verificarse.

## TD-15: Bundles de sprites editables e importación directa de la carpeta del juego
**Decisión.** Proporcionar un bundle portátil (`directory`, `.zip`, `.tar`, `.tar.gz`/`.tgz`) con `manifest.json`, PNG indexados de 8 bits y paleta personalizada opcional, además de descubrimiento de solo lectura de la carpeta del juego e importación a un proyecto nuevo.
**Motivo.** Los usuarios necesitan mover sprites editables a otra máquina/editor y devolverlos, o partir de un juego instalado sin copiar manualmente los archivos del personaje; un manifiesto con hashes y un bundle validado en memoria mantiene los mismos invariantes de seguridad que la importación de un PNG individual.
**Consecuencia.** Los lectores de archivos aplican descompresión acotada, rechazan traversal/rutas absolutas, duplicados, symlinks, cifrado, compresión no soportada, ZIP64 y gzip malformado; la importación del bundle valida cada entrada y prueba cada PNG con `CgFile::writeImage` antes de escribir ediciones de forma transaccional (rollback si falla) y exige indicadores explícitos de sobrescritura/confirmación para salidas o ediciones existentes. Un `palette/palette.pal` declarado es autoritativo; si no, las diferencias consistentes en índices usados de las tablas PLTE de los PNG indexados se capturan cuando la paleta del proyecto es stock. Una paleta declarada o capturada cambia la paleta del proyecto (`paletteApplied` / `palette_applied`; los PNG editados normalizados llevan la paleta destino), mientras que las discrepancias/inconsistencias se rechazan como `palette_mismatch` / `palette_inconsistent`. Los bundles no llevan cargas `.cg`, `.ha6` o `.pat`.

## TD-16: Validación de solo lectura por sprite de bundle antes de importar
**Decisión.** `uni2-sprite bundle validate` / MCP `bundle_validate` validan un bundle contra un proyecto con las
mismas reglas que la importación, sin escribir nada (`writesPerformed` / `writes_performed = false`), e informan
todos los problemas de bundle, manifiesto, paleta y por sprite con mediciones (dimensiones, tipo de color/
profundidad, diagnósticos RGBA, recuento/coordenadas de píxeles fuera de spans, `changed_pixels` y resultado de la
prueba de escritura en `.cg`).
**Motivo.** Los usuarios y agentes de IA necesitan una lista auditable de las reglas exactas de PNG/manifiesto/span
y de todos los problemas en una sola pasada para corregir bundles antes de importarlos, en lugar de descubrir un
fallo cada vez o saltarse comprobaciones.
**Consecuencia.** La validación comparte `validateBundle` y `CgFile::imageCoverage` con la ruta de importación; la
misma pre-pasada de paleta se ejecuta antes del mapeo RGBA (paleta declarada autoritativa; si no, diferencias
consistentes de PLTE indexado capturadas, con problemas `palette_mismatch` / `palette_inconsistent` en los sprites).
Las discrepancias de tamaño/hash del manifiesto son solo avisos, mientras que los errores RGBA/span/prueba de
escritura siguen siendo bloqueantes. La validación nunca modifica el proyecto, el bundle ni archivos del juego, y
el renderizado dentro del juego queda fuera de su alcance.

## TD-17: Exportación genérica de diagnósticos de índices de paleta
**Decisión.** Proporcionar un exportador de diagnósticos orientado a datos (`src/diagnostics/`, CLI `uni2-sprite
diagnostics export`, MCP `diagnostics_export`, botón **Diagnostics** del add-on) que funciona para los 28
personajes sin tablas por personaje.
**Motivo.** Usuarios y agentes de IA necesitan evidencia compacta, visual y legible por máquina de qué índices de
paleta usa cada sprite y de la fila de paleta que hay detrás, para diagnosticar problemas de recoloreado y override
de paleta sin scripts a medida.
**Consecuencia.** El exportador lee un proyecto o paquete validado en modo solo lectura, respeta los modos de paleta
`original`, `active`, `embedded` y `custom`, escribe un `.pal` de diagnóstico contado, gráfico de índices usados,
vista general de sprites, máscaras 1-bit por índice, CSV de conteos de índices, `layout.json`, `manifest.json` y un
README localizado fuera del origen, y aplica guardas de sobrescritura con zip opcional. El add-on consume
`diagnostics.request` y exporta solo carpeta bajo su directorio `diagnostics/` usando la paleta original en un hilo
de trabajo en segundo plano de baja prioridad (una exportación a la vez, hilo esperado al cerrar, finalización
registrada en log/toast desde `OnFrame`), así que pulsar **Diagnostics** no congela el bucle de frames del juego; el
clic en el menú y la capacidad de respuesta dentro del juego quedan pendientes de verificación manual.
