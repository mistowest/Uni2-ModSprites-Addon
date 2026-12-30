-- Uni2-ModSprites-Addon interactive menu (UNI2-IM Lua UI companion).
--
-- The native DLL owns package validation and .cg materialisation; this script
-- only presents catalog.json (written by the DLL) in an overlay window and
-- writes the add-on settings (Enabled / Variation) or a diagnostics export
-- request. The native frame callback notices the request files, applies the
-- selection live and exports diagnostics without restarting the game.

local SECTION = "Addon.uni2-modsprites-addon"
local ADDON_DIR = uni2.fs.addon_dir()
local CATALOG_PATH = ADDON_DIR .. "/catalog.json"
local STATE_PATH = ADDON_DIR .. "/state.json"
local APPLY_REQUEST = ADDON_DIR .. "/apply.request"
local RESCAN_REQUEST = ADDON_DIR .. "/rescan.request"
local DIAGNOSTICS_REQUEST = ADDON_DIR .. "/diagnostics.request"

local lang = tostring(uni2.language() or "en"):lower()
local function pick(english, portuguese, spanish)
	if lang:sub(1, 2) == "pt" then
		return portuguese
	end
	if lang:sub(1, 2) == "es" then
		return spanish
	end
	return english
end

local T = {
	title = pick("Sprite Variations", "Variações de Sprites", "Variaciones de Sprites"),
	summary = pick(
		"Choose which sprite variation is active for each character.",
		"Escolha qual variação de sprites fica ativa para cada personagem.",
		"Elige qué variación de sprites está activa para cada personaje."),
	intro = pick(
		"Pick one sprite variation per character. Changes are applied live; if the character is already loaded, reload it or restart the game.",
		"Escolha uma variação de sprites por personagem. As mudanças são aplicadas na hora; se o personagem já estiver carregado, recarregue-o ou reinicie o jogo.",
		"Elige una variación de sprites por personaje. Los cambios se aplican al instante; si el personaje ya está cargado, recárgalo o reinicia el juego."),
	enable = pick("Enable sprite variations", "Ativar variações de sprites", "Activar variaciones de sprites"),
	auto_btn = pick("Auto (one valid package per character)", "Automático (um pacote válido por personagem)", "Automático (un paquete válido por personaje)"),
	none_btn = pick("None (all vanilla)", "Nenhuma (todos originais)", "Ninguna (todos originales)"),
	refresh_btn = pick("Refresh packages", "Atualizar pacotes", "Actualizar paquetes"),
	enabled_status = pick("Active overrides: %d", "Overrides ativos: %d", "Overrides activos: %d"),
	disabled_status = pick("Disabled — managed overrides are removed.", "Desativado — os overrides gerenciados são removidos.", "Desactivado — se eliminan los overrides gestionados."),
	scanning = pick("Scanning packages...", "Procurando pacotes...", "Buscando paquetes..."),
	rescanned = pick("Package list refreshed.", "Lista de pacotes atualizada.", "Lista de paquetes actualizada."),
	request_failed = pick("Could not signal the native add-on.", "Não foi possível avisar o add-on nativo.", "No se pudo avisar al add-on nativo."),
	cannot_select = pick("This variation folder name contains a separator and has no manifest id to select it by.", "O nome da pasta desta variação contém um separador e não há id no manifesto para selecioná-la.", "El nombre de la carpeta de esta variación contiene un separador y no hay id en el manifiesto para seleccionarla."),
	no_catalog = pick("Catalog not available yet. Make sure Uni2ModSpritesAddon.dll is loaded, then press Refresh packages.", "Catálogo ainda não disponível. Verifique se Uni2ModSpritesAddon.dll está carregado e clique em Atualizar pacotes.", "Catálogo aún no disponible. Comprueba que Uni2ModSpritesAddon.dll esté cargado y pulsa Actualizar paquetes."),
	no_packages = pick("No variation packages found under UNI2-IM/Palettes/<Character>/<Variation>/.", "Nenhum pacote de variação encontrado em UNI2-IM/Palettes/<Personagem>/<Variação>/.", "No se encontraron paquetes de variación en UNI2-IM/Palettes/<Personaje>/<Variación>/."),
	use_btn = pick("Use", "Usar", "Usar"),
	none_char = pick("Use none (vanilla)", "Usar nenhuma (original)", "Usar ninguna (original)"),
	in_use = pick("In use", "Em uso", "En uso"),
	invalid = pick("Invalid package", "Pacote inválido", "Paquete inválido"),
	applied = pick("Selected: ", "Selecionado: ", "Seleccionado: "),
	cleared_char = pick("Stock sprites for ", "Sprites originais para ", "Sprites originales para "),
	auto_selected = pick("Automatic mode selected.", "Modo automático selecionado.", "Modo automático seleccionado."),
	none_selected = pick("No variation selected.", "Nenhuma variação selecionada.", "Ninguna variación seleccionada."),
	active_tag = pick("active", "ativo", "activo"),
	manifest_format = pick("manifest format %d", "manifesto formato %d", "manifiesto formato %d"),
	diagnostics_btn = pick("Diagnostics", "Diagnósticos", "Diagnósticos"),
	diagnostics_requested = pick(
		"Diagnostics export requested; files appear under diagnostics/.",
		"Exportação de diagnósticos solicitada; os arquivos aparecem em diagnostics/.",
		"Exportación de diagnósticos solicitada; los archivos aparecen en diagnostics/."),
	cannot_diagnose = pick(
		"This variation name cannot be used for a diagnostics request.",
		"O nome desta variação não pode ser usado em uma solicitação de diagnósticos.",
		"El nombre de esta variación no se puede usar en una solicitud de diagnósticos."),
}

