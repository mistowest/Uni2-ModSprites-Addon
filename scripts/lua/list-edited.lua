-- Read-only list of saved edits with per-sprite statistics.
-- Example:
--   scripts/linux/run-lua.sh --project /path/to/project --script scripts/lua/list-edited.lua
local edited = app.edited()
log("edited_count", #edited)
for _, id in ipairs(edited) do
  local stats, err = app.sprite_stats(id)
  if not stats then
    fail("sprite_stats failed", id, err)
  else
    log(string.format(
      "sprite %d: %dx%d opaque=%d transparent=%d unique_colors=%d",
      id, stats.width, stats.height, stats.opaque, stats.transparent, stats.unique_colors))
  end
end
