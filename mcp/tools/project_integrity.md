# `project_integrity`

- **Server:** `uni2-mcp` / `uni2-mcp-projects` (domain `projects`)
- **Title:** Verify project originals
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Check that the project's original/ files still match the sizes and SHA-256 hashes recorded in project.json. Returns an error result if any original was modified or is missing.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `project_dir` | `string` | yes |  |

Schemas: [JSON schema](../schemas/tools/project_integrity.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
