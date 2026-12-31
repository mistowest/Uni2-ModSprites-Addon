#!/usr/bin/env python3
"""Generate docs/MCP_TOOLS_REFERENCE.md and docs/CHARACTER_COMPATIBILITY.md
(English default plus pt-BR and es localized copies) from mcp/schemas/ and an
audit report JSON.

Usage:
  tools/generate_docs.py --repo . --report /path/to/audit-report.json
"""
import argparse
import json
from pathlib import Path
from collections import defaultdict


def gen_mcp_reference(repo):
    index = json.loads((repo / 'mcp' / 'schemas' / 'index.json').read_text())
    tools = index['tools']
    schemas_dir = repo / 'mcp' / 'schemas' / 'tools'
    full = {}
    for tool in tools:
        schema_path = schemas_dir / f"{tool['name']}.json"
        if schema_path.is_file():
            full[tool['name']] = json.loads(schema_path.read_text())
    by_domain = defaultdict(list)
    for tool in tools:
        by_domain[tool['domain']].append(tool)

    header = {
        'en': {
            'title': '# MCP Tools Reference',
            'intro': (f"Generated from `mcp/schemas/` (server `{index['server']}`, {len(tools)} tools in "
                      f"{len(by_domain)} domains). Regenerate with `uni2-mcp --dump-schemas mcp/schemas` and "
                      "`tools/generate_docs.py`."),
            'schemas': ('Every tool validates its arguments against the input schema and its result against the output '
                        'schema. Domain-specific binaries (`uni2-mcp-<domain>`) expose the same tools as '
                        '`uni2-mcp --domain <domain>`.'),
            'summary': '## Summary', 'domain': 'Domain', 'binary': 'Server binary', 'tools': 'Tools',
            'kind': '- Kind: **{ro}**', 'writes': '- Writes: {w}', 'input': '| Input | Type | Required | Description |',
            'no_inputs': '_No inputs._', 'read_only': 'read-only', 'writes_kind': 'writes',
            'not_idempotent': ', not idempotent', 'destructive': ', destructive',
        },
        'pt-BR': {
            'title': '# Referência das Ferramentas MCP',
            'intro': (f"Gerado a partir de `mcp/schemas/` (servidor `{index['server']}`, {len(tools)} ferramentas em "
                      f"{len(by_domain)} domínios). Regenere com `uni2-mcp --dump-schemas mcp/schemas` e "
                      "`tools/generate_docs.py`."),
            'schemas': ('Cada ferramenta valida os argumentos contra o schema de entrada e o resultado contra o schema '
                        'de saída. Os binários por domínio (`uni2-mcp-<domain>`) expõem as mesmas ferramentas que '
                        '`uni2-mcp --domain <domain>`. As descrições das ferramentas e os nomes dos campos JSON '
                        'permanecem em inglês (contrato da API).'),
            'summary': '## Resumo', 'domain': 'Domínio', 'binary': 'Binário do servidor', 'tools': 'Ferramentas',
            'kind': '- Tipo: **{ro}**', 'writes': '- Escreve: {w}', 'input': '| Entrada | Tipo | Obrigatório | Descrição |',
            'no_inputs': '_Sem entradas._', 'read_only': 'somente leitura', 'writes_kind': 'escrita',
            'not_idempotent': ', não idempotente', 'destructive': ', destrutiva',
        },
        'es': {
            'title': '# Referencia de Herramientas MCP',
            'intro': (f"Generado desde `mcp/schemas/` (servidor `{index['server']}`, {len(tools)} herramientas en "
                      f"{len(by_domain)} dominios). Regenere con `uni2-mcp --dump-schemas mcp/schemas` y "
                      "`tools/generate_docs.py`."),
            'schemas': ('Cada herramienta valida sus argumentos contra el esquema de entrada y su resultado contra el '
                        'esquema de salida. Los binarios por dominio (`uni2-mcp-<domain>`) exponen las mismas '
                        'herramientas que `uni2-mcp --domain <domain>`. Las descripciones de herramientas y los nombres '
                        'de campos JSON permanecen en inglés (contrato de la API).'),
            'summary': '## Resumen', 'domain': 'Dominio', 'binary': 'Binario del servidor', 'tools': 'Herramientas',
            'kind': '- Tipo: **{ro}**', 'writes': '- Escribe: {w}', 'input': '| Entrada | Tipo | Obligatorio | Descripción |',
            'no_inputs': '_Sin entradas._', 'read_only': 'solo lectura', 'writes_kind': 'escritura',
            'not_idempotent': ', no idempotente', 'destructive': ', destructiva',
        },
    }

    def render(lang):
        t = header[lang]
        lines = [t['title'], '', t['intro'], '', t['schemas'], '', t['summary'], '',
                 f"| {t['domain']} | {t['binary']} | {t['tools']} |", '|---|---|---|']
        for domain in sorted(by_domain):
            names = ', '.join(f'`{x["name"]}`' for x in sorted(by_domain[domain], key=lambda x: x['name']))
            lines.append(f'| {domain} | `uni2-mcp-{domain}` | {names} |')
        lines.append('')
        for domain in sorted(by_domain):
            lines.append(f'## {domain}')
            lines.append('')
            for tool in sorted(by_domain[domain], key=lambda x: x['name']):
                info = full.get(tool['name'], tool)
                ro = t['read_only'] if info.get('read_only') else t['writes_kind']
                kind = t['kind'].format(ro=ro)
                if not info.get('idempotent'):
                    kind += t['not_idempotent']
                if info.get('destructive'):
                    kind += t['destructive']
                lines.append(f'### `{info["name"]}` — {info.get("title", "")}')
                lines.append('')
                lines.append(kind)
                if info.get('writes'):
                    lines.append(t['writes'].format(w=info['writes']))
                lines.append('')
                lines.append(info.get('description', ''))
                lines.append('')
                schema = info.get('input_schema', {})
                props = schema.get('properties', {})
                required = set(schema.get('required', []))
                if props:
                    lines.append(t['input'])
                    lines.append('|---|---|---|---|')
                    for name, spec in props.items():
                        typ = spec.get('type', 'complex')
                        if typ == 'array':
                            typ = 'array<' + spec.get('items', {}).get('type', 'object') + '>'
                        desc = (spec.get('description') or '').replace('|', '\\|').replace('\n', ' ')
                        lines.append(f'| `{name}` | `{typ}` | {"yes" if name in required else "no"} | {desc} |')
                    lines.append('')
                else:
                    lines.append(t['no_inputs'])
                    lines.append('')
        return '\n'.join(lines) + '\n'

    targets = {None: repo / 'docs' / 'MCP_TOOLS_REFERENCE.md',
               'pt-BR': repo / 'docs' / 'pt-BR' / 'MCP_TOOLS_REFERENCE.md',
               'es': repo / 'docs' / 'es' / 'MCP_TOOLS_REFERENCE.md'}
    for lang, path in targets.items():
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(render(lang or 'en'))
    print(f'wrote MCP tool reference ({len(tools)} tools) in en, pt-BR and es')


