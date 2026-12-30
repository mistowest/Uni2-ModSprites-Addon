# `project_info`

- **Server:** `uni2-mcp` / `uni2-mcp-projects` (domain `projects`)
- **Title:** Inspect sprite project
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Load an existing project, verify its original files against project.json hashes, and report catalog, palette, extraction and edit status without changing any file.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `project_dir` | `string` | yes | Project directory containing project.json |

Schemas: [JSON schema](../schemas/tools/project_info.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