local ui = {
	catalog = nil,
	catalog_error = "",
	active = {},
	enabled = true,
	selector = "",
	status = "",
	last_sync = -100000,
	refresh_after = -1,
	catalog_retry = 0,
	loaded = false,
}

local function trim(text)
	return (tostring(text or ""):gsub("^%s+", ""):gsub("%s+$", ""))
end

local function read_text(path)
	local ok, data = pcall(uni2.fs.read, path)
	if ok and type(data) == "string" then
		return data
	end
	return nil
end

local function decode_file(path)
	local text = read_text(path)
	if not text then
		return nil
	end
	local ok, doc = pcall(uni2.http.json_decode, text)
	if not ok or type(doc) ~= "table" then
		return nil
	end
	return doc
end

local function load_catalog()
	ui.catalog_error = ""
	local doc = decode_file(CATALOG_PATH)
	if not doc or type(doc.characters) ~= "table" then
		ui.catalog = nil
		ui.catalog_error = T.no_catalog
		return
	end
	local characters = {}
	for _, rawCharacter in ipairs(doc.characters) do
		if type(rawCharacter) == "table" then
			local character = {
				character = tostring(rawCharacter.character or ""),
				characterId = tostring(rawCharacter.characterId or ""),
				variations = {},
			}
			if type(rawCharacter.variations) == "table" then
				for _, rawVariation in ipairs(rawCharacter.variations) do
					if type(rawVariation) == "table" then
						table.insert(character.variations, {
							folder = tostring(rawVariation.folder or ""),
							id = tostring(rawVariation.id or ""),
							name = tostring(rawVariation.name or rawVariation.folder or ""),
							label = tostring(rawVariation.label or ""),
							manifestFormat = tonumber(rawVariation.manifestFormat) or 0,
							valid = rawVariation.valid == true,
							problem = tostring(rawVariation.problem or ""),
						})
					end
				end
			end
			if #character.variations > 0 then
				table.insert(characters, character)
			end
		end
	end
	table.sort(characters, function(a, b)
		return a.character:lower() < b.character:lower()
	end)
	for _, character in ipairs(characters) do
		table.sort(character.variations, function(a, b)
			if a.valid ~= b.valid then
				return a.valid
			end
			return a.name:lower() < b.name:lower()
		end)
	end
	ui.catalog = { characters = characters }
end