STATES = {
    'en': {
        'not_investigated': 'Not investigated', 'under': 'Under investigation',
        'partial': 'Partially supported', 'supported': 'Supported',
        'reconstruction': 'Reconstruction validated', 'in_game': 'Validated inside the game',
        'blocked': 'Blocked by technical limitation', 'yes': 'yes', 'no': 'no',
        'title': '# Character Compatibility Matrix',
        'intro': ('Generated from the `uni2-sprite-audit` report for the installed build '
                  '(`chr000`–`chr027`, 28 characters). The audit ran headless against copies of the original '
                  '`chrNNN.cg/.pal/.pat/.ha6` files and never wrote to the game folder.'),
        'states_title': '## States',
        'states_intro': ('The matrix uses these states: `{not_investigated}`, `{under}`, `{partial}`, `{supported}`, '
                         '`{reconstruction}`, `{in_game}`, `{blocked}`. Each stage is reported separately because a '
                         'character can be fully reconstructable while still unverified inside the running game.'),
        'central_title': '## Central matrix',
        'cols': ['Character', 'Discovery', 'Extraction', 'Editing/Import', 'Reconstruction',
                 'Type B package', 'UNI2-IM add-on integration', 'Validated inside the game'],
        'evidence_title': '## Per-character evidence',
        'cols2': ['Character', 'Editable / total images', 'Sequences', '`.pal` rows', '`.cg` (bytes)',
                  'No-edit byte-identical round-trip', 'Edit (sprite; pixels)', 'Changed bytes',
                  'Rebuilt `.cg` SHA-256'],
        'summary_title': '## Summary',
        'summary': ['Characters tested: {total}', 'Automated status `supported`: {supported}',
                    'Partially supported: {partial}', 'Under investigation: {under}', 'Not tested: {not_tested}',
                    'Validated inside the running game: **0** — no game instance was exercised in this '
                    'environment. See `docs/MOD_BUILDING.md` for the manual checklist.'],
        'meaning_title': '## What each state means here',
        'meaning': [
            '- **Extraction / Editing-Import / Reconstruction / Type B package = Reconstruction validated**: proven by '
            'the automated audit (project creation + hashes, extraction, unchanged import, representative 2-pixel '
            'edit, reconstruction validated by re-parsing and round-trip, dimension change rejected, revert, '
            'variation package built and validated).',
            '- **UNI2-IM add-on integration = Under investigation**: the hybrid add-on (`menu.lua` + '
            '`Uni2ModSpritesAddon.dll`) is covered by automated unit tests (including a Lua host-stub menu contract '
            'and csel/ava asset tests), a disposable-layout smoke test and a MinGW i686 PE/export verification; its '
            'background worker, palette hooks and in-memory battle shadow palette owners have not been loaded inside '
            'the real UNI2-IM host and game in this environment.',
            '- **Validated inside the game = Under investigation**: requires the manual checklist with the real game.',
        ],
        'limits_title': '## Limitations applying to all characters',
        'limits': [
            '- Pixels outside the stored alignment spans are implicitly transparent and cannot be edited in place.',
            '- Image dimensions cannot be changed; new art must fit existing spans.',
            '- Only 8bpp `typeId == 0` inline-span images are written; `.ha6`/`.pat` are read-only.',
            '- The modified sprites are shown only in battle, through an in-memory shadow palette owner, and only for '
            'each side whose generated palette is active (P1 and P2 can wear different variations of the same '
            'character); selection, character select, lobby and picker previews stay original.',
            '- Switching a variation takes effect when the battle palette owner is rebuilt; leave and re-enter the '
            'match after changing the selection if it was already loaded.',
        ],
        'localized_note': None,
    },
    'pt-BR': {
        'not_investigated': 'Não investigado', 'under': 'Em investigação',
        'partial': 'Parcialmente suportado', 'supported': 'Suportado',
        'reconstruction': 'Reconstrução validada', 'in_game': 'Validado dentro do jogo',
        'blocked': 'Bloqueado por limitação técnica', 'yes': 'sim', 'no': 'não',
        'title': '# Matriz de Compatibilidade por Personagem',
        'intro': ('Gerada a partir do relatório do `uni2-sprite-audit` para a build instalada '
                  '(`chr000`–`chr027`, 28 personagens). A auditoria rodou em modo headless sobre cópias dos arquivos '
                  'originais `chrNNN.cg/.pal/.pat/.ha6` e nunca escreveu na pasta do jogo.'),
        'states_title': '## Estados',
        'states_intro': ('A matriz usa estes estados: `{not_investigated}`, `{under}`, `{partial}`, `{supported}`, '
                         '`{reconstruction}`, `{in_game}`, `{blocked}`. Cada etapa é reportada separadamente porque um '
                         'personagem pode ser totalmente reconstruível e ainda não ter sido verificado dentro do jogo.'),
        'central_title': '## Matriz central',
        'cols': ['Personagem', 'Descoberta', 'Extração', 'Edição/Importação', 'Reconstrução',
                 'Pacote Tipo B', 'Integração via add-on do UNI2-IM', 'Validado dentro do jogo'],
        'evidence_title': '## Evidências por personagem',
        'cols2': ['Personagem', 'Imagens editáveis / total', 'Sequências', 'Linhas `.pal`', '`.cg` (bytes)',
                  'Round-trip sem edição idêntico', 'Edição (sprite; píxeis)', 'Bytes alterados',
                  'SHA-256 do `.cg` reconstruído'],
        'summary_title': '## Resumo',
        'summary': ['Personagens testados: {total}', 'Status automatizado `supported`: {supported}',
                    'Parcialmente suportados: {partial}', 'Em investigação: {under}', 'Não testados: {not_tested}',
                    'Validados dentro do jogo em execução: **0** — nenhuma instância do jogo foi exercitada neste '
                    'ambiente. Veja `docs/MOD_BUILDING.md` para o checklist manual.'],
        'meaning_title': '## O que cada estado significa aqui',
        'meaning': [
            '- **Extração / Edição-Importação / Reconstrução / Pacote Tipo B = Reconstrução validada**: comprovado pela '
            'auditoria automatizada (criação de projeto + hashes, extração, importação sem alterações, edição '
            'representativa de 2 píxeis, reconstrução validada por nova análise e round-trip, rejeição de mudança de '
            'dimensão, reversão, pacote de variação construído e validado).',
            '- **Integração via add-on do UNI2-IM = Em investigação**: o add-on híbrido (`menu.lua` + '
            '`Uni2ModSpritesAddon.dll`) é coberto por testes unitários automatizados (incluindo contrato do menu com '
            'stub Lua e testes de assets csel/ava), smoke test em layout descartável e verificação PE/exportações do '
            'cross-build MinGW i686; sua thread de trabalho, hooks de paleta e shadow palette owners em memória durante '
            'a batalha não foram carregados dentro do host UNI2-IM e do jogo reais neste ambiente.',
            '- **Validado dentro do jogo = Em investigação**: exige o checklist manual com o jogo real.',
        ],
        'limits_title': '## Limitações válidas para todos os personagens',
        'limits': [
            '- Píxeis fora dos spans de alinhamento armazenados são implicitamente transparentes e não podem ser editados no local.',
            '- As dimensões da imagem não podem mudar; arte nova precisa caber nos spans existentes.',
            '- Apenas imagens 8bpp `typeId == 0` com spans inline são gravadas; `.ha6`/`.pat` são somente leitura.',
            '- Os sprites modificados aparecem somente em batalha, por meio de um shadow palette owner em memória, e '
            'somente para cada lado cuja paleta gerada está ativa (P1 e P2 podem usar variações diferentes do mesmo '
            'personagem); seleção, seleção de personagem, lobby e prévia do picker continuam originais.',
            '- Trocar de variação vale quando o palette owner da batalha é reconstruído; saia e entre novamente na '
            'partida após mudar a seleção se ela já estava carregada.',
        ],
        'localized_note': ('> Documento em português (pt-BR). A versão canônica em inglês está em '
                           '[../CHARACTER_COMPATIBILITY.md](../CHARACTER_COMPATIBILITY.md). Nomes de arquivos, '
                           'comandos e caminhos permanecem inalterados.'),
    },
    'es': {
        'not_investigated': 'No investigado', 'under': 'En investigación',
        'partial': 'Parcialmente soportado', 'supported': 'Soportado',
        'reconstruction': 'Reconstrucción validada', 'in_game': 'Validado dentro del juego',
        'blocked': 'Bloqueado por limitación técnica', 'yes': 'sí', 'no': 'no',
        'title': '# Matriz de Compatibilidad por Personaje',
        'intro': ('Generada a partir del informe de `uni2-sprite-audit` para la build instalada '
                  '(`chr000`–`chr027`, 28 personajes). La auditoría se ejecutó en modo headless sobre copias de los '
                  'archivos originales `chrNNN.cg/.pal/.pat/.ha6` y nunca escribió en la carpeta del juego.'),
        'states_title': '## Estados',
        'states_intro': ('La matriz usa estos estados: `{not_investigated}`, `{under}`, `{partial}`, `{supported}`, '
                         '`{reconstruction}`, `{in_game}`, `{blocked}`. Cada etapa se informa por separado porque un '
                         'personaje puede ser totalmente reconstruible y aún no estar verificado dentro del juego.'),
        'central_title': '## Matriz central',
        'cols': ['Personaje', 'Descubrimiento', 'Extracción', 'Edición/Importación', 'Reconstrucción',
                 'Paquete Tipo B', 'Integración mediante add-on de UNI2-IM', 'Validado dentro del juego'],
        'evidence_title': '## Evidencia por personaje',
        'cols2': ['Personaje', 'Imágenes editables / total', 'Secuencias', 'Filas `.pal`', '`.cg` (bytes)',
                  'Round-trip sin edición idéntico', 'Edición (sprite; píxeles)', 'Bytes modificados',
                  'SHA-256 del `.cg` reconstruido'],
        'summary_title': '## Resumen',
        'summary': ['Personajes probados: {total}', 'Estado automatizado `supported`: {supported}',
                    'Parcialmente soportados: {partial}', 'En investigación: {under}', 'No probados: {not_tested}',
                    'Validados dentro del juego en ejecución: **0** — no se ejercitó ninguna instancia del juego en '
                    'este entorno. Vea `docs/MOD_BUILDING.md` para la lista de verificación manual.'],
        'meaning_title': '## Qué significa cada estado aquí',
        'meaning': [
            '- **Extracción / Edición-Importación / Reconstrucción / Paquete Tipo B = Reconstrucción validada**: '
            'demostrado por la auditoría automatizada (creación de proyecto + hashes, extracción, importación sin '
            'cambios, edición representativa de 2 píxeles, reconstrucción validada mediante nuevo análisis y '
            'round-trip, rechazo de cambio de dimensión, reversión, paquete de variación construido y validado).',
            '- **Integración mediante add-on de UNI2-IM = En investigación**: el add-on híbrido (`menu.lua` + '
            '`Uni2ModSpritesAddon.dll`) está cubierto por pruebas unitarias automatizadas (incluido el contrato del menú '
            'con stub Lua y pruebas de assets csel/ava), una prueba smoke en un layout desechable y verificación '
            'PE/exportaciones del cross-build MinGW i686; su hilo de trabajo, hooks de paleta y shadow palette owners '
            'en memoria durante la batalla no se cargaron dentro del host UNI2-IM y el juego reales en este entorno.',
            '- **Validado dentro del juego = En investigación**: requiere la lista de verificación manual con el juego real.',
        ],
        'limits_title': '## Limitaciones comunes a todos los personajes',
        'limits': [
            '- Los píxeles fuera de los spans de alineación almacenados son implícitamente transparentes y no se pueden editar en el lugar.',
            '- Las dimensiones de la imagen no se pueden cambiar; el arte nuevo debe caber en los spans existentes.',
            '- Solo se escriben imágenes 8bpp `typeId == 0` con spans inline; `.ha6`/`.pat` son de solo lectura.',
            '- Los sprites modificados se muestran solo en batalla, mediante un shadow palette owner en memoria, y solo '
            'para cada lado cuya paleta generada está activa (P1 y P2 pueden usar variaciones distintas del mismo '
            'personaje); selección, selección de personaje, lobby y vista previa del picker siguen originales.',
            '- Cambiar de variación surte efecto cuando se reconstruye el palette owner de la batalla; salga y vuelva a '
            'entrar en la partida tras cambiar la selección si ya estaba cargada.',
        ],
        'localized_note': ('> Documento en español (es). La versión canónica en inglés está en '
                           '[../CHARACTER_COMPATIBILITY.md](../CHARACTER_COMPATIBILITY.md). Los nombres de archivos, '
                           'comandos y rutas se mantienen sin cambios.'),
    },
}


