# `animation_check`

- **Server:** `uni2-mcp` / `uni2-mcp-animations` (domain `animations`)
- **Title:** Check animation consistency heuristics
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Check the project's animation/sprite consistency after edits: invalid .cg references, which animations are affected by each edited sprite, fully transparent edited sprites, opaque pixels touching the bitmap border (alignment/clipping heuristic) and sequences without visual layers. Heuristic checks complement, but do not replace, in-game visual review. Read-only.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `max_issues` | `integer` | no | Maximum issues returned (default 50) |
| `project_dir` | `string` | yes |  |

Schemas: [JSON schema](../schemas/tools/animation_check.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