local function load_active()
	ui.active = {}
	local doc = decode_file(STATE_PATH)
	if not doc or type(doc.files) ~= "table" then
		return
	end
	for _, entry in ipairs(doc.files) do
		if type(entry) == "table" and type(entry.variant) == "string" and entry.variant ~= "" then
			ui.active[entry.variant] = true
		end
	end
end

local function parse_enabled(raw)
	local value = trim(raw):lower()
	return not (value == "0" or value == "false" or value == "off" or value == "no")
end

local function sync_state(now, force)
	if not force and now - ui.last_sync < 250 then
		return
	end
	ui.last_sync = now
	if not ui.loaded then
		ui.loaded = true
		load_catalog()
		load_active()
	end
	-- The native DLL writes catalog.json during initialization; if the first
	-- draw races with it, keep retrying periodically instead of staying empty
	-- until the user presses Refresh packages.
	if ui.catalog == nil and now >= ui.catalog_retry then
		load_catalog()
		ui.catalog_retry = now + 2000
	end
	local enabledRaw = uni2.config.get_string(SECTION, "Enabled", "true")
	ui.enabled = parse_enabled(enabledRaw)
	ui.selector = trim(uni2.config.get_string(SECTION, "Variation", ""))
	load_active()
	if ui.refresh_after >= 0 and now >= ui.refresh_after then
		ui.refresh_after = -1
		load_catalog()
		ui.status = T.rescanned
	end
end

local function write_request(path, content)
	local ok, written = pcall(uni2.fs.write, path, content or "1")
	return ok and written ~= false and written ~= nil
end

local function set_variation(selector, message)
	ui.selector = selector
	uni2.config.set_string(SECTION, "Variation", selector)
	if write_request(APPLY_REQUEST) then
		ui.status = message
	else
		ui.status = T.request_failed
	end
	ui.last_sync = -100000
end

