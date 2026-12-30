# `animation_sprites`

- **Server:** `uni2-mcp` / `uni2-mcp-animations` (domain `animations`)
- **Title:** Map sequence and sprite usage
- **Read-only:** yes
- **Destructive:** no
- **Idempotent:** yes
- **Open world:** no (local files only)

## Description

Mapping query: with sequence_id, list every .cg sprite used by that sequence; with sprite_id, list every animation that uses the sprite plus bounded frame/layer/offset usages. Read-only.

## Writes

Nothing; read-only.

## Inputs

| Input | Type | Required | Description |
|---|---|---|---|
| `max_usages` | `integer` | no | Maximum usage entries when querying a sprite (default 50) |
| `project_dir` | `string` | yes |  |
| `sequence_id` | `integer` | no | Sequence to list sprites for (mutually exclusive with sprite_id) |
| `sprite_id` | `integer` | no | Sprite to list animations/usages for (mutually exclusive with sequence_id) |

Schemas: [JSON schema](../schemas/tools/animation_sprites.json). Full reference:
[MCP_TOOLS_REFERENCE.md](../../docs/MCP_TOOLS_REFERENCE.md).
