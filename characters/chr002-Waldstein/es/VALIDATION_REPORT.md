# Waldstein — informe de validación

Ejecución: `uni2-sprite-audit` (headless, proyecto desechable por personaje, nunca escribe en los archivos originales). Los valores siguientes provienen del informe de auditoría.

| Comprobación | Resultado |
|---|---|
| Crear proyecto + copiar/hash de originales | `create_ok=true` |
| Extracción | `extract_ok=true` — 644 extraídos, 0 ya presentes, 0 no soportados |
| Integridad del proyecto | `integrity_ok=true` |
| Round-trip sin edición | `no_edit_round_trip=true`, idéntico byte a byte `true` |
| Importación sin cambios | `unchanged_import_ok=true`, modificado `false` |
| Edición representativa (2 píxeles) | sprite 151 (`203_002.bmp`): `edit_import_ok=true`, píxeles modificados 2, `edits_index_ok=true` |
| Reconstrucción | `reconstruct_ok=true`, `validate_rebuilt_ok=true`, round-trip `true`, bytes modificados 2 |
| Rechazo de cambio de dimensión | `dimension_change_rejected=true` |
| Reversión | `revert_ok=true`, limpio `true` |
| Paquete Tipo B | `package_built=true`, `package_valid=true`, manifiesto formato 2, sprites 1 |
| SHA-256 del `.cg` reconstruido | `0eb2a4ad6284a3d9f125e49bfeba45505601dc1852bd880c2e876e312a01705b` |

## Matriz de compatibilidad (este personaje)

| Etapa | Estado |
|---|---|
| Descubrimiento de archivos | Confirmado por prueba automatizada |
| Extracción | Confirmado por prueba automatizada |
| Edición | Confirmado por prueba automatizada |
| Importación | Confirmado por prueba automatizada |
| Reconstrucción | Reconstrucción validada |
| Integración mediante add-on de UNI2-IM | En investigación (pruebas unitarias/smoke; no cargado dentro del juego aquí) |
| Validación dentro del juego | En investigación |

Prueba manual pendiente: instalar el add-on y una variación, abrir el juego, seleccionar la paleta generada del personaje, confirmar en `status.json`/el menú la variación de batalla activa y un shadow owner precargado, y luego verificar el renderizado en batalla, las vistas previas originales de selección/lobby, animaciones, transparencia y salir/volver a entrar en la partida. Lista de verificación en `docs/MOD_BUILDING.md`.
