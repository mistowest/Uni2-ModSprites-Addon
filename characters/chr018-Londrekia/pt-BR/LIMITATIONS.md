# Londrekia — limitações

1. **Validação dentro do jogo pendente**: o pipeline é validado por testes automatizados, não dentro do jogo em execução. A coluna "Validado dentro do jogo" da matriz permanece "Em investigação".
2. **Dimensões fixas**: largura/altura não podem mudar e novos spans não podem ser criados; arte nova precisa caber nos spans existentes (veja `limitation-sparse-spans`).
3. **Somente 8bpp typeId 0**: imagens com outro `typeId`, `bpp`, `copyFlag` ou spans sobrepostos/fora dos limites seriam bloqueadas (neste personagem: 0 não suportadas, 0 sobrepostos, 0 fora dos limites).
4. **`.ha6`/`.pat` somente leitura**: nunca gravados; nomes Shift-JIS não decodificados; semântica de `PPTP` desconhecida.
5. **Conflito P1/P2**: uma variação de sprite instala um `chr018.cg` em `Mods/data/chr018/`; se os dois jogadores escolherem Londrekia com variações de sprite diferentes, a última seleção vence.
6. **Recarga**: o `.cg` é carregado na seleção de personagem; aplicar/remover uma variação vale no próximo carregamento do personagem.