def gen_matrix(repo, report_path):
    report = json.loads(Path(report_path).read_text())
    summary = report.get('summary', {})
    targets = {None: repo / 'docs' / 'CHARACTER_COMPATIBILITY.md',
               'pt-BR': repo / 'docs' / 'pt-BR' / 'CHARACTER_COMPATIBILITY.md',
               'es': repo / 'docs' / 'es' / 'CHARACTER_COMPATIBILITY.md'}
    for lang, path in targets.items():
        t = STATES[lang or 'en']
        lines = []
        if t['localized_note']:
            lines.append(t['localized_note'])
            lines.append('')
        lines.append(t['title'])
        lines.append('')
        lines.append(t['intro'])
        lines.append('')
        lines.append(t['states_title'])
        lines.append('')
        lines.append(t['states_intro'].format(**t))
        lines.append('')
        lines.append(t['central_title'])
        lines.append('')
        lines.append('| ' + ' | '.join(t['cols']) + ' |')
        lines.append('|---|---|---|---|---|---|---|---|')
        for c in report['characters']:
            p = c['pipeline']
            rebuilt = t['reconstruction'] if p.get('reconstruct_ok') and p.get('validate_rebuilt_ok') and p.get('reconstruct_round_trip_ok') else t['partial']
            pkg = t['reconstruction'] if p.get('package_valid') else t['partial']
            edit = t['reconstruction'] if p.get('edit_import_ok') and p.get('unchanged_import_ok') else t['partial']
            extract = t['reconstruction'] if p.get('extract_ok') and c['catalog']['in_place_safe'] else t['partial']
            discover = t['reconstruction'] if c['files']['cg'].get('present') else t['not_investigated']
            if lang is None:
                link = f"[{c['name']}](../characters/{c['character']}-{c['folder']}/VALIDATION_REPORT.md) (`{c['character']}`)"
            else:
                link = (f"[{c['name']}](../../characters/{c['character']}-{c['folder']}/{lang}/"
                        f"VALIDATION_REPORT.md) (`{c['character']}`)")
            lines.append(f"| {link} | {discover} | {extract} | {edit} | {rebuilt} | {pkg} | {t['under']} | {t['under']} |")
        lines.append('')
        lines.append(t['evidence_title'])
        lines.append('')
        lines.append('| ' + ' | '.join(t['cols2']) + ' |')
        lines.append('|---|---:|---:|---:|---:|---|---|---:|---|')
        for c in report['characters']:
            cat, p = c['catalog'], c['pipeline']
            lines.append(f"| {c['name']} (`{c['character']}`) | {cat['editable']} / {cat['images']} | {cat['sequences']} | "
                         f"{cat['palette_rows']} | {c['files']['cg']['size']} | "
                         f"{t['yes'] if p.get('no_edit_byte_identical') else t['no']} | "
                         f"{p.get('edit_sprite_id')} `{p.get('edit_sprite_name')}`; {p.get('edit_changed_pixels')} | "
                         f"{p.get('changed_bytes')} | `{p.get('rebuilt_sha256', '')}` |")
        lines.append('')
        lines.append(t['summary_title'])
        lines.append('')
        for template in t['summary']:
            lines.append('- ' + template.format(
                total=summary.get('total', 28), supported=summary.get('supported', 0),
                partial=summary.get('partially_supported', 0), under=summary.get('under_investigation', 0),
                not_tested=summary.get('not_tested', 0)))
        lines.append('')
        lines.append(t['meaning_title'])
        lines.append('')
        lines.extend(t['meaning'])
        lines.append('')
        lines.append(t['limits_title'])
        lines.append('')
        lines.extend(t['limits'])
        lines.append('')
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text('\n'.join(lines) + '\n')
    print(f"wrote character compatibility matrix ({len(report['characters'])} characters) in en, pt-BR and es")


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--repo', default='.')
    ap.add_argument('--report', required=True)
    args = ap.parse_args()
    repo = Path(args.repo)
    gen_mcp_reference(repo)
    gen_matrix(repo, args.report)


if __name__ == '__main__':
    main()
