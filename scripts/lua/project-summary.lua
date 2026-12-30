-- Read-only project summary for the sandboxed Lua runner.
-- Example:
--   scripts/linux/run-lua.sh --project /path/to/project --script scripts/lua/project-summary.lua
local p = app.project()
log("project", p.name)
log("character", p.character_id, p.character_name, p.character_folder)
log("sprites", p.sprite_count, "editable", p.editable_count, "edited", p.edited_count)
log("custom_palette", tostring(p.custom_palette), "palette_name", p.palette_name)
log("palette_from_stock", tostring(p.palette_from_stock))

local edited = app.edited()
if #edited > 0 then
  local ids = {}
  for _, id in ipairs(edited) do
    ids[#ids + 1] = tostring(id)
  end
  log("edited_ids", table.concat(ids, ","))
else
  log("edited_ids", "(none)")
end
