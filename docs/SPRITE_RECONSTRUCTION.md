# Sprite Reconstruction

## Guarantees

- Only pixel bytes inside the alignment spans of edited 8bpp `typeId == 0` images are changed.
- Headers, tables, names, unused bytes, embedded palettes, all unedited images and every other file (`.ha6`, `.pat`,
  `.pal` unless explicitly attached as package palette) stay untouched.
- With **no edits** the rebuilt `.cg` is byte-for-byte identical to `original/chrNNN.cg` (verified for all 28
  characters by the audit).
- With a 2-pixel edit the audit observed exactly **2 changed bytes** in the rebuilt `.cg` for every character.
- Image dimensions cannot be changed; importing a PNG with different dimensions is rejected.
- Pixels outside stored spans are implicitly transparent and rejected if non-zero.
- The rebuilt file is re-parsed and every image/metadata field is validated before the result is accepted.

## Algorithm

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

`Project::importSpriteImage` already runs the same `CgFile::writeImage` check on the original bytes before recording
an edit, so an unrepresentable edit never enters `edits/`.

## Validation (`validateRebuiltCg` / `verifyRoundTrip`)

- Parse rebuilt `.cg` with the same strict parser.
- Image count, names, dimensions, types unchanged.
- For each edited image, decoded pixels equal the imported bitmap.
- For unedited images, pixel spans are byte-identical to the original.
- No overlaps/out-of-bounds spans introduced; file length unchanged.
- `verifyProgramRoundTrip`: rebuild from originals with no edits and compare hash with the original file.

## Rejection cases

| Case | Behaviour |
|---|---|
| unsupported image encoding | catalogued, not editable; reconstruction refuses if targeted |
| overlapping / out-of-bounds spans | `inPlaceSafe=false`; write refused |
| `copyFlag != 0` alignment | write refused |
| dimension change | import rejected |
| non-zero index outside spans | import rejected |
| wrong palette RGBA import | rejected unless every colour maps uniquely to an active-palette index |

## Commands

- CLI: `uni2-sprite validate --project DIR [--json]`, `uni2-sprite import`, `uni2-sprite revert`.
- MCP: `reconstruct_validate` (project validation, no writes to sources), `reconstruct_verify` (round-trip check),
  `reconstruct_build` (write a rebuilt `.cg` to an explicit output path; refuses `data/chrNNN`, `original/`, `.ha6`,
  `.pat`; overwriting requires `overwrite` + `confirm_overwrite`).
- Package build: `variation_build` produces the rebuilt `.cg` inside a validated Type B package
  (`sprites/chrNNN.cg`), `variation_validate` re-checks it.

## 28-character audit result

For all characters (`chr000`–`chr027`): `create_ok`, `extract_ok`, `integrity_ok`, `no_edit_round_trip`,
`no_edit_byte_identical`, `unchanged_import_ok`, `edit_import_ok`, `reconstruct_ok`, `validate_rebuilt_ok`,
`reconstruct_round_trip_ok`, `dimension_change_rejected`, `revert_ok` and `package_valid` are all true. Per-character
hashes and counts are in [CHARACTER_COMPATIBILITY.md](CHARACTER_COMPATIBILITY.md) and
`characters/<chrNNN>-<Name>/VALIDATION_REPORT.md`.
