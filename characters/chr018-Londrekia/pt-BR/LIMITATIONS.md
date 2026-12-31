# Londrekia — limitações

1. **Validação dentro do jogo pendente**: o pipeline é validado por testes automatizados, não dentro do jogo em execução. A coluna "Validado dentro do jogo" da matriz permanece "Em investigação".
2. **Dimensões fixas**: largura/altura não podem mudar e novos spans não podem ser criados; arte nova precisa caber nos spans existentes (veja `limitation-sparse-spans`).
3. **Somente 8bpp typeId 0**: imagens com outro `typeId`, `bpp`, `copyFlag` ou spans sobrepostos/fora dos limites seriam bloqueadas (neste personagem: 0 não suportadas, 0 sobrepostos, 0 fora dos limites).
4. **`.ha6`/`.pat` somente leitura**: nunca gravados; nomes Shift-JIS não decodificados; semântica de `PPTP` desconhecida.
5. **Troca somente em batalha**: os sprites modificados aparecem apenas em batalha por meio de um shadow palette owner em memória, somente para cada lado cuja paleta gerada está ativa (P1 e P2 podem usar variações diferentes de Londrekia; seleção, seleção de personagem, lobby e prévia do picker continuam originais, e nenhum `.cg` é gravado em `Mods/`).
6. **Recarga da partida**: trocar de variação vale quando o palette owner da batalha é reconstruído; saia e entre novamente na partida após mudar a seleção se ela já estava carregada.
