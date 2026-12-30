# `animation_info`

- **Server:** `uni2-mcp` / `uni2-mcp-animations` (domain `animations`)
- **Title:** Inspect one animation sequence
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Read one .ha6 sequence from the project's original animation file and return its frames (duration, hitbox/attackbox counters) and visual layers (slot, kind, sprite, offsets, sprite validity and modified status), bounded by max_frames. Read-only.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `max_frames` | `integer` | no | Frames with layer details to include (default 50) |
| `project_dir` | `string` | yes |  |
| `sequence_id` | `integer` | yes |  |

Schemas: [JSON schema](../schemas/tools/animation_info.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
