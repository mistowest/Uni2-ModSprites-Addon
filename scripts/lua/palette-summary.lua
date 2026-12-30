-- Read-only palette summary and index usage report for the sandboxed Lua runner.
-- Example:
--   scripts/linux/run-lua.sh --project /path/to/project --script scripts/lua/palette-summary.lua
local p = app.project()
local pal = app.palette()
log("character", p.character_id, p.character_name)
log("custom", tostring(pal.custom), "name", pal.name)
log("from_stock", tostring(pal.from_stock), "stock_rows", pal.stock_rows)

local sprites = app.sprites()
local used = {}
local used_count = 0
local opacity = 0
for _, sprite in ipairs(sprites) do
  local stats, err = app.sprite_stats(sprite.id)
  if not stats then
    log("warning", "sprite", sprite.id, err)
  else
    opacity = opacity + stats.opaque
    for index, count in pairs(stats.colors) do
      if index ~= 0 and count > 0 then
        if not used[index] then
          used[index] = 0
          used_count = used_count + 1
        end
        used[index] = used[index] + count
      end
    end
  end
end

local indices = {}
for index in pairs(used) do
  indices[#indices + 1] = index
end
table.sort(indices)

log("sprites", #sprites, "used_indices", used_count, "opaque_pixels", opacity)
for _, index in ipairs(indices) do
  log("index", index, used[index])
end
