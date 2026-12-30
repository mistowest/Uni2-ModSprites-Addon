#!/usr/bin/env python3
"""Generate knowledge/index.json and characters/<chrNNN>-<Name>/ documents
from a uni2-sprite-audit JSON report.

The generated files contain only values from the report plus fixed technical
notes about the parser/pipeline (which reference source files in this repo).
No game assets are copied. All generated text is English; localized docs live
under docs/pt-BR and docs/es.

Usage:
  tools/generate_knowledge.py --report /path/to/audit-report.json
"""
import argparse
import json
from pathlib import Path

CLASS_CODE = 'Confirmed by code'
CLASS_TEST = 'Confirmed by automated test'
CLASS_GAME = 'Confirmed inside the game'
CLASS_PARTIAL = 'Partially investigated'

FORMAT_FACTS = [
    {
        'id': 'format-cg',
        'category': 'format',
        'title': '.cg battle sprite archive',
        'summary': '.cg files (chrNNN.cg) are BMP Cutter3 sprite banks: an image table, inline alignment rectangles holding 8bpp pixel indices, and eight 1024-byte embedded palettes at offset 0x14.',
        'body': (
            'Header offset 0x14 holds eight 256-colour palettes (B,G,R,A byte order; stock alpha is 1 and is not used as '
            'sprite transparency). The image table starts at 0x2014. Each image has a canvas size, bounds rectangle, type id and '
            'a list of alignment rectangles ("spans") whose bytes are stored contiguously in the file. Pixels outside the spans '
            'are implicitly transparent (index 0). Stock character files use typeId 0, bpp 8, copyFlag 0 and inline spans; only '
            'this combination is edited. Palette index 0 is transparent. Reconstruction overwrites only pixel span bytes '
            'of edited images; headers, tables, names, unused bytes and .ha6/.pat/.pal are untouched.'
        ),
        'source': 'src/formats/src/CgFile.cpp; src/formats/include/sprite/CgFile.h; tests/unit/unit_tests.cpp',
        'classification': CLASS_CODE,
        'tags': ['cg', 'format', '8bpp', 'spans', 'palette'],
    },
    {
        'id': 'format-pal',
        'category': 'format',
        'title': '.pal palette files',
        'summary': 'Three families exist: stock chrNNN.pal (16-byte header, count at offset 12, then count x 1024-byte RGBA rows; stock files have 130 rows / 133136 bytes), UNI2-IM custom palettes (raw 1024-byte row, legacy UIPL container, or counted container with optional UI2E/legacy effect block and UNI2IMPL metadata trailer), and the project-derived 1176-byte container written by pal::serializeFile.',
        'body': (
            'Stock chrNNN.pal: 16-byte header, row count at offset 12, then count rows of 256 RGBA colours (1024 bytes each). '
            'Stock files audited here have 130 rows and 133136 bytes; row 0 is the default preview palette. Index 0 is always '
            'transparent when rendering sprites. UNI2-IM custom .pal in Palettes/<Character>/ is parsed by src/formats/src/'
            'PalFile.cpp: a raw 1024-byte row; a legacy UIPL file (4-byte magic, 4-byte version, 32-byte name, 32-byte creator, '
            '64-byte description, then 1024 colour bytes); or a counted container whose palette starts at offset 4 or 16, '
            'optionally followed by effect colours (a second 1024-byte row when count >= 2, or a UI2E compact block: magic '
            '"UI2E", uint16 count, count x 4 bytes [index,r,g,b]) and an optional UNI2IMPL trailer holding an 8-byte magic plus '
            '32-byte name, 32-byte creator and 64-byte description. pal::serializeFile writes a 16-byte header {0x0000ffff,1,0,1}, '
            'one 1024-byte row and a 136-byte UNI2IMPL trailer (1176 bytes total, no effect block). When a Type B variation '
            'package carries palette.pal, the add-on synthesizes a game-counted .pal (header {0x0000ffff,1,0,130} plus '
            '130 identical 1024-byte rows with alpha 255) and installs it as Mods/data/chrNNN/chrNNN.pal paired with the '
            'selected .cg; the _csel and _coloredit palettes are never touched. See docs/PALETTE_STUDIO.md.'
        ),
        'source': 'src/formats/src/PalFile.cpp; src/formats/include/sprite/PalFile.h; tests/unit/unit_tests.cpp',
        'classification': CLASS_CODE,
        'tags': ['pal', 'format', 'palette', 'uni2-im'],
    },
    {
        'id': 'format-pat',
        'category': 'format',
        'title': '.pat layered parts file (read-only)',
        'summary': '.pat is a DXT5/true-colour layered atlas file referenced by .ha6 layers; this toolchain parses it structurally for statistics only and never writes it.',
        'body': (
            'The .pat parser enumerates header fields, DXT5 texture blocks and layer records used for catalog statistics '
            '(pat_layer_uses per character). It is strictly read-only: no import, edit, reconstruction or packaging path '
            'writes .pat files. Variation packages and the native add-on only target data/chrNNN/chrNNN.cg; the package '
            'validator rejects .pat, .ha6, gameplay files and scripts.'
        ),
        'source': 'src/formats/src/PatFile.cpp; src/integration/src/VariantPackage.cpp; tests/unit/unit_tests.cpp',
        'classification': CLASS_CODE,
        'tags': ['pat', 'format', 'read-only'],
    },
    {
        'id': 'format-ha6',
        'category': 'format',
        'title': '.ha6 animation sequences (read-only)',
        'summary': '.ha6 holds animation sequences, frame durations and layer references to .cg sprites and .pat layers; it is parsed read-only to map sprites to animations.',
        'body': (
            'The read-only parser extracts 1000 sequences per character in the audited stock files, with frame durations and '
            'layer entries referencing .cg sprite indices and .pat layers. Known AT tags: ATBC and ATRF carry a 4-byte '
            'payload; ATS3, ATS5 and ATS6 carry no payload. Sequence names are raw bytes (Shift-JIS/CP932 in stock files); '
            'this toolchain only exposes an ASCII preview, so non-ASCII names are not decoded. The PPTP tag observed in parts '
            '992+ is parsed structurally but its semantics are unknown. No .ha6 file is ever modified.'
        ),
        'source': 'src/formats/src/Ha6File.cpp; src/extraction/src/Catalog.cpp; tests/unit/unit_tests.cpp',
        'classification': CLASS_CODE,
        'tags': ['ha6', 'format', 'read-only', 'animations'],
    },
    {
        'id': 'format-project',
        'category': 'format',
        'title': 'uni2-sprite project layout',
        'summary': 'A project is a directory with project.json, original/ copies+hashes, extracted/ PNG+metadata, edits/ overrides and an optional palette/.',
        'body': (
            'project.json records format 1, generator, character id/name/folder, source file sizes and SHA-256 hashes and '
            'palette mode (stock or custom). original/ holds byte-identical copies of chrNNN.cg/.pal/.pat/.ha6. extracted/ '
            'holds catalog.json, sprites/NNNN.png (8-bit indexed PNG preserving palette indices) and metadata/NNNN.json. '
            'edits/ holds edits.json and modified indexed PNGs; original sprites are never overwritten. palette/ stores an '
            'optional custom palette.pal. Every import is validated against the .cg layout before being written, so an '
            'unrepresentable edit can never corrupt the project or the archive.'
        ),
        'source': 'src/project/src/Project.cpp; src/project/include/sprite/Project.h; tests/integration/integration_tests.cpp',
        'classification': CLASS_CODE,
        'tags': ['project', 'format', 'workflow'],
    },
    {
        'id': 'format-variant-package',
        'category': 'format',
        'title': 'Type B variation package',
        'summary': 'A package is <outputRoot>/<CharacterFolder>/<VariantName>/ with manifest.json (format 2), sprites/chrNNN.cg and optional palette.pal; legacy format 1 packages with edited sprites/NNNN.png remain readable for validation and migration.',
        'body': (
            'manifest.json (format 2, kind "uni2-sprite-variant") records the character, assets (target data/chrNNN/chrNNN.cg), '
            'SHA-256 and size of the rebuilt .cg, the edited sprites as metadata only ({id,width,height}) with spriteCount, '
            'the optional palette object (path "palette.pal", size, sha256 and optional name) and explicit safety flags '
            '(gameplayDataModified=false, ha6Modified=false, scriptFilesModified=false, allowedTargetsOnly=true). The package '
            'contains only manifest.json, sprites/chrNNN.cg and the optional palette.pal. The native UNI2-IM add-on '
            'materialises the .cg at Mods/data/chrNNN/chrNNN.cg and, when '
            'palette.pal is declared, parses it with pal::parseFile and installs the synthesized 130-row game .pal at '
            'Mods/data/chrNNN/chrNNN.pal as an atomic pair with the .cg. Package validation re-checks hashes, sizes, safe '
            'paths, the .cg target restriction, the optional palette size/hash/format, sprite metadata (ids and dimensions) '
            'against the .cg image slots and rejects unexpected files; legacy format 1 packages are still '
            'validated with the PNG hash/decode/pixel round-trip of every edited sprite, and tools/assemble_mod.py compiles '
            'format 1 or 2 input into format 2 output.'
        ),
        'source': 'src/integration/src/VariantPackage.cpp; tests/integration/integration_tests.cpp; tests/integration/mcp_tests.cpp',
        'classification': CLASS_TEST,
        'tags': ['package', 'variant', 'format', 'uni2-im'],
    },
    {
        'id': 'format-sprite-bundle',
        'category': 'format',
        'title': 'Editable sprite transfer bundles',
        'summary': 'A bundle is a directory or archive (.zip, .tar, .tar.gz/.tgz) with manifest.json, indexed sprites/NNNN.png files and an optional palette/palette.pal, used to edit sprites elsewhere and import them back into a project.',
        'body': (
            'Bundle manifest (format 1, kind "uni2-sprite-bundle") records character identity, project name, source .cg '
            'SHA-256, custom palette metadata, and for each sprite its id, name, dimensions, modified flag, relative path, '
            'size and SHA-256. Sprites are exported as 8-bit indexed PNGs preserving UNI2 palette indices; missing or changed '
            'PNG hashes during inspection or import raise a warning rather than a rejection. Export supports the whole '
            'project, specific sprite ids or only modified sprites and can omit the palette. ZIP archives are stored or '
            'deflated; TAR archives are ustar; tar.gz/tgz uses a single gzip member. Readers enforce relative safe paths, '
            'duplicate/entry/size limits, no symlinks, no encryption/ZIP64/gzip trailing data or multi-member streams. '
            'Import validates every entry (character id, safe paths, archive CRCs, PNG probe, spans and dimensions) in a '
            'transactional pass before updating edits/, supports dry-run and RGBA opt-in, warns on PNGs changed since export, '
            'reverts edits that equal the original, and requires an explicit overwrite flag to replace or remove existing '
            'edits. Palette semantics: a declared palette/palette.pal is authoritative; without a declaration, the PLTE '
            'colours of 8-bit indexed PNGs at used indices 1..255 are captured when the project still uses the stock palette '
            'and must agree across all sprites. Index 0 and unused indices are ignored. A mismatch against the declared or '
            'project custom palette, or disagreement between sprites, is rejected (palette_mismatch / palette_inconsistent). '
            'RGBA PNGs map against the declared or captured target palette. A declared or captured palette switches the '
            'project to that custom palette before edits are normalized (paletteApplied / palette_applied=true); dry-run is '
            'safe and writes_performed includes palette changes. CLI: uni2-sprite bundle export|import|inspect|validate. MCP: '
            'bundle_export, bundle_import, bundle_inspect, bundle_validate. bundle validate / bundle_validate is read-only, '
            'checks every manifest, palette and sprite rule against a project without stopping at the first failure, and '
            'reports all issues plus per-sprite fields such as changed_pixels, outside_span_nonzero and representable.'
        ),
        'source': 'src/bundles/src/Bundle.cpp; src/cli/main.cpp; src/mcp/src/BundlesTools.cpp; tests/unit/unit_tests.cpp; tests/integration/mcp_tests.cpp',
        'classification': CLASS_TEST,
        'tags': ['bundle', 'zip', 'tar', 'format', 'workflow', 'transfer'],
    },
    {
        'id': 'workflow-game-import',
        'category': 'workflow',
        'title': 'Importing characters directly from a game installation',
        'summary': 'Game discovery scans an installed UNI2 folder or extracted data tree for chrNNN.cg/.pal/.pat/.ha6 candidates and imports a selected character into a new project without writing to game files.',
        'body': (
            'Recognized locations are <root>/chrNNN, <root>/data/chrNNN and <root>/UNI2-IM/Packs/*/data/chrNNN, '
            'plus UNI2-IM/, Packs/, data/ or a direct character folder as root. Only folders containing chrNNN.cg are '
            'reported; missing optional .pal/.pat/.ha6 files are tolerated. Candidates are labeled data, pack:<name> or '
            'custom, can be filtered explicitly by label, relative or absolute directory, and default to the data/ source '
            'when present. Import creates a normal project (copying originals, applying optional custom palette, extracting '
            'by default) and refuses project folders inside the game root, data/chrNNN or UNI2-IM. Game files are read-only '
            'and verified unchanged. CLI: uni2-sprite game list|import. MCP: game_list_characters, game_import_character.'
        ),
        'source': 'src/bundles/src/GameImport.cpp; src/cli/main.cpp; src/mcp/src/BundlesTools.cpp; tests/unit/unit_tests.cpp',
        'classification': CLASS_TEST,
        'tags': ['game', 'import', 'discovery', 'workflow', 'project'],
    },
    {
        'id': 'workflow-bundle-validation',
        'category': 'workflow',
        'title': 'Validate every sprite in an editable bundle',
        'summary': 'bundle_validate (CLI: uni2-sprite bundle validate --project DIR --bundle PATH [--format F] [--accept-rgba] [--json]) validates a bundle read-only against a project and reports every bundle, manifest, palette and per-sprite issue without writing anything.',
        'body': (
            'Exact requirement checklist enforced by validateBundle and mirrored by bundle_import: container entries are '
            'read safely (no duplicate names, no traversal, no unexpected files; only manifest.json, declared sprites/NNNN.png '
            'and declared palette/palette.pal; extra files such as EDIT_REPORT.md remain rejected); manifest format=1, '
            'kind=uni2-sprite-bundle, canonical lowercase chrNNN character id matching the project, non-empty sprite list, '
            'unique non-negative ids whose file is exactly sprites/%04d.png, positive dimensions matching the project .cg '
            'sprite, and lowercase 64-hex SHA-256; palette.file empty or palette/palette.pal, palette.custom=true requires '
            'a declared file, and a declared palette file must be present and parse with pal::parseFile (codes '
            'palette_declaration, palette_missing, palette_invalid, palette_unexpected). Each PNG must be a valid 8-bit '
            'palette-indexed PNG (colour type 3, bit depth 8, header dimensions equal to manifest and project dimensions, '
            'decodable pixel grid). Palette pre-pass before RGBA checks: a declared palette/palette.pal is authoritative and '
            'indexed PNG PLTE colours at used indices 1..255 must match it (else palette_mismatch); without a declaration, if '
            'the project is stock, PLTE differences at used indices 1..255 are captured and must be consistent across sprites '
            '(disagreement is palette_inconsistent); if the project already has a custom palette, differing indexed PNG '
            'colours are palette_mismatch. Index 0 and unused indices are ignored. RGBA/other PNGs are reported as '
            'not_indexed unless accept_rgba is enabled; RGBA diagnostics mirror rgbaToIndicesExact exactly: alpha 0 maps to '
            'index 0, alpha 1..254 is rejected (semi-transparent), opaque alpha 255 pixels must match the RGB of exactly one '
            'active palette index among 1..255 in the validation palette (declared palette, captured palette, else project '
            'active palette; zero matches = unmatched colour, multiple matches = ambiguous indices, each reported with '
            'pixel/colour counts and sample coordinates). Every non-zero pixel must lie inside a stored alignment span of '
            'that image (imageCoverage from the .cg); outside-span non-zero pixels are reported with count and sample (x,y) '
            'coordinates. Validation probes writeImage on a copy of the project .cg (representable), reads the original .cg '
            'image for changed_pixels, and reports missing originals or unprobeable images. Manifest size and hash mismatches '
            'are warnings only (import accepts those PNGs). The result is structured: valid, error_count, warning_count, '
            'sprite_count, valid_sprite_count, invalid_sprite_count, bundle-level issues, and one record per sprite with '
            'dimensions, colour type/bit depth, indexed/mapped_from_rgba, size/hash matches, changed_pixels, '
            'outside_span_nonzero, RGBA diagnostics, representable, valid and issues. Invalid bundles return ok=true with '
            'valid=false and exit code 1 in the CLI; operational errors (missing path, unknown format) fail as errors. '
            'Validation never writes project edits, bundles or game files; import reports paletteApplied/palette_applied '
            'when a declared or captured palette switches the project palette.'
        ),
        'source': 'src/bundles/src/Bundle.cpp; src/bundles/include/sprite/Bundle.h; src/formats/src/CgFile.cpp; src/cli/main.cpp; src/mcp/src/BundlesTools.cpp; tests/unit/unit_tests.cpp',
        'classification': CLASS_TEST,
        'tags': ['bundle', 'validation', 'workflow', 'png', 'spans', 'mcp'],
    },
    {
        'id': 'workflow-diagnostics-export',
        'category': 'workflow',
        'title': 'AI-oriented palette-index diagnostics export',
        'summary': 'diagnostics export (CLI uni2-sprite diagnostics export, MCP diagnostics_export, and the add-on Sprite Variations Diagnostics button) writes generic per-character diagnostic artifacts for a project or validated Type B package: a valid diagnostic .pal, used-index chart, sprite overview, per-index 1-bit masks, CSV, layout.json, manifest.json and README in en, pt-BR or es.',
        'body': (
            'The generic diagnostics exporter works for all 28 characters without per-character code and runs from a project '
            '(source working edits or original .cg) or a validated Type B package. Outputs: a valid UNI2-IM counted diagnostic '
            '.pal assigning distinct artificial colours to used indices (unused dark, index 0 black), a 16x16 used-index chart '
            'PNG, a 2048px sprite overview PNG, per-index 1-bit mask sheets (4096px wide, shared crop layout), an index counts '
            'CSV including original palette row 0 colours, layout.json, manifest.json (file hashes, totals, used indices) and '
            'a localized README (language en, pt-BR or es). palette_mode original uses the stock/original row 0; active uses '
            'the project custom palette when set (or package palette.pal when present); embedded uses the .cg embedded '
            'palette; custom requires palette_file. Outputs are folder-only or optional zip and must be written outside the '
            'source folder; an existing non-empty output_dir or zip requires overwrite=true and confirm_overwrite=true. CLI: '
            'uni2-sprite diagnostics export (--project DIR | --package DIR) --out DIR [--source working|original] '
            '[--palette original|active|embedded|custom] [--palette-file FILE.pal] [--label NAME] [--lang en|pt-BR|es] '
            '[--zip] [--force] [--json]. MCP: diagnostics_export in the bundles domain (51 tools total). In the add-on menu, '
            'each valid variation has a Diagnostics/Diagnósticos button writing <selector>|<language> to diagnostics.request; '
            'the native OnFrame handler exports with paletteMode original to '
            '<UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/ and removes the request. In-game '
            'menu click and exported-file pickup have not been verified inside the running game.'
        ),
        'source': 'src/diagnostics/src/Diagnostics.cpp; src/cli/main.cpp; src/mcp/src/BundlesTools.cpp; src/addon/ModSpritesAddon.cpp; src/addon/menu.lua; tests/unit/unit_tests.cpp; tests/integration/mcp_tests.cpp',
        'classification': CLASS_TEST,
        'tags': ['diagnostics', 'export', 'palette', 'workflow', 'mcp', 'addon'],
    },
    {
        'id': 'workflow-extraction',
        'category': 'workflow',
        'title': 'Sprite extraction and metadata',
        'summary': 'Extraction decodes every supported .cg image into an indexed PNG plus metadata JSON and a catalog linking sprites to .ha6 animations and .pat layers.',
        'body': (
            'Command: uni2-sprite extract --project DIR. MCP: project_extract. Only 8bpp typeId 0 inline-span images are '
            'decoded; others are listed in catalog.json as unsupported and never written. catalog.json embeds the .cg/.pat/.ha6 '
            'statistics, all sprites with dimensions and usage counts, and 1000 sequences with frame counts, durations, cg and '
            'pat layer counts and the sprite ids used by each sequence. Indexed PNGs keep palette indices so the working image '
            'never goes through quantisation.'
        ),
        'source': 'src/extraction/src/Catalog.cpp; src/project/src/Project.cpp; src/image/src/Image.cpp',
        'classification': CLASS_CODE,
        'tags': ['extraction', 'workflow', 'png', 'animations'],
    },
    {
        'id': 'workflow-editing',
        'category': 'workflow',
        'title': 'Editing sprites in indexed pixels',
        'summary': 'Edit the indexed PNG (GUI pixel tools, sprite_edit_pixels or sprite_import_png) and import it; only pixels inside the stored alignment spans with non-zero indices are allowed outside transparency.',
        'body': (
            'The editor paints palette indices, never RGB colours, so all shadows and palette swaps keep working. When '
            'importing an indexed PNG the pipeline checks dimensions (must match exactly), palette indices and that every '
            'non-zero pixel lies inside a stored alignment span of that image in the .cg. Importing with RGBA is allowed '
            'only when every colour maps unambiguously to an active-palette index. Edited PNGs and edits.json go to edits/. '
            'Revert removes edits for a sprite or all sprites. The writer never changes image sizes or table layout.'
        ),
        'source': 'src/project/src/Project.cpp; src/formats/src/CgFile.cpp; src/editor/src/EditorModel.cpp',
        'classification': CLASS_TEST,
        'tags': ['editing', 'workflow', 'png', 'spans'],
    },
    {
        'id': 'workflow-reconstruction',
        'category': 'workflow',
        'title': 'Reconstruction and validation',
        'summary': 'Reconstruction writes edited images back into a copy of the original .cg in place, validates the result with the same parser and can verify a byte-identical round-trip when nothing changed.',
        'body': (
            'Command: uni2-sprite validate --project DIR (project_integrity via MCP). With no edits the rebuilt .cg is '
            'byte-identical to original/chrNNN.cg. With edits only the changed image pixel bytes differ (the audit reports '
            'changed_bytes=2 for a 2-pixel edit on every character). validateRebuiltCg re-parses the output and compares '
            'every unedited image and metadata field. Change of image dimensions is rejected. Packages are validated again '
            'after building (package validate).'
        ),
        'source': 'src/reconstruction/src/Reconstructor.cpp; src/project/src/Project.cpp; src/cli/audit.cpp',
        'classification': CLASS_TEST,
        'tags': ['reconstruction', 'validation', 'workflow'],
    },
    {
        'id': 'workflow-lua',
        'category': 'workflow',
        'title': 'Sandboxed Lua automation',
        'summary': 'Lua 5.4 automation runs read-only scripts against an opened project with app.project/sprites/edited/palette/sprite_stats and log/fail; os, io, package, debug, require and load are removed.',
        'body': (
            'CLI: uni2-sprite lua run --script FILE [--project DIR]. MCP: script_lua_run, script_lua_capabilities. Lua cannot '
            'write files, launch processes or install anything; it inspects the project and reports through log/fail. '
            'Runtime or sandbox errors are returned as a structured result with ok=false and exit_code=1 (not a protocol error).'
        ),
        'source': 'src/lua/src/LuaAutomation.cpp; tests/integration/mcp_tests.cpp; tests/unit/unit_tests.cpp',
        'classification': CLASS_TEST,
        'tags': ['lua', 'automation', 'workflow'],
    },
    {
        'id': 'workflow-mcp',
        'category': 'workflow',
        'title': 'Headless MCP servers',
        'summary': 'uni2-mcp exposes the tool registry in 11 domains over stdio JSON-RPC 2.0 (newline-delimited JSON or Content-Length framing) using the same C++ core as the CLI and editor; per-domain binaries are also built.',
        'body': (
            'Domains (51 tools): projects (5), formats (5), sprites (8), animations (4), palettes (4, expanded by PAL Color Studio tools), '
            'reconstruction (3), characters (4), variations (5), bundles (7: bundle_export, bundle_import, bundle_inspect, '
            'bundle_validate, game_list_characters, game_import_character, diagnostics_export), scripts (2), knowledge (4). Tool calls validate input and output '
            'against JSON schemas; writes are explicit and guarded (data/chrNNN game paths and original/ are refused; variation '
            'install requires confirm=true and creates backups). Each call is appended to an audit log (default '
            '$UNI2_MCP_AUDIT_LOG or $UNI2_SPRITE_STATE_DIR/mcp-audit.jsonl, otherwise '
            '~/.local/state/Uni2-ModSprites-Addon/mcp-audit.jsonl on Linux or %LOCALAPPDATA%/Uni2-ModSprites-Addon on Windows). '
            'Schema files can be regenerated with uni2-mcp --dump-schemas DIR.'
        ),
        'source': 'src/mcp/src/*.cpp; tests/integration/mcp_tests.cpp; mcp/schemas/index.json',
        'classification': CLASS_TEST,
        'tags': ['mcp', 'automation', 'workflow'],
    },
    {
        'id': 'workflow-pixel-editing',
        'category': 'workflow',
        'title': 'Painting art into indexed sprite pixels',
        'summary': 'To add clothing or props they must be painted into the indexed sprite pixels inside the stored alignment spans.',
        'body': (
            'Edits change palette indices of existing sprite pixels. The pixels must stay inside the writable span '
            'rectangles exposed by format_inspect_cg_image (or import fails with "outside the stored alignment spans"). '
            'Art must fit existing image dimensions and spans, then is imported with uni2-sprite import, validated, '
            'rebuilt and packaged.'
        ),
        'source': 'src/formats/src/CgFile.cpp; src/project/src/Project.cpp; tests/integration/integration_tests.cpp',
        'classification': CLASS_TEST,
        'tags': ['workflow', 'editing', 'pixels', 'spans'],
    },
    {
        'id': 'workflow-uni2im-integration',
        'category': 'workflow',
        'title': 'UNI2-IM hybrid add-on integration',
        'summary': 'The Uni2-ModSprites-Addon hybrid add-on (menu.lua + Uni2ModSpritesAddon.dll, UNI2-IM API v7 + Lua UI) scans Type B variation packages, writes catalog.json for its F1 -> Mod Sprite Variations window and materialises selected .cg assets to UNI2-IM/Mods/data/chrNNN/chrNNN.cg plus a synthesized 130-row .pal to Mods/data/chrNNN/chrNNN.pal when the package declares palette.pal, switching selections live and exporting AI-oriented diagnostics from a menu button on a background worker thread without blocking the game loop.',
        'body': (
            'The add-on lives at UNI2-IM/Addons/Uni2-ModSprites-Addon/ with addon.ini (Id = uni2-modsprites-addon, '
            'Entry = menu.lua, Native = Uni2ModSpritesAddon.dll; settings Enabled and Variation under '
            'Addon.uni2-modsprites-addon), menu.lua and Uni2ModSpritesAddon.dll exporting UNI2_AddonInit and '
            'UNI2_AddonShutdown. At init the native DLL scans UNI2-IM/Palettes/<CharacterFolder>/<VariationFolder>/, '
            'validates Type B manifests (format 1 or 2) and hashes, writes catalog.json (including invalid candidates and their problem, '
            'palette flag and paletteTarget), and installs each selected sprites/chrNNN.cg to '
            'UNI2-IM/Mods/data/chrNNN/chrNNN.cg, where UNI2-IM\'s existing file-override layer loads it. When the package '
            'manifest declares a palette (path palette.pal, size, sha256), the add-on validates it with pal::parseFile, '
            'synthesizes the game-counted 130-row .pal (header {0x0000ffff,1,0,130} plus 130 identical rows with alpha 255) '
            'and installs it atomically as a pair with the .cg at UNI2-IM/Mods/data/chrNNN/chrNNN.pal; _csel and _coloredit '
            'palettes are never touched. Pre-existing unmanaged .cg or .pal files block the pair (skipped=2) and are never '
            'overwritten. With an empty Variation selector a character is applied automatically only when exactly one valid '
            'package exists; none applies nothing; otherwise comma/semicolon/pipe-separated selectors (Character/Variation, '
            'Character/id, Character/name or a unique name) choose packages. menu.lua renders the Sprite Variations window '
            'in UNI2-IM\'s F1 -> Mod launcher cards from catalog.json and state.json, with Use per variation, Use none '
            '(vanilla) per character, Auto/None, an enable toggle, Refresh packages and a per-variation Diagnostics/'
            'Diagnósticos button that writes <selector>|<language> to diagnostics.request. The native OnFrame callback polls '
            'apply.request, rescan.request and diagnostics.request every ~400 ms and applies changes live without restarting '
            'the game. For diagnostics it consumes diagnostics.request via takeDiagnosticsRequest and starts a low-priority '
            'Win32 worker thread (CreateThread + THREAD_PRIORITY_BELOW_NORMAL) that runs exportVariationDiagnostics without '
            'calling host APIs; completion is published under a CRITICAL_SECTION and drained by OnFrame on the game thread '
            'for HostLog/HostToast, only one export runs at a time (a new request is consumed and ignored with a warning), and '
            'UNI2_AddonShutdown waits for and closes the worker before the DLL unloads. The worker exports folder-only to '
            '<addonDir>/diagnostics/<Character>_<Variation>/ with exportPackageDiagnostics (paletteMode original). Managed '
            'overrides are tracked in state.json; disabling the add-on or deselecting/removing a package removes only '
            'previously managed unchanged files (.cg and synthesized .pal). Gameplay data is never modified. The add-on does '
            'not patch UNI2-IM binaries and does not add entries to UNI2-IM\'s Palettes list. Because Entry = menu.lua loads '
            'before the DLL, menu.lua is guarded by a Lua host-stub contract test, luac -p and tools/check_repo.py. In-game '
            'loading, rendering, non-blocking diagnostics export and .pal override pickup remain under investigation '
            '(unit/smoke/PE checks only).'
        ),
        'source': 'src/addon/ModSpritesAddon.cpp; src/addon/AddonEntry.cpp; src/addon/menu.lua; src/addon/addon.ini; tools/verify_addon.py; docs/PALETTE_INTEGRATION.md',
        'classification': CLASS_TEST,
        'tags': ['uni2-im', 'integration', 'addon', 'palettes', 'variants'],
    },
    {
        'id': 'workflow-mod-assembly',
        'category': 'workflow',
        'title': 'Assembling the Mod and adding modified characters',
        'summary': 'The CMake target uni2-mod (tools/assemble_mod.py) validates Type B packages from inbox/ and --variants, stages the native UNI2-IM add-on and installs packages under UNI2-IM/Palettes/<Character>/<Name>/, writes BUILD_INFO.json and optionally zips the result.',
        'body': (
            'Drop Type B packages (folders containing manifest.json, or zip archives) into inbox/ and run '
            'python3 tools/assemble_mod.py --addon-dir <staged add-on> --out dist/Uni2-ModSprites-Addon --zip '
            '(or cmake --build build --target uni2-mod). The hybrid add-on is built from src/addon/ with the '
            'uni2_modsprites_addon CMake target (Win32, UNI2-IM add-on API v7 + Lua UI) and verified by tools/verify_addon.py '
            '(PE32 i386 DLL, exports UNI2_AddonInit and UNI2_AddonShutdown) with menu.lua staged alongside addon.ini. Each '
            'package is structurally validated (format 1 or 2), compiled to format 2 under '
            'UNI2-IM/Palettes/<Character>/<Name>/ (manifest.json + sprites/chrNNN.cg + optional palette.pal) and, when '
            'the uni2-sprite CLI is available, validated again with "uni2-sprite package validate". '
            'Only .cg asset targets are accepted; optional palette.pal travels with the package. Existing variations are skipped unless '
            '--overwrite is passed. The Mod contains '
            'UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}, UNI2-IM/Palettes/ and '
            'BUILD_INFO.json; it ships no UNI2-IM runtime binaries and no variation packages by default. Executable names '
            'remain uni2-sprite, uni2-sprite-editor, uni2-sprite-audit and uni2-mcp*.'
        ),
        'source': 'tools/assemble_mod.py; tools/build_mod.ps1; tools/verify_addon.py; CMakeLists.txt; docs/MOD_BUILDING.md',
        'classification': CLASS_TEST,
        'tags': ['mod', 'workflow', 'inbox', 'packaging', 'addon'],
    },
    {
        'id': 'limitation-sparse-spans',
        'category': 'limitation',
        'title': 'Pixels outside stored spans cannot be written',
        'summary': 'Each .cg image only stores alignment rectangles; pixels outside them are implicitly transparent and importing non-zero indices there is rejected.',
        'body': (
            'An import that paints outside the stored rectangles of an image fails with "pixel (x,y) is outside the stored '
            'alignment spans (implicitly transparent) and must keep index 0". New art must fit inside the existing spans of '
            'the sprite or use another sprite whose spans cover the area. Image dimensions and table layout cannot be changed.'
        ),
        'source': 'src/formats/src/CgFile.cpp; src/project/src/Project.cpp',
        'classification': CLASS_TEST,
        'tags': ['limitation', 'spans', 'editing'],
    },
    {
        'id': 'limitation-unsupported-encodings',
        'category': 'limitation',
        'title': 'Only 8bpp typeId 0 inline-span images are editable',
        'summary': 'Images with other typeId/bpp values, copyFlag alignments, unused entries or overlapping/out-of-bounds spans are catalogued but never edited.',
        'body': (
            'All 28 audited stock character .cg files had 0 unsupported, 0 unused, 0 overlapping and 0 out-of-bounds spans. '
            'If another build or modded .cg file contains those encodings, extraction lists them and reconstruction/build is '
            'blocked for them rather than guessing.'
        ),
        'source': 'src/formats/src/CgFile.cpp; src/integration/src/VariantPackage.cpp',
        'classification': CLASS_CODE,
        'tags': ['limitation', 'cg', 'safety'],
    },
    {
        'id': 'limitation-readonly-ha6-pat',
        'category': 'limitation',
        'title': '.ha6 and .pat are never modified',
        'summary': 'Animation scripts (.ha6) and true-colour atlas layers (.pat) are read-only; editor packages only target data/chrNNN/chrNNN.cg.',
        'body': (
            'The variation package validator accepts only the target data/chrNNN/chrNNN.cg inside a package; .pat, .ha6, '
            'gameplay files and scripts are rejected. The MCP reconstruct_build tool refuses writes into original/, '
            'data/chrNNN paths, .ha6 or .pat files. Palette changes on top of sprite variations are carried as palette.pal '
            'in the package, never through .ha6/.pat.'
        ),
        'source': 'src/integration/src/VariantPackage.cpp; src/mcp/src/ReconstructionTools.cpp',
        'classification': CLASS_TEST,
        'tags': ['limitation', 'ha6', 'pat', 'safety'],
    },
    {
        'id': 'limitation-ha6-names',
        'category': 'limitation',
        'title': 'Shift-JIS sequence names and PPTP tag are not decoded',
        'summary': 'Raw .ha6 name bytes are shown as an ASCII preview only; PPTP tags in parts 992+ are counted but their semantics are unknown.',
        'body': (
            'Sequence names in stock .ha6 files are Shift-JIS/CP932; the JSON output replaces non-ASCII bytes so output is '
            'valid UTF-8. No CP932 table is bundled yet. Parts 992+ use a PPTP tag whose payload semantics have not been '
            'determined; sprites referenced there are still extracted if present in the .cg.'
        ),
        'source': 'src/formats/src/Ha6File.cpp; src/mcp/src/AnimationTools.cpp',
        'classification': CLASS_PARTIAL,
        'tags': ['limitation', 'ha6', 'encoding'],
    },
    {
        'id': 'limitation-ingame-validation',
        'category': 'limitation',
        'title': 'In-game validation is still pending',
        'summary': 'No step of this pipeline has been exercised inside the running game in this environment; add-on loading, sprite display, animation playback and rendering must be checked manually.',
        'body': (
            'What is proven: extraction, indexed editing, bundle palette capture/validation, import validation, '
            'reconstruction round-trip, package validation including palette.pal, diagnostics export, the native add-on '
            'unit tests (apply, palette override, catalog/none selector, diagnostics export, menu.lua contract) and '
            'disposable-layout smoke test, Lua 5.4 syntax check, and static PE verification of a MinGW i686 cross-build. '
            'What is not proven: loading the add-on inside the real UNI2-IM host, actual sprite display in a match, live '
            'menu selection in the host UI, Mods/data/chrNNN/chrNNN.pal being served to the game (palette override), the '
            'menu Diagnostics button and its exported folder, reload timing (the .cg/.pal are loaded at character '
            'selection, so reload the character after switching), and P1/P2 conflicts when the same character is selected '
            'with different sprite variants. Use the manual checklist in docs/MOD_BUILDING.md before claiming game '
            'support.'
        ),
        'source': 'docs/MOD_BUILDING.md; docs/ROADMAP.md; docs/PALETTE_INTEGRATION.md',
        'classification': CLASS_PARTIAL,
        'tags': ['limitation', 'validation', 'game'],
    },
    {
        'id': 'limitation-windows-runtime',
        'category': 'limitation',
        'title': 'Windows binaries are cross-compiled and not executed here',
        'summary': 'The MinGW i686 build produces PE32 console and GUI executables (statically linked libgcc/libstdc++), but no 32-bit Wine or Windows host was available to run them.',
        'body': (
            'All libraries, CLI, audit tool, MCP servers and the Win32/GDI editor link successfully with the MinGW i686 '
            'toolchain. Runtime behaviour on Windows (GDI drawing, common dialogs, path handling) still needs a real Windows '
            'run or CI job. The GTK 3 editor is exercised on Linux/X11 only.'
        ),
        'source': 'cmake/toolchain-mingw-i686.cmake; docs/BUILDING.md; docs/ROADMAP.md',
        'classification': CLASS_PARTIAL,
        'tags': ['limitation', 'windows', 'build'],
    },
]


