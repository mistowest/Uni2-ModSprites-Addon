# Wagner — sprite structure

- Catalog: 714 images; 714 editable; 0 unsupported; 0 unused; 714 referenced; invalid `.cg` references: 0.
- Pixel bytes: 57020416 inside a 57445256 byte file.
- Each image has its own canvas; only alignment rectangles (spans) store pixels. Outside them a pixel is implicitly transparent (index 0) and cannot be written.
- Index 0 is transparency; the remaining indices select palette entries (no quantisation, no RGB conversion).

## Editing policy

- The extracted PNG is 8-bit indexed with the same dimensions as the image.
- Dimension changes are rejected on import.
- Non-zero pixels outside spans are rejected before anything is recorded in `edits/`.
- Reconstruction rewrites only pixel bytes of edited images inside `chr016.cg`.

See `FILE_FORMATS.md` and `knowledge/index.json` (`format-cg`, `limitation-sparse-spans`).
