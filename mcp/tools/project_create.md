# `project_create`

- **Server:** `uni2-mcp` / `uni2-mcp-projects` (domain `projects`)
- **Title:** Create sprite project
- **Read-only:** no
- **Destructive:** no
- **Idempotent:** no
- **Open world:** no (local files only)

## Description

Create a UNI2 sprite editing project from original .cg/.pal/.pat/.ha6 files. The project folder must be empty or absent. Originals are copied and hashed; extraction is performed immediately by default. Read-only with respect to the supplied source files.

## Writes

Creates project.json, copies originals into <project_dir>/original/, and optionally extracts PNGs/metadata into <project_dir>/extracted/

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `cg_path` | `string` | yes | Path to the character's original .cg file |
| `extract` | `boolean` | no | Extract all supported sprites immediately (default true) |
| `ha6_path` | `string` | no | Optional .ha6 path; inferred from the .cg sibling when omitted |
| `name` | `string` | yes | Display name of the project |
| `pal_path` | `string` | no | Optional stock .pal path; inferred from the .cg sibling when omitted |
| `palette_path` | `string` | no | Optional custom UNI2-IM .pal to use as the project palette |
| `pat_path` | `string` | no | Optional .pat path; inferred from the .cg sibling when omitted |
| `project_dir` | `string` | yes | New or empty directory that will hold project.json and all project data |

Schemas: [JSON schema](../schemas/tools/project_create.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