def character_facts(c):
    cid = c['character']
    name = c['name']
    cat = c['catalog']
    pipe = c['pipeline']
    files = c['files']
    status = 'Supported' if c['status'] == 'suportado' else c['status']
    summary = (f"{name} ({cid}) {files['cg']['size']} byte .cg with {cat['images']} images "
               f"({cat['editable']} editable), {cat['sequences']} sequences, {cat['palette_rows']} palette rows; "
               f"automated pipeline passed.")
    body = (
        f"Character folder: {c['folder']}. Files: cg {files['cg']['size']} B sha256 {files['cg']['sha256']}; "
        f"pal {files['pal']['size']} B sha256 {files['pal']['sha256']}; "
        f"pat {files['pat']['size']} B sha256 {files['pat']['sha256']}; "
        f"ha6 {files['ha6']['size']} B sha256 {files['ha6']['sha256']}. "
        f"Catalog: images={cat['images']}, editable={cat['editable']}, unsupported={cat['unsupported']}, "
        f"unused={cat['unused']}, referenced={cat['referenced']}, sequences={cat['sequences']}, "
        f"pat_layer_uses={cat['pat_layer_uses']}, invalid_cg_references={cat['invalid_cg_references']}, "
        f"palette_rows={cat['palette_rows']}, pixel_bytes={cat['pixel_bytes']}, "
        f"overlapping_spans={cat['overlapping_spans']}, out_of_bounds_spans={cat['out_of_bounds_spans']}, "
        f"in_place_safe={str(cat['in_place_safe']).lower()}. "
        f"Pipeline: no_edit_round_trip={str(pipe['no_edit_round_trip']).lower()}, "
        f"no_edit_byte_identical={str(pipe['no_edit_byte_identical']).lower()}, "
        f"edit_sprite={pipe['edit_sprite_id']}:{pipe['edit_sprite_name']}, "
        f"changed_pixels={pipe['edit_changed_pixels']}, reconstruct_ok={str(pipe['reconstruct_ok']).lower()}, "
        f"validate_rebuilt_ok={str(pipe['validate_rebuilt_ok']).lower()}, "
        f"reconstruct_round_trip_ok={str(pipe['reconstruct_round_trip_ok']).lower()}, "
        f"changed_bytes={pipe['changed_bytes']}, "
        f"dimension_change_rejected={str(pipe['dimension_change_rejected']).lower()}, "
        f"package_valid={str(pipe['package_valid']).lower()}, package_manifest_format={pipe.get('package_manifest_format', 2)}, "
        f"package_sprite_count={pipe.get('package_sprite_count', 1)}, rebuilt_cg_sha256={pipe['rebuilt_sha256']}. "
        f"Compatibility matrix: extraction/import/reconstruction = Reconstruction validated; validation inside the game = "
        f"Under investigation (not exercised in the running game). Overall automated status: {status}."
    )
    facts = [{
        'id': f'character-{cid}',
        'category': 'character',
        'title': f'{name} ({cid})',
        'summary': summary,
        'body': body,
        'source': f'characters/{cid}-{c["folder"]}/; tests via uni2-sprite-audit; uni2-audit-report.json',
        'classification': CLASS_TEST,
        'tags': [cid, c['folder'].lower(), 'character', 'compatibility'],
        'characters': [cid],
    }, {
        'id': f'limitation-{cid}-ingame',
        'category': 'limitation',
        'title': f'{name} ({cid}): in-game validation pending',
        'summary': f'{name} passes automated extraction/edit/reconstruction/package tests, but selection and rendering inside the running game have not been verified.',
        'body': (
            f'Automated audit for {name} ({cid}) passed; recorded numbers are in the fact character-{cid} and in '
            f'characters/{cid}-{c["folder"]}/VALIDATION_REPORT.md. '
            f'Remaining manual work: install a variation package under UNI2-IM/Palettes/ with the add-on enabled, select '
            f'{name} in the game after the add-on materialises Mods/data/{cid}/{cid}.cg, and confirm idle/attack/win '
            f'animations, transparency and palette behaviour. Until then the matrix column "Validated inside the game" stays '
            f'"Under investigation".'
        ),
        'source': f'characters/{cid}-{c["folder"]}/VALIDATION_REPORT.md; docs/CHARACTER_COMPATIBILITY.md',
        'classification': CLASS_PARTIAL,
        'tags': ['limitation', 'validation', cid],
        'characters': [cid],
    }]
    return facts


