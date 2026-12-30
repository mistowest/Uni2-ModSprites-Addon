> Documento en español (es). La versión canónica en inglés está en [../SPRITE_RECONSTRUCTION.md](../SPRITE_RECONSTRUCTION.md). Los nombres de archivos, comandos y rutas se mantienen sin cambios.

# Reconstrucción de sprites

## Garantías

- Solo se cambian los bytes de píxel dentro de los rangos de alineación de imágenes 8bpp `typeId == 0` editadas.
- Las cabeceras, tablas, nombres, bytes no usados, paletas incrustadas, todas las imágenes no editadas y todos los
  demás archivos (`.ha6`, `.pat`, `.pal` salvo que se adjunte explícitamente como paleta del paquete) permanecen
  intactos.
- Sin **ninguna edición**, el `.cg` reconstruido es idéntico byte a byte a `original/chrNNN.cg` (verificado para
  los 28 personajes por la auditoría).
- Con una edición de 2 píxeles, la auditoría observó exactamente **2 bytes cambiados** en el `.cg` reconstruido
  para cada personaje.
- Las dimensiones de imagen no se pueden cambiar; se rechaza la importación de un PNG con dimensiones diferentes.
- Los píxeles fuera de los rangos almacenados son implícitamente transparentes y se rechazan si no son cero.
- El archivo reconstruido se vuelve a analizar y cada campo de imagen/metadatos se valida antes de aceptar el
  resultado.

## Algoritmo

```
reconstructProjectCg(project):
  load original/chrNNN.cg into CgFile
  require inPlaceSafe
  for each edited sprite id -> bitmap from edits/sprites/NNNN.png:
      decode indexed PNG (require exact width/height)
      CgFile.writeImage(id, bitmap)      # rejects or fails if spans are not writable
  write result to memory
  Reconstructor.validateRebuiltCg(original, rebuilt, edits)
  return rebuilt bytes + sha256 + stats
```

`Project::importSpriteImage` ya ejecuta la misma comprobación de `CgFile::writeImage` sobre los bytes originales
antes de registrar una edición, por lo que una edición no representable nunca entra en `edits/`.

## Validación (`validateRebuiltCg` / `verifyRoundTrip`)

- Analizar el `.cg` reconstruido con el mismo analizador estricto.
- Cantidad de imágenes, nombres, dimensiones y tipos sin cambios.
- Para cada imagen editada, los píxeles decodificados coinciden con el mapa de bits importado.
- Para las imágenes no editadas, los rangos de píxeles son idénticos byte a byte al original.
- No se introducen rangos superpuestos ni fuera de límites; la longitud del archivo no cambia.
- `verifyProgramRoundTrip`: reconstruir desde los originales sin ediciones y comparar el hash con el archivo
  original.

## Casos de rechazo

| Caso | Comportamiento |
|---|---|
| codificación de imagen no soportada | catalogada, no editable; la reconstrucción se niega si se apunta a ella |
| rangos superpuestos / fuera de límites | `inPlaceSafe=false`; escritura rechazada |
| alineación `copyFlag != 0` | escritura rechazada |
| cambio de dimensiones | importación rechazada |
| índice distinto de cero fuera de rangos | importación rechazada |
| importación con RGBA de paleta incorrecta | rechazada salvo que cada color se asigne de forma única a un índice de la paleta activa |

## Comandos

- CLI: `uni2-sprite validate --project DIR [--json]`, `uni2-sprite import`, `uni2-sprite revert`.
- MCP: `reconstruct_validate` (validación del proyecto, sin escrituras en las fuentes), `reconstruct_verify`
  (comprobación de ida y vuelta), `reconstruct_build` (escribe un `.cg` reconstruido en una ruta de salida
  explícita; rechaza `data/chrNNN`, `original/`, `.ha6`, `.pat`; sobrescribir requiere `overwrite` +
  `confirm_overwrite`).
- Construcción de paquete: `variation_build` produce el `.cg` reconstruido dentro de un paquete Tipo B validado
  (`sprites/chrNNN.cg`); `variation_validate` lo vuelve a comprobar.

## Resultado de la auditoría de 28 personajes

Para todos los personajes (`chr000`–`chr027`): `create_ok`, `extract_ok`, `integrity_ok`, `no_edit_round_trip`,
`no_edit_byte_identical`, `unchanged_import_ok`, `edit_import_ok`, `reconstruct_ok`, `validate_rebuilt_ok`,
`reconstruct_round_trip_ok`, `dimension_change_rejected`, `revert_ok` y `package_valid` son todos verdaderos. Los
hashes y conteos por personaje están en [CHARACTER_COMPATIBILITY.md](CHARACTER_COMPATIBILITY.md) y
`characters/<chrNNN>-<Name>/VALIDATION_REPORT.md`.
