# `project_extract`

- **Server:** `uni2-mcp` / `uni2-mcp-projects` (domain `projects`)
- **Title:** Extract project sprites
- **Read-only:** no
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Extract (or force re-extract) every supported .cg image as an 8-bit indexed PNG plus metadata under the project's extracted/ folder. Existing extracted files are kept unless force is true.

## Writes

Writes indexed PNGs and metadata JSON files under <project_dir>/extracted/ (never touches original/)

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `force` | `boolean` | no | Overwrite already extracted PNG/metadata files (default false) |
| `project_dir` | `string` | yes |  |

Schemas: [JSON schema](../schemas/tools/project_extract.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
