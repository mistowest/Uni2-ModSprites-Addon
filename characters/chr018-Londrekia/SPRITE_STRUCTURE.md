# Londrekia — sprite structure

- Catalog: 717 images; 717 editable; 0 unsupported; 0 unused; 717 referenced; invalid `.cg` references: 0.
- Pixel bytes: 50784256 inside a 51209984 byte file.
- Each image has its own canvas; only alignment rectangles (spans) store pixels. Outside them a pixel is implicitly transparent (index 0) and cannot be written.
- Index 0 is transparency; the remaining indices select palette entries (no quantisation, no RGB conversion).

## Editing policy

- The extracted PNG is 8-bit indexed with the same dimensions as the image.
- Dimension changes are rejected on import.
- Non-zero pixels outside spans are rejected before anything is recorded in `edits/`.
- Reconstruction rewrites only pixel bytes of edited images inside `chr018.cg`.

See `FILE_FORMATS.md` and `knowledge/index.json` (`format-cg`, `limitation-sparse-spans`).
