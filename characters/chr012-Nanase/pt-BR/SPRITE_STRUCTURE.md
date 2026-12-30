# Nanase — estrutura dos sprites

- Catálogo: 636 imagens; 636 editáveis; 0 não suportadas; 0 não usadas; 636 referenciadas; referências `.cg` inválidas: 0.
- Bytes de píxeis: 41195520 dentro de um arquivo de 41561608 bytes.
- Cada imagem tem seu próprio canvas; apenas retângulos de alinhamento (spans) armazenam píxeis. Fora deles, o píxel é implicitamente transparente (índice 0) e não pode ser escrito.
- O índice 0 é transparência; os demais índices selecionam cores da paleta (sem quantização, sem conversão para RGB).

## Política de edição

- O PNG extraído é indexado de 8 bits com as mesmas dimensões da imagem.
- Mudanças de dimensão são rejeitadas na importação.
- Píxeis não zero fora dos spans são rejeitados antes de qualquer registro em `edits/`.
- A reconstrução regrava somente os bytes de píxeis das imagens editadas dentro de `chr012.cg`.

Veja `FILE_FORMATS.md` e `knowledge/index.json` (`format-cg`, `limitation-sparse-spans`).