def write_character_docs(root, report, c):
    folder = f"{c['character']}-{c['folder']}"
    out = root / 'characters' / folder
    out.mkdir(parents=True, exist_ok=True)
    cid, name, cat, pipe, files = c['character'], c['name'], c['catalog'], c['pipeline'], c['files']
    status = 'Supported (automated)' if c['status'] == 'suportado' else c['status']

    def write(name_, text):
        (out / name_).write_text(text.strip() + '\n')

    write('CHARACTER.md', f"""
# {name} ({cid})

- Asset folder: `data/{cid}/` (audit copies live outside the repository).
- Internal catalog folder name: `{c['folder']}`.
- Automated status: **{status}** — extraction, editing, import, reconstruction and package validated by automated test (`uni2-sprite-audit`).
- In-game status: **Under investigation** — not executed inside the game in this environment; see `VALIDATION_REPORT.md`.

## Original files

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `{cid}.cg` | {files['cg']['size']} | `{files['cg']['sha256']}` |
| `{cid}.pal` | {files['pal']['size']} | `{files['pal']['sha256']}` |
| `{cid}.pat` | {files['pat']['size']} | `{files['pat']['sha256']}` |
| `{cid}.ha6` | {files['ha6']['size']} | `{files['ha6']['sha256']}` |

## Technical summary

- `.cg` images: {cat['images']} ({cat['editable']} editable, {cat['unsupported']} unsupported, {cat['unused']} unused).
- `.ha6` sequences: {cat['sequences']}; `.pat` layer uses: {cat['pat_layer_uses']}.
- Stock `.pal` rows: {cat['palette_rows']}.
- Pixel bytes: {cat['pixel_bytes']}; `.cg` file size: {cat['file_bytes']} bytes.
- `inPlaceSafe`: {str(cat['in_place_safe']).lower()} (overlapping spans: {cat['overlapping_spans']}, out of bounds: {cat['out_of_bounds_spans']}).

Sources: `knowledge/index.json` (fact `character-{cid}`), audit report produced by `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
""")

    write('FILE_FORMATS.md', f"""
# {name} — file formats

| Format | File | Read | Write | Note |
|---|---|---|---|---|
| `.cg` (BMP Cutter3) | `{cid}.cg` | full | pixel bytes of edited images only | 8bpp, `typeId=0`, inline spans, `copyFlag=0`; {cat['images']} images |
| `.pal` stock | `{cid}.pal` | full (1024-byte rows) | never | {cat['palette_rows']} rows; row 0 is the default active palette |
| `.pat` | `{cid}.pat` | structural/statistics | never | DXT5 true-colour atlas; {cat['pat_layer_uses']} layer uses |
| `.ha6` | `{cid}.ha6` | sequences, frames, durations, references | never | {cat['sequences']} sequences; Shift-JIS names are not decoded |

Output formats: 8-bit indexed PNG (working sprites) and the manifest format 2 Type B variation package (`manifest.json` + `sprites/{cid}.cg` + optional `palette.pal`).
""")

    write('SPRITE_STRUCTURE.md', f"""
# {name} — sprite structure

- Catalog: {cat['images']} images; {cat['editable']} editable; {cat['unsupported']} unsupported; {cat['unused']} unused; {cat['referenced']} referenced; invalid `.cg` references: {cat['invalid_cg_references']}.
- Pixel bytes: {cat['pixel_bytes']} inside a {cat['file_bytes']} byte file.
- Each image has its own canvas; only alignment rectangles (spans) store pixels. Outside them a pixel is implicitly transparent (index 0) and cannot be written.
- Index 0 is transparency; the remaining indices select palette entries (no quantisation, no RGB conversion).

## Editing policy

- The extracted PNG is 8-bit indexed with the same dimensions as the image.
- Dimension changes are rejected on import.
- Non-zero pixels outside spans are rejected before anything is recorded in `edits/`.
- Reconstruction rewrites only pixel bytes of edited images inside `{cid}.cg`.

See `FILE_FORMATS.md` and `knowledge/index.json` (`format-cg`, `limitation-sparse-spans`).
""")

    write('ANIMATION_MAPPING.md', f"""
# {name} — sprite ↔ animation mapping

- Source: `{cid}.ha6`, parsed read-only by the shared core (`src/formats/src/Ha6File.cpp`, `src/extraction/src/Catalog.cpp`).
- Sequences: {cat['sequences']}; each sequence has `id`, `name`, `frameCount`, `totalDuration`, `cgLayerCount`, `patLayerCount` and a list of sprite ids in `extracted/catalog.json` (section `sequences`).
- Each `extracted/metadata/NNNN.json` lists the sequences using the sprite (`animations`) and detailed uses (`uses`).
- `.pat` layer references: {cat['pat_layer_uses']} (not editable).
- Sequence names: Shift-JIS bytes are exposed only as an ASCII preview (`?` for non-ASCII); the meaning of `PPTP` (parts 992+) is undetermined.
- `.ha6` is never modified; sprite variations do not change the animation mapping.

Query: MCP `animation_list`, `animation_info`, `animation_sprites`, `animation_check`; CLI `uni2-sprite list/inspect`.
""")

    write('PALETTE_INFORMATION.md', f"""
# {name} — palettes

- Stock `.pal`: {files['pal']['size']} bytes, {cat['palette_rows']} rows of 256 RGBA colours (1024 bytes per row) after a 16-byte header.
- Default active project palette: row 0 of the stock `.pal` (fallback: the `.cg` embedded palette with opaque alpha).
- The `.cg` contains eight embedded 1024-byte palettes at `0x14`; the first is read as a reference.
- Transparency is always index 0, never the palette alpha byte.
- Custom palette: `uni2-sprite palette set --project DIR --pal FILE.pal` (UNI2-IM custom `.pal`) or MCP `palette_write_custom` + `palette_set_project`.
- A variation package may include `palette.pal` (optional). The native add-on validates it, synthesizes the 130-row game `.pal` and installs it atomically with the `.cg` at `Mods/data/chrNNN/chrNNN.pal`; unmanaged `.cg`/`.pal` files block the pair. In-game pickup of `.pal` is not yet verified here.

Detailed palette authoring lives in PAL Color Studio; see `docs/PALETTE_STUDIO.md`.
""")

    write('LIMITATIONS.md', f"""
# {name} — limitations

1. **In-game validation pending**: the pipeline is validated by automated tests, not inside the running game. The matrix column "Validated inside the game" remains "Under investigation".
2. **Fixed dimensions**: width/height cannot change and new spans cannot be created; new art must fit the existing spans (see `limitation-sparse-spans`).
3. **8bpp typeId 0 only**: images with another `typeId`, `bpp`, `copyFlag` or overlapping/out-of-bounds spans would be blocked (this character: {cat['unsupported']} unsupported, {cat['overlapping_spans']} overlapping, {cat['out_of_bounds_spans']} out of bounds).
4. **`.ha6`/`.pat` read-only**: never written; Shift-JIS names are not decoded; `PPTP` semantics unknown.
5. **P1/P2 conflict**: a sprite variation installs one `{cid}.cg` in `Mods/data/{cid}/`; if both players pick {name} with different sprite variants, the last selection wins.
6. **Reload**: the `.cg` is loaded at character selection; applying/removing a variation takes effect on the next character load.
""")

    write('VALIDATION_REPORT.md', f"""
# {name} — validation report

Run: `uni2-sprite-audit` (headless, disposable project per character, never writes to original files). The values below are copied from the audit report.

| Check | Result |
|---|---|
| Create project + copy/hash originals | `create_ok={str(pipe['create_ok']).lower()}` |
| Extraction | `extract_ok={str(pipe['extract_ok']).lower()}` — {pipe['extracted']} extracted, {pipe['already_present']} already present, {pipe['skipped_unsupported']} unsupported |
| Project integrity | `integrity_ok={str(pipe['integrity_ok']).lower()}` |
| No-edit round-trip | `no_edit_round_trip={str(pipe['no_edit_round_trip']).lower()}`, byte-identical `{str(pipe['no_edit_byte_identical']).lower()}` |
| Unchanged import | `unchanged_import_ok={str(pipe['unchanged_import_ok']).lower()}`, changed `{str(pipe['unchanged_import_changed']).lower()}` |
| Representative edit (2 pixels) | sprite {pipe['edit_sprite_id']} (`{pipe['edit_sprite_name']}`): `edit_import_ok={str(pipe['edit_import_ok']).lower()}`, changed pixels {pipe['edit_changed_pixels']}, `edits_index_ok={str(pipe['edits_index_ok']).lower()}` |
| Reconstruction | `reconstruct_ok={str(pipe['reconstruct_ok']).lower()}`, `validate_rebuilt_ok={str(pipe['validate_rebuilt_ok']).lower()}`, round-trip `{str(pipe['reconstruct_round_trip_ok']).lower()}`, changed bytes {pipe['changed_bytes']} |
| Dimension change rejection | `dimension_change_rejected={str(pipe['dimension_change_rejected']).lower()}` |
| Revert | `revert_ok={str(pipe['revert_ok']).lower()}`, clean `{str(pipe['revert_clean']).lower()}` |
| Type B package | `package_built={str(pipe['package_built']).lower()}`, `package_valid={str(pipe['package_valid']).lower()}`, manifest format {pipe.get('package_manifest_format', 2)}, sprites {pipe.get('package_sprite_count', 1)} |
| Rebuilt `.cg` SHA-256 | `{pipe['rebuilt_sha256']}` |

## Compatibility matrix (this character)

| Stage | State |
|---|---|
| File discovery | Confirmed by automated test |
| Extraction | Confirmed by automated test |
| Editing | Confirmed by automated test |
| Import | Confirmed by automated test |
| Reconstruction | Reconstruction validated |
| UNI2-IM add-on integration | Under investigation (unit/smoke tested; not loaded inside the game here) |
| In-game validation | Under investigation |

Manual test still pending: install the add-on and a variation, launch the game, confirm the add-on logs the active variation and installs `Mods/data/chrNNN/chrNNN.cg`, then check selection, animations, transparency and reload. Checklist in `docs/MOD_BUILDING.md`.
""")

    write_localized_character_docs(root, c)



