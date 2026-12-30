# `diagnostics_export`

- **Server:** `uni2-mcp` / `uni2-mcp-bundles` (domain `bundles`)
- **Title:** Export AI-oriented palette-index diagnostics
- **Read-only:** no
- **Destructive:** no
- **Idempotent:** no
- **Open world:** no (local files only)

## Description

Export generic palette-index diagnostics for any character from a project or a validated Type B variation package: a valid UNI2-IM counted .pal with distinct artificial colours per used index (unused dark, index 0 black), a 16x16 used-index chart PNG, a 2048px sprite overview PNG, per-index 1-bit mask sheets (4096px wide, shared crop layout), an index counts CSV with original palette row 0 colours, layout.json, manifest.json (file hashes, totals, used indices) and a localized README (language en, pt-BR or es). Palette mode original uses the stock/original row 0, active uses the project custom palette when set (or package palette.pal when present), embedded uses the .cg embedded palette, custom requires palette_file. Outputs are written outside the source folder; an existing non-empty output_dir or zip requires overwrite=true and confirm_overwrite=true.

## Writes

Writes diagnostic artifacts (valid .pal, used-index chart, sprite overview, per-index 1-bit masks, CSV, layout.json, manifest.json, README.txt and optional zip) to output_dir; never modifies project, package or game files

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `confirm_overwrite` | `boolean` | no | Must also be true with overwrite to replace existing output/zip |
| `create_zip` | `boolean` | no | Also archive the output folder as a zip (default false) |
| `label` | `string` | no | Artifact filename prefix (default: sanitized character name) |
| `language` | `string` | no | Language for README.txt (default en) |
| `output_dir` | `string` | yes | Destination folder for diagnostic artifacts, created outside the project/package |
| `overwrite` | `boolean` | no | Allow replacing existing diagnostic output/zip (default false) |
| `package_dir` | `string` | no | Validated Type B variation package directory (provide exactly one of project_dir or package_dir) |
| `palette_file` | `string` | no | Custom .pal file; only valid when palette_mode is custom |
| `palette_mode` | `string` | no | Palette row 0 used for original colour columns (default original) |
| `project_dir` | `string` | no | Editable project directory (provide exactly one of project_dir or package_dir) |
| `source` | `string` | no | Project sprite source: working edits or original .cg (default working) |
| `zip_path` | `string` | no | Optional zip output path; requires create_zip=true and defaults to <output_dir>.zip |

Schemas: [JSON schema](../schemas/tools/diagnostics_export.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