local function active_for_character(character)
	local found = {}
	for label in pairs(ui.active) do
		if label:sub(1, #character + 1) == character .. "/" then
			table.insert(found, label)
		end
	end
	table.sort(found)
	return found
end

-- Selectors are separated by |, comma or semicolon in the settings file, so a
-- variation folder containing one of those characters is addressed by the
-- manifest slug (CharacterFolder/manifestId) instead of its folder label.
local function selector_for(character, variation)
	if not variation.label:find("[,;|]") then
		return variation.label
	end
	if variation.id ~= "" then
		return character .. "/" .. variation.id
	end
	return nil
end

local function find_variation(label)
	if not ui.catalog then
		return nil, nil
	end
	for _, character in ipairs(ui.catalog.characters) do
		for _, variation in ipairs(character.variations) do
			if variation.valid and variation.label == label then
				return character, variation
			end
		end
	end
	return nil, nil
end

local function selector_tokens(excludeCharacter)
	local tokens = {}
	local seen = {}
	for label in pairs(ui.active) do
		local character, variation = find_variation(label)
		if character and character.character ~= excludeCharacter then
			local token = selector_for(character.character, variation)
			if token and not seen[token] then
				seen[token] = true
				table.insert(tokens, token)
			end
		end
	end
	table.sort(tokens)
	return tokens
end

local function select_variation(character, variation)
	local token = selector_for(character.character, variation)
	if not token then
		ui.status = T.cannot_select
		return
	end
	local tokens = selector_tokens(character.character)
	table.insert(tokens, token)
	table.sort(tokens)
	set_variation(table.concat(tokens, "|"), T.applied .. variation.label)
end

local function clear_character(character)
	local tokens = selector_tokens(character)
	local selector = #tokens > 0 and table.concat(tokens, "|") or "none"
	set_variation(selector, T.cleared_char .. character)
end

local function request_diagnostics(characterName, variation)
	local selector = nil
	if variation.id ~= "" and not variation.id:find("[|]") then
		selector = characterName .. "/" .. variation.id
	elseif variation.label ~= "" and not variation.label:find("[|]") then
		selector = variation.label
	end
	if not selector then
		ui.status = T.cannot_diagnose
		return
	end
	if write_request(DIAGNOSTICS_REQUEST, selector .. "|" .. lang) then
		ui.status = T.diagnostics_requested
	else
		ui.status = T.request_failed
	end
end

local function active_count()
	local count = 0
	for _ in pairs(ui.active) do
		count = count + 1
	end
	return count
end

local function draw_variation(character, variation, characterIndex, variationIndex)
	local active = ui.active[variation.label] == true
	local title = "  " .. variation.name
	if variation.id ~= "" and variation.id ~= variation.name then
		title = title .. " (" .. variation.id .. ")"
	end
	if active then
		uni2.ui.text_good("* " .. title:sub(3) .. "  [" .. T.active_tag .. "]")
	else
		uni2.ui.text(title)
	end
	local detail = "    " .. variation.label
	if variation.manifestFormat > 0 then
		detail = detail .. " · " .. string.format(T.manifest_format, variation.manifestFormat)
	end
	uni2.ui.text_muted(detail)
	if not variation.valid then
		uni2.ui.text_warn("    " .. T.invalid .. ": " .. variation.problem)
		return
	end
	if active then
		uni2.ui.text_good("    " .. T.in_use)
	else
		-- ImGui treats "##" as a label/ID separator, so never embed folder labels
		-- in widget IDs; positional IDs stay unique even for exotic names.
		local button_label = string.format("%s##use_%d_%d", T.use_btn, characterIndex, variationIndex)
		if uni2.ui.button(button_label, uni2.ui.scaled(120), 0) then
			select_variation(character, variation)
		end
	end
	local diagnostics_label = string.format("%s##diag_%d_%d", T.diagnostics_btn, characterIndex, variationIndex)
	if uni2.ui.small_button(diagnostics_label) then
		request_diagnostics(character, variation)
	end
end

local function draw_menu()
	local now = uni2.time()
	sync_state(now, false)

	uni2.ui.text_wrapped(T.intro)

	local changed, value = uni2.ui.checkbox(T.enable, ui.enabled)
	if changed then
		ui.enabled = value
		uni2.config.set_string(SECTION, "Enabled", value and "true" or "false")
		if write_request(APPLY_REQUEST) then
			ui.status = ""
		else
			ui.status = T.request_failed
		end
		ui.last_sync = -100000
	end

	if ui.enabled then
		uni2.ui.text_good(string.format(T.enabled_status, active_count()))
	else
		uni2.ui.text_muted(T.disabled_status)
	end

	if uni2.ui.button(T.auto_btn) then
		set_variation("", T.auto_selected)
	end
	uni2.ui.same_line()
	if uni2.ui.button(T.none_btn) then
		set_variation("none", T.none_selected)
	end
	uni2.ui.same_line()
	if uni2.ui.button(T.refresh_btn) then
		if write_request(RESCAN_REQUEST) then
			ui.refresh_after = now + 900
			ui.status = T.scanning
		else
			ui.status = T.request_failed
		end
	end

	if ui.status ~= "" then
		uni2.ui.text_muted(ui.status)
	end
	if ui.catalog_error ~= "" then
		uni2.ui.text_warn(ui.catalog_error)
		return
	end
	if not ui.catalog or #ui.catalog.characters == 0 then
		uni2.ui.text_warn(T.no_packages)
		return
	end

	for characterIndex, character in ipairs(ui.catalog.characters) do
		uni2.ui.separator()
		local heading = character.character
		if character.characterId ~= "" then
			heading = heading .. " (" .. character.characterId .. ")"
		end
		uni2.ui.text(heading)
		if #active_for_character(character.character) > 0 then
			local button_label = string.format("%s##none_%d", T.none_char, characterIndex)
			if uni2.ui.small_button(button_label) then
				clear_character(character.character)
			end
		end
		for variationIndex, variation in ipairs(character.variations) do
			draw_variation(character.character, variation, characterIndex, variationIndex)
		end
	end
end

uni2.ui.register_window("uni2_modsprites_variations", T.title, {
	summary = T.summary,
	width = 460,
	height = 560,
	min_width = 360,
	min_height = 280,
	open = false,
}, draw_menu)