LOCALIZED_DOCS = {
    'pt-BR': {
        'status_supported': 'Suportado (automatizado)',
        'character': """# {name} ({cid})

- Pasta de assets: `data/{cid}/` (as cópias da auditoria ficam fora do repositório).
- Nome interno da pasta no catálogo: `{folder}`.
- Status automatizado: **{status}** — extração, edição, importação, reconstrução e pacote validados por teste automatizado (`uni2-sprite-audit`).
- Status dentro do jogo: **Em investigação** — não executado dentro do jogo neste ambiente; veja `VALIDATION_REPORT.md`.

## Arquivos originais

| Arquivo | Tamanho (bytes) | SHA-256 |
|---|---:|---|
| `{cid}.cg` | {cg_size} | `{cg_sha}` |
| `{cid}.pal` | {pal_size} | `{pal_sha}` |
| `{cid}.pat` | {pat_size} | `{pat_sha}` |
| `{cid}.ha6` | {ha6_size} | `{ha6_sha}` |

## Resumo técnico

- Imagens `.cg`: {images} ({editable} editáveis, {unsupported} não suportadas, {unused} não usadas).
- Sequências `.ha6`: {sequences}; usos de camadas `.pat`: {pat_layer_uses}.
- Linhas da `.pal` stock: {palette_rows}.
- Bytes de píxeis: {pixel_bytes}; tamanho do `.cg`: {file_bytes} bytes.
- `inPlaceSafe`: {in_place_safe} (spans sobrepostos: {overlapping_spans}, fora dos limites: {out_of_bounds_spans}).

Fontes: `knowledge/index.json` (fato `character-{cid}`), relatório da auditoria gerado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
""",
        'formats': """# {name} — formatos de arquivo

| Formato | Arquivo | Leitura | Escrita | Observação |
|---|---|---|---|---|
| `.cg` (BMP Cutter3) | `{cid}.cg` | completa | somente bytes de píxeis de imagens editadas | 8bpp, `typeId=0`, spans inline, `copyFlag=0`; {images} imagens |
| `.pal` stock | `{cid}.pal` | completa (linhas de 1024 bytes) | nunca | {palette_rows} linhas; a linha 0 é a paleta ativa padrão |
| `.pat` | `{cid}.pat` | estrutural/estatística | nunca | atlas true-colour DXT5; {pat_layer_uses} usos de camada |
| `.ha6` | `{cid}.ha6` | sequências, quadros, durações, referências | nunca | {sequences} sequências; nomes Shift-JIS não decodificados |

Formatos de saída: PNG indexado de 8 bits (sprites de trabalho) e pacote de variação Tipo B com manifesto formato 2 (`manifest.json` + `sprites/{cid}.cg` + `palette.pal` opcional).
""",
        'structure': """# {name} — estrutura dos sprites

- Catálogo: {images} imagens; {editable} editáveis; {unsupported} não suportadas; {unused} não usadas; {referenced} referenciadas; referências `.cg` inválidas: {invalid_cg_references}.
- Bytes de píxeis: {pixel_bytes} dentro de um arquivo de {file_bytes} bytes.
- Cada imagem tem seu próprio canvas; apenas retângulos de alinhamento (spans) armazenam píxeis. Fora deles, o píxel é implicitamente transparente (índice 0) e não pode ser escrito.
- O índice 0 é transparência; os demais índices selecionam cores da paleta (sem quantização, sem conversão para RGB).

## Política de edição

- O PNG extraído é indexado de 8 bits com as mesmas dimensões da imagem.
- Mudanças de dimensão são rejeitadas na importação.
- Píxeis não zero fora dos spans são rejeitados antes de qualquer registro em `edits/`.
- A reconstrução regrava somente os bytes de píxeis das imagens editadas dentro de `{cid}.cg`.

Veja `FILE_FORMATS.md` e `knowledge/index.json` (`format-cg`, `limitation-sparse-spans`).
""",
        'animation': """# {name} — mapeamento sprite ↔ animação

- Origem: `{cid}.ha6`, lido somente para leitura pelo núcleo compartilhado (`src/formats/src/Ha6File.cpp`, `src/extraction/src/Catalog.cpp`).
- Sequências: {sequences}; cada sequência tem `id`, `name`, `frameCount`, `totalDuration`, `cgLayerCount`, `patLayerCount` e uma lista de ids de sprites em `extracted/catalog.json` (seção `sequences`).
- Cada `extracted/metadata/NNNN.json` lista as sequências que usam o sprite (`animations`) e usos detalhados (`uses`).
- Referências de camada `.pat`: {pat_layer_uses} (não editáveis).
- Nomes de sequência: bytes Shift-JIS aparecem só como prévia ASCII (`?` para não ASCII); o significado de `PPTP` (partes 992+) não foi determinado.
- `.ha6` nunca é modificado; variações de sprite não alteram o mapeamento de animações.

Consulta: MCP `animation_list`, `animation_info`, `animation_sprites`, `animation_check`; CLI `uni2-sprite list/inspect`.
""",
        'palette': """# {name} — paletas

- `.pal` stock: {pal_size} bytes, {palette_rows} linhas de 256 cores RGBA (1024 bytes por linha) após um cabeçalho de 16 bytes.
- Paleta ativa padrão do projeto: linha 0 da `.pal` stock (fallback: paleta embutida do `.cg` com alpha opaco).
- O `.cg` contém oito paletas embutidas de 1024 bytes em `0x14`; a primeira é lida como referência.
- Transparência é sempre o índice 0, nunca o byte alpha da paleta.
- Paleta customizada: `uni2-sprite palette set --project DIR --pal FILE.pal` (`.pal` customizado do UNI2-IM) ou MCP `palette_write_custom` + `palette_set_project`.
- Um pacote de variação pode incluir `palette.pal` (opcional). O add-on nativo o valida, sintetiza a `.pal` de jogo com 130 linhas e a instala atomicamente com o `.cg` em `Mods/data/chrNNN/chrNNN.pal`; arquivos `.cg`/`.pal` não gerenciados bloqueiam o par. A captura da `.pal` dentro do jogo ainda não foi verificada aqui.

A autoria detalhada de paletas pertence ao PAL Color Studio; veja `docs/PALETTE_STUDIO.md`.
""",
        'limitations': """# {name} — limitações

1. **Validação dentro do jogo pendente**: o pipeline é validado por testes automatizados, não dentro do jogo em execução. A coluna "Validado dentro do jogo" da matriz permanece "Em investigação".
2. **Dimensões fixas**: largura/altura não podem mudar e novos spans não podem ser criados; arte nova precisa caber nos spans existentes (veja `limitation-sparse-spans`).
3. **Somente 8bpp typeId 0**: imagens com outro `typeId`, `bpp`, `copyFlag` ou spans sobrepostos/fora dos limites seriam bloqueadas (neste personagem: {unsupported} não suportadas, {overlapping_spans} sobrepostos, {out_of_bounds_spans} fora dos limites).
4. **`.ha6`/`.pat` somente leitura**: nunca gravados; nomes Shift-JIS não decodificados; semântica de `PPTP` desconhecida.
5. **Conflito P1/P2**: uma variação de sprite instala um `{cid}.cg` em `Mods/data/{cid}/`; se os dois jogadores escolherem {name} com variações de sprite diferentes, a última seleção vence.
6. **Recarga**: o `.cg` é carregado na seleção de personagem; aplicar/remover uma variação vale no próximo carregamento do personagem.
""",
        'validation': """# {name} — relatório de validação

Execução: `uni2-sprite-audit` (headless, projeto descartável por personagem, nunca escreve nos arquivos originais). Os valores abaixo vêm do relatório da auditoria.

| Verificação | Resultado |
|---|---|
| Criar projeto + copiar/hash dos originais | `create_ok={create_ok}` |
| Extração | `extract_ok={extract_ok}` — {extracted} extraídos, {already_present} já presentes, {skipped_unsupported} não suportados |
| Integridade do projeto | `integrity_ok={integrity_ok}` |
| Round-trip sem edição | `no_edit_round_trip={no_edit_round_trip}`, idêntico byte a byte `{no_edit_byte_identical}` |
| Importação sem alterações | `unchanged_import_ok={unchanged_import_ok}`, alterado `{unchanged_import_changed}` |
| Edição representativa (2 píxeis) | sprite {edit_sprite_id} (`{edit_sprite_name}`): `edit_import_ok={edit_import_ok}`, píxeis alterados {edit_changed_pixels}, `edits_index_ok={edits_index_ok}` |
| Reconstrução | `reconstruct_ok={reconstruct_ok}`, `validate_rebuilt_ok={validate_rebuilt_ok}`, round-trip `{reconstruct_round_trip_ok}`, bytes alterados {changed_bytes} |
| Rejeição de mudança de dimensão | `dimension_change_rejected={dimension_change_rejected}` |
| Reversão | `revert_ok={revert_ok}`, limpo `{revert_clean}` |
| Pacote Tipo B | `package_built={package_built}`, `package_valid={package_valid}`, manifesto formato {package_manifest_format}, sprites {package_sprite_count} |
| SHA-256 do `.cg` reconstruído | `{rebuilt_sha256}` |

## Matriz de compatibilidade (este personagem)

| Etapa | Estado |
|---|---|
| Descoberta de arquivos | Confirmado por teste automatizado |
| Extração | Confirmado por teste automatizado |
| Edição | Confirmado por teste automatizado |
| Importação | Confirmado por teste automatizado |
| Reconstrução | Reconstrução validada |
| Integração via add-on do UNI2-IM | Em investigação (testes unitários/smoke; não carregado dentro do jogo aqui) |
| Validação dentro do jogo | Em investigação |

Teste manual pendente: instalar o add-on e uma variação, abrir o jogo, confirmar no log do add-on a variação ativa e a instalação de `Mods/data/chrNNN/chrNNN.cg`, e então verificar seleção, animações, transparência e recarga. Checklist em `docs/MOD_BUILDING.md`.
""",
    },
    'es': {
        'status_supported': 'Soportado (automatizado)',
        'character': """# {name} ({cid})

- Carpeta de assets: `data/{cid}/` (las copias de auditoría viven fuera del repositorio).
- Nombre interno de la carpeta en el catálogo: `{folder}`.
- Estado automatizado: **{status}** — extracción, edición, importación, reconstrucción y paquete validados por prueba automatizada (`uni2-sprite-audit`).
- Estado dentro del juego: **En investigación** — no ejecutado dentro del juego en este entorno; vea `VALIDATION_REPORT.md`.

## Archivos originales

| Archivo | Tamaño (bytes) | SHA-256 |
|---|---:|---|
| `{cid}.cg` | {cg_size} | `{cg_sha}` |
| `{cid}.pal` | {pal_size} | `{pal_sha}` |
| `{cid}.pat` | {pat_size} | `{pat_sha}` |
| `{cid}.ha6` | {ha6_size} | `{ha6_sha}` |

## Resumen técnico

- Imágenes `.cg`: {images} ({editable} editables, {unsupported} no soportadas, {unused} sin usar).
- Secuencias `.ha6`: {sequences}; usos de capas `.pat`: {pat_layer_uses}.
- Filas de `.pal` stock: {palette_rows}.
- Bytes de píxeles: {pixel_bytes}; tamaño del `.cg`: {file_bytes} bytes.
- `inPlaceSafe`: {in_place_safe} (spans superpuestos: {overlapping_spans}, fuera de límites: {out_of_bounds_spans}).

Fuentes: `knowledge/index.json` (hecho `character-{cid}`), informe de auditoría generado por `uni2-sprite-audit`, `docs/CHARACTER_COMPATIBILITY.md`.
""",
        'formats': """# {name} — formatos de archivo

| Formato | Archivo | Lectura | Escritura | Nota |
|---|---|---|---|---|
| `.cg` (BMP Cutter3) | `{cid}.cg` | completa | solo bytes de píxeles de imágenes editadas | 8bpp, `typeId=0`, spans inline, `copyFlag=0`; {images} imágenes |
| `.pal` stock | `{cid}.pal` | completa (filas de 1024 bytes) | nunca | {palette_rows} filas; la fila 0 es la paleta activa por defecto |
| `.pat` | `{cid}.pat` | estructural/estadística | nunca | atlas true-colour DXT5; {pat_layer_uses} usos de capa |
| `.ha6` | `{cid}.ha6` | secuencias, cuadros, duraciones, referencias | nunca | {sequences} secuencias; nombres Shift-JIS no decodificados |

Formatos de salida: PNG indexado de 8 bits (sprites de trabajo) y paquete de variación Tipo B con manifiesto formato 2 (`manifest.json` + `sprites/{cid}.cg` + `palette.pal` opcional).
""",
        'structure': """# {name} — estructura de los sprites

- Catálogo: {images} imágenes; {editable} editables; {unsupported} no soportadas; {unused} sin usar; {referenced} referenciadas; referencias `.cg` inválidas: {invalid_cg_references}.
- Bytes de píxeles: {pixel_bytes} dentro de un archivo de {file_bytes} bytes.
- Cada imagen tiene su propio canvas; solo los rectángulos de alineación (spans) almacenan píxeles. Fuera de ellos el píxel es implícitamente transparente (índice 0) y no se puede escribir.
- El índice 0 es transparencia; los demás índices seleccionan colores de la paleta (sin cuantización, sin conversión a RGB).

## Política de edición

- El PNG extraído es indexado de 8 bits con las mismas dimensiones de la imagen.
- Los cambios de dimensión se rechazan al importar.
- Los píxeles no cero fuera de los spans se rechazan antes de registrar nada en `edits/`.
- La reconstrucción reescribe solo los bytes de píxeles de las imágenes editadas dentro de `{cid}.cg`.

Vea `FILE_FORMATS.md` y `knowledge/index.json` (`format-cg`, `limitation-sparse-spans`).
""",
        'animation': """# {name} — mapeo sprite ↔ animación

- Origen: `{cid}.ha6`, leído en modo solo lectura por el núcleo compartido (`src/formats/src/Ha6File.cpp`, `src/extraction/src/Catalog.cpp`).
- Secuencias: {sequences}; cada secuencia tiene `id`, `name`, `frameCount`, `totalDuration`, `cgLayerCount`, `patLayerCount` y una lista de ids de sprites en `extracted/catalog.json` (sección `sequences`).
- Cada `extracted/metadata/NNNN.json` lista las secuencias que usan el sprite (`animations`) y usos detallados (`uses`).
- Referencias de capa `.pat`: {pat_layer_uses} (no editables).
- Nombres de secuencia: los bytes Shift-JIS se muestran solo como vista previa ASCII (`?` para no ASCII); el significado de `PPTP` (partes 992+) no está determinado.
- `.ha6` nunca se modifica; las variaciones de sprite no cambian el mapeo de animaciones.

Consulta: MCP `animation_list`, `animation_info`, `animation_sprites`, `animation_check`; CLI `uni2-sprite list/inspect`.
""",
        'palette': """# {name} — paletas

- `.pal` stock: {pal_size} bytes, {palette_rows} filas de 256 colores RGBA (1024 bytes por fila) después de una cabecera de 16 bytes.
- Paleta activa por defecto del proyecto: fila 0 de la `.pal` stock (respaldo: paleta incrustada del `.cg` con alpha opaco).
- El `.cg` contiene ocho paletas incrustadas de 1024 bytes en `0x14`; la primera se lee como referencia.
- La transparencia es siempre el índice 0, nunca el byte alpha de la paleta.
- Paleta personalizada: `uni2-sprite palette set --project DIR --pal FILE.pal` (`.pal` personalizada de UNI2-IM) o MCP `palette_write_custom` + `palette_set_project`.
- Un paquete de variación puede incluir `palette.pal` (opcional). El add-on nativo lo valida, sintetiza la `.pal` de juego de 130 filas y la instala de forma atómica con el `.cg` en `Mods/data/chrNNN/chrNNN.pal`; archivos `.cg`/`.pal` no gestionados bloquean el par. La captura de la `.pal` dentro del juego aún no se ha verificado aquí.

La autoría detallada de paletas pertenece a PAL Color Studio; vea `docs/PALETTE_STUDIO.md`.
""",
        'limitations': """# {name} — limitaciones

1. **Validación dentro del juego pendiente**: el pipeline se valida con pruebas automatizadas, no dentro del juego en ejecución. La columna "Validado dentro del juego" de la matriz sigue en "En investigación".
2. **Dimensiones fijas**: ancho/alto no pueden cambiar y no se pueden crear nuevos spans; el arte nuevo debe caber en los spans existentes (vea `limitation-sparse-spans`).
3. **Solo 8bpp typeId 0**: las imágenes con otro `typeId`, `bpp`, `copyFlag` o spans superpuestos/fuera de límites se bloquearían (en este personaje: {unsupported} no soportadas, {overlapping_spans} superpuestos, {out_of_bounds_spans} fuera de límites).
4. **`.ha6`/`.pat` solo lectura**: nunca se escriben; nombres Shift-JIS no decodificados; semántica de `PPTP` desconocida.
5. **Conflicto P1/P2**: una variación de sprite instala un `{cid}.cg` en `Mods/data/{cid}/`; si ambos jugadores eligen {name} con variaciones de sprite distintas, gana la última selección.
6. **Recarga**: el `.cg` se carga en la selección de personaje; aplicar/quitar una variación surte efecto en la próxima carga del personaje.
""",
        'validation': """# {name} — informe de validación

Ejecución: `uni2-sprite-audit` (headless, proyecto desechable por personaje, nunca escribe en los archivos originales). Los valores siguientes provienen del informe de auditoría.

| Comprobación | Resultado |
|---|---|
| Crear proyecto + copiar/hash de originales | `create_ok={create_ok}` |
| Extracción | `extract_ok={extract_ok}` — {extracted} extraídos, {already_present} ya presentes, {skipped_unsupported} no soportados |
| Integridad del proyecto | `integrity_ok={integrity_ok}` |
| Round-trip sin edición | `no_edit_round_trip={no_edit_round_trip}`, idéntico byte a byte `{no_edit_byte_identical}` |
| Importación sin cambios | `unchanged_import_ok={unchanged_import_ok}`, modificado `{unchanged_import_changed}` |
| Edición representativa (2 píxeles) | sprite {edit_sprite_id} (`{edit_sprite_name}`): `edit_import_ok={edit_import_ok}`, píxeles modificados {edit_changed_pixels}, `edits_index_ok={edits_index_ok}` |
| Reconstrucción | `reconstruct_ok={reconstruct_ok}`, `validate_rebuilt_ok={validate_rebuilt_ok}`, round-trip `{reconstruct_round_trip_ok}`, bytes modificados {changed_bytes} |
| Rechazo de cambio de dimensión | `dimension_change_rejected={dimension_change_rejected}` |
| Reversión | `revert_ok={revert_ok}`, limpio `{revert_clean}` |
| Paquete Tipo B | `package_built={package_built}`, `package_valid={package_valid}`, manifiesto formato {package_manifest_format}, sprites {package_sprite_count} |
| SHA-256 del `.cg` reconstruido | `{rebuilt_sha256}` |

## Matriz de compatibilidad (este personaje)

| Etapa | Estado |
|---|---|
| Descubrimiento de archivos | Confirmado por prueba automatizada |
| Extracción | Confirmado por prueba automatizada |
| Edición | Confirmado por prueba automatizada |
| Importación | Confirmado por prueba automatizada |
| Reconstrucción | Reconstrucción validada |
| Integración mediante add-on de UNI2-IM | En investigación (pruebas unitarias/smoke; no cargado dentro del juego aquí) |
| Validación dentro del juego | En investigación |

Prueba manual pendiente: instalar el add-on y una variación, abrir el juego, confirmar en el registro del add-on la variación activa y la instalación de `Mods/data/chrNNN/chrNNN.cg`, y luego verificar selección, animaciones, transparencia y recarga. Lista de verificación en `docs/MOD_BUILDING.md`.
""",
    },
}


