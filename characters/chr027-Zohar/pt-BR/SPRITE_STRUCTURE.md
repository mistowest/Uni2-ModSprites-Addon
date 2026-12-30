# Zohar — estrutura dos sprites

- Catálogo: 899 imagens; 899 editáveis; 0 não suportadas; 0 não usadas; 893 referenciadas; referências `.cg` inválidas: 0.
- Bytes de píxeis: 65625088 dentro de um arquivo de 66107192 bytes.
- Cada imagem tem seu próprio canvas; apenas retângulos de alinhamento (spans) armazenam píxeis. Fora deles, o píxel é implicitamente transparente (índice 0) e não pode ser escrito.
- O índice 0 é transparência; os demais índices selecionam cores da paleta (sem quantização, sem conversão para RGB).

## Política de edição

- O PNG extraído é indexado de 8 bits com as mesmas dimensões da imagem.
- Mudanças de dimensão são rejeitadas na importação.
- Píxeis não zero fora dos spans são rejeitados antes de qualquer registro em `edits/`.
- A reconstrução regrava somente os bytes de píxeis das imagens editadas dentro de `chr027.cg`.

Veja `FILE_FORMATS.md` e `knowledge/index.json` (`format-cg`, `limitation-sparse-spans`).
