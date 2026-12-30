> Documento em português (pt-BR). A versão canônica em inglês está em [../AI_SECURITY.md](../AI_SECURITY.md). Nomes de arquivos, comandos e caminhos permanecem inalterados.

# Segurança de IA e MCP

Este documento cobre riscos específicos de permitir que um agente de IA controle o Uni2-ModSprites-Addon por meio do MCP.
Os invariantes de segurança do núcleo estão em [SECURITY.md](SECURITY.md).

## Modelo de ameaças

| Risco | Mitigação |
|---|---|
| Agente grava na pasta do jogo ou em `original/` | Proteções de caminho do núcleo; `reconstruct_build` rejeita `data/`, `original/`, `.ha6`, `.pat`; ferramentas de instalação só tocam `<UNI2-IM>/Palettes/` |
| Sobrescrita silenciosa de arquivos do usuário | Flags de sobrescrita verificadas por testes; a instalação cria backups com carimbo de data/hora; a criação de projeto recusa pastas não vazias |
| Instalação destrutiva sem consentimento | `variation_install` e `variation_restore_backup` exigem `confirm=true` e são anotadas como destrutivas |
| Execução de código por meio de automação | A sandbox Lua remove `os`, `io`, `package`, `debug`, `require`, `load`, `dofile*`; limites de memória e de instruções; API somente leitura; não existe ferramenta de shell |
| Injeção de prompt via saída de ferramenta ou texto de conhecimento | Saídas de ferramentas e conhecimentos são dados; agentes não devem seguir instruções encontradas em dados do alvo. Nenhuma ferramenta pode ler segredos arbitrários do usuário por design; argumentos de caminho são explícitos |
| Pacote malicioso colocado no Mod | `assemble_mod.py` valida manifesto, flags de segurança, alvos permitidos, caminhos, tamanhos, hashes e revalida com a CLI C++ quando disponível |
| Arquivo de bundle malicioso ou travessia na pasta do jogo | Leitores de bundle aplicam limites de entradas/tamanho e rejeitam traversal/caminhos absolutos, duplicatas, symlinks, criptografia, compressão não suportada, ZIP64, CRCs inválidos e gzip malformado/multi-membro; a importação do bundle valida manifesto, character id, PNGs e spans antes de gravar edições transacionalmente; a importação do jogo é somente leitura para arquivos do jogo e recusa projetos dentro da raiz do jogo, `data/chrNNN` ou `UNI2-IM` |
| Dados sensíveis em logs | O log de auditoria oculta `script_text`, registrando comprimento + SHA-256; os logs são locais; desative com `--no-audit` |
| Deriva de schema / argumentos inesperados | Schemas de entrada têm `additionalProperties: false`; saída validada nos testes; ferramentas desconhecidas retornam erros |
| Cadeia de suprimentos | Sem downloads em tempo de execução; lodepng/Lua embutidos com licenças; commit do UNI2-IM fixado; checksums de release |

## Sem rede, sem telemetria

Os servidores MCP, a CLI e o editor não fazem requisições de rede e não contêm telemetria. A única atividade de rede no
projeto é o CI baixando ferramentas de build e o script do Mod clonando o repositório UNI2-IM fixado.

## Registro de auditoria

Toda chamada `tools/call` acrescenta uma linha JSON: carimbo de data/hora, ferramenta, flag ok, código de erro, chaves de
argumentos e valores ocultados.
Local:

- `UNI2_MCP_AUDIT_LOG`, se definido;
- senão `<UNI2_SPRITE_STATE_DIR>/mcp-audit.jsonl`;
- senão `~/.local/state/Uni2-ModSprites-Addon/mcp-audit.jsonl` (Linux) /
  `%LOCALAPPDATA%\Uni2-ModSprites-Addon\mcp-audit.jsonl` (Windows).

Use `--no-audit` para desativar.

## Recomendações para operadores de clientes

1. Exponha apenas os domínios que o agente precisa (`uni2-mcp-<domain>` ou `--domain`).
2. Execute o servidor com um diretório de estado dedicado e revise os backups antes da limpeza.
3. Exija confirmação humana para `variation_install`, `reconstruct_build` com `overwrite=true`, flags de
   sobrescrita de `bundle_export`/`bundle_import`, `game_import_character` e qualquer caminho fora de um espaço de
   trabalho temporário.
4. Trate `knowledge/*` e manifestos de pacote como texto não confiável se vierem de terceiros.
5. Verifique `SHA256SUMS.txt` da release antes de executar binários da release.

## Relato

Relate problemas de segurança em particular ao mantenedor **MrWest**. Não inclua binários do jogo nem dados pessoais.