def write_localized_character_docs(root, c):
    cid, name, cat, pipe, files = c['character'], c['name'], c['catalog'], c['pipeline'], c['files']
    for lang, docs in LOCALIZED_DOCS.items():
        out = root / 'characters' / f"{cid}-{c['folder']}" / lang
        out.mkdir(parents=True, exist_ok=True)
        status = docs['status_supported'] if c['status'] == 'suportado' else c['status']
        values = dict(
            name=name, cid=cid, folder=c['folder'], status=status,
            cg_size=files['cg']['size'], cg_sha=files['cg']['sha256'],
            pal_size=files['pal']['size'], pal_sha=files['pal']['sha256'],
            pat_size=files['pat']['size'], pat_sha=files['pat']['sha256'],
            ha6_size=files['ha6']['size'], ha6_sha=files['ha6']['sha256'],
            images=cat['images'], editable=cat['editable'], unsupported=cat['unsupported'],
            unused=cat['unused'], referenced=cat['referenced'], sequences=cat['sequences'],
            pat_layer_uses=cat['pat_layer_uses'], invalid_cg_references=cat['invalid_cg_references'],
            palette_rows=cat['palette_rows'], pixel_bytes=cat['pixel_bytes'],
            file_bytes=cat['file_bytes'], overlapping_spans=cat['overlapping_spans'],
            out_of_bounds_spans=cat['out_of_bounds_spans'],
            in_place_safe=str(cat['in_place_safe']).lower(),
            create_ok=str(pipe['create_ok']).lower(), extract_ok=str(pipe['extract_ok']).lower(),
            extracted=pipe['extracted'], already_present=pipe['already_present'],
            skipped_unsupported=pipe['skipped_unsupported'], integrity_ok=str(pipe['integrity_ok']).lower(),
            no_edit_round_trip=str(pipe['no_edit_round_trip']).lower(),
            no_edit_byte_identical=str(pipe['no_edit_byte_identical']).lower(),
            unchanged_import_ok=str(pipe['unchanged_import_ok']).lower(),
            unchanged_import_changed=str(pipe['unchanged_import_changed']).lower(),
            edit_sprite_id=pipe['edit_sprite_id'], edit_sprite_name=pipe['edit_sprite_name'],
            edit_import_ok=str(pipe['edit_import_ok']).lower(), edit_changed_pixels=pipe['edit_changed_pixels'],
            edits_index_ok=str(pipe['edits_index_ok']).lower(),
            reconstruct_ok=str(pipe['reconstruct_ok']).lower(),
            validate_rebuilt_ok=str(pipe['validate_rebuilt_ok']).lower(),
            reconstruct_round_trip_ok=str(pipe['reconstruct_round_trip_ok']).lower(),
            changed_bytes=pipe['changed_bytes'],
            dimension_change_rejected=str(pipe['dimension_change_rejected']).lower(),
            revert_ok=str(pipe['revert_ok']).lower(), revert_clean=str(pipe['revert_clean']).lower(),
            package_built=str(pipe['package_built']).lower(), package_valid=str(pipe['package_valid']).lower(),
            package_manifest_format=pipe.get('package_manifest_format', 2),
            package_sprite_count=pipe.get('package_sprite_count', 1),
            rebuilt_sha256=pipe['rebuilt_sha256'],
        )
        for filename, template in (('CHARACTER.md', 'character'), ('FILE_FORMATS.md', 'formats'),
                                   ('SPRITE_STRUCTURE.md', 'structure'),
                                   ('ANIMATION_MAPPING.md', 'animation'),
                                   ('PALETTE_INFORMATION.md', 'palette'),
                                   ('LIMITATIONS.md', 'limitations'),
                                   ('VALIDATION_REPORT.md', 'validation')):
            (out / filename).write_text(docs[template].format(**values).strip() + '\n')


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--report', required=True, help='audit report JSON produced by uni2-sprite-audit')
    ap.add_argument('--repo', default=str(Path(__file__).resolve().parent.parent), help='repository root')
    args = ap.parse_args()
    report = json.loads(Path(args.report).read_text())
    repo = Path(args.repo)
    facts = list(FORMAT_FACTS)
    for c in report['characters']:
        facts.extend(character_facts(c))
        write_character_docs(repo, report, c)
    index = {
        'format': 1,
        'generator': 'tools/generate_knowledge.py',
        'source_report': 'uni2-sprite-audit JSON (uni2-audit-report.json, outside the repository)',
        'classifications': [
            CLASS_CODE, CLASS_TEST, CLASS_GAME, CLASS_PARTIAL, 'Hypothesis', 'Unknown',
        ],
        'characters': [
            {'id': c['character'], 'name': c['name'], 'folder': c['folder'],
             'audit_status': c['status'], 'automated_compatibility': 'Reconstruction validated',
             'in_game': 'Under investigation',
             'cg_sha256': c['files']['cg']['sha256'], 'images': c['catalog']['images']}
            for c in report['characters']
        ],
        'facts': facts,
    }
    knowledge = repo / 'knowledge'
    knowledge.mkdir(exist_ok=True)
    (knowledge / 'index.json').write_text(json.dumps(index, ensure_ascii=False, indent=2) + '\n')
    print(f"wrote {len(facts)} facts to {knowledge / 'index.json'} and docs for {len(report['characters'])} characters")


if __name__ == '__main__':
    main()
