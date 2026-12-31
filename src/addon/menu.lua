-- Uni2-ModSprites-Addon status/diagnostics menu (UNI2-IM Lua UI companion).
--
-- The native DLL scans UNI2-IM/Packs/ModSprites/<Character>/<Variation>/,
-- generates selectable palettes under UNI2-IM/Palettes/<Character>/, and
-- swaps the matching battle sprite archive in memory only while the local
-- side wears that generated palette in battle (selection/lobby stay original).
-- This script only presents catalog.json (format 2), status.json and the
-- refresh/diagnostics controls. Variation selection happens in the game's own
-- palette menu by choosing the generated <Variation>.pal palette.

local SECTION = "Addon.uni2-modsprites-addon"
local ADDON_DIR = uni2.fs.addon_dir()
local CATALOG_PATH = ADDON_DIR .. "/catalog.json"
local STATUS_PATH = ADDON_DIR .. "/status.json"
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
	title = pick("Sprite Variations — Status", "Variações de Sprites — Status", "Variaciones de Sprites — Estado"),
	summary = pick(
		"Status and diagnostics for local sprite variations and generated palettes.",
		"Status e diagnósticos das variações de sprites locais e das paletas geradas.",
		"Estado y diagnósticos de las variaciones de sprites locales y las paletas generadas."),
	intro = pick(
		"Choose a generated palette in the game's palette menu to wear its sprite variation in battle only. Character select, lobby and stock palettes always keep the original sprites. This panel shows package status, active battle variations, generated palettes, collisions and bridge diagnostics.",
		"Escolha uma paleta gerada no menu de paletas do jogo para usar a variação de sprites somente em batalha. Seleção de personagem, lobby e paletas stock sempre mantêm os sprites originais. Este painel mostra o status dos pacotes, variações ativas em batalha, paletas geradas, colisões e diagnósticos da ponte.",
		"Elige una paleta generada en el menú de paletas del juego para usar su variación de sprites solo en combate. La selección de personaje, el lobby y las paletas stock siempre conservan los sprites originales. Este panel muestra el estado de los paquetes, variaciones activas en combate, paletas generadas, colisiones y diagnósticos del puente."),
	enable = pick("Enable local sprite variations", "Ativar variações de sprites locais", "Activar variaciones de sprites locales"),
	enabled_status = pick("Active battle variations: %d", "Variações ativas em batalha: %d", "Variaciones activas en combate: %d"),
	disabled_status = pick(
		"Disabled — generated palettes are removed and legacy managed Mods overrides are cleaned up.",
		"Desativado — as paletas geradas são removidas e overrides legados gerenciados em Mods são limpos.",
		"Desactivado — se eliminan las paletas generadas y se limpian los overrides gestionados heredados en Mods."),
	refresh_btn = pick("Refresh packages", "Atualizar pacotes", "Actualizar paquetes"),
	scanning = pick("Scanning packages...", "Procurando pacotes...", "Buscando paquetes..."),
	rescanned = pick("Package list refreshed.", "Lista de pacotes atualizada.", "Lista de paquetes actualizada."),
	request_failed = pick("Could not signal the native add-on.", "Não foi possível avisar o add-on nativo.", "No se pudo avisar al add-on nativo."),
	no_catalog = pick(
		"Catalog not available yet. Make sure Uni2ModSpritesAddon.dll is loaded, then press Refresh packages.",
		"Catálogo ainda não disponível. Verifique se Uni2ModSpritesAddon.dll está carregado e clique em Atualizar pacotes.",
		"Catálogo aún no disponible. Comprueba que Uni2ModSpritesAddon.dll esté cargado y pulsa Actualizar paquetes."),
	old_catalog = pick(
		"Catalog format is outdated. Update Uni2ModSpritesAddon.dll and press Refresh packages.",
		"O formato do catálogo está desatualizado. Atualize o Uni2ModSpritesAddon.dll e clique em Atualizar pacotes.",
		"El formato del catálogo está desactualizado. Actualiza Uni2ModSpritesAddon.dll y pulsa Actualizar paquetes."),
	no_packages = pick(
		"No variation packages found under UNI2-IM/Packs/ModSprites/<Character>/<Variation>/.",
		"Nenhum pacote de variação encontrado em UNI2-IM/Packs/ModSprites/<Personagem>/<Variação>/.",
		"No se encontraron paquetes de variación en UNI2-IM/Packs/ModSprites/<Personaje>/<Variación>/."),
	invalid = pick("Invalid package", "Pacote inválido", "Paquete inválido"),
	active_tag = pick("active", "ativo", "activo"),
	manifest_format = pick("manifest format %d", "manifesto formato %d", "manifiesto formato %d"),
	palette_source = pick("palette source: %s", "origem da paleta: %s", "origen de la paleta: %s"),
	palette_generated = pick(
		"Generated selectable palette: %s",
		"Paleta selecionável gerada: %s",
		"Paleta seleccionable generada: %s"),
	palette_ready = pick(
		"Generated palette ready: %s",
		"Paleta gerada pronta: %s",
		"Paleta generada lista: %s"),
	palette_blocked = pick("Palette blocked: %s", "Paleta bloqueada: %s", "Paleta bloqueada: %s"),
	palette_missing = pick(
		"No selectable palette is ready for this variation.",
		"Nenhuma paleta selecionável está pronta para esta variação.",
		"Ninguna paleta seleccionable está lista para esta variación."),
	select_hint = pick(
		"Select this palette in the in-game palette menu to activate the variation.",
		"Selecione esta paleta no menu de paletas do jogo para ativar a variação.",
		"Selecciona esta paleta en el menú de paletas del juego para activar la variación."),
	active_note = pick(
		"Active battle variation: the package sprite is swapped in memory during battle while this generated palette is worn; selection and lobby stay original.",
		"Variação ativa em batalha: o sprite do pacote é trocado em memória durante a batalha enquanto esta paleta gerada estiver equipada; seleção e lobby permanecem originais.",
		"Variación activa en combate: el sprite del paquete se intercambia en memoria durante el combate mientras se lleva esta paleta generada; selección y lobby siguen originales."),
	diagnostics_btn = pick("Diagnostics", "Diagnósticos", "Diagnósticos"),
	diagnostics_requested = pick(
		"Diagnostics export requested; files appear under diagnostics/.",
		"Exportação de diagnósticos solicitada; os arquivos aparecem em diagnostics/.",
		"Exportación de diagnósticos solicitada; los archivos aparecen en diagnostics/."),
	cannot_diagnose = pick(
		"This variation name cannot be used for a diagnostics request.",
		"O nome desta variação não pode ser usado em uma solicitação de diagnósticos.",
		"El nombre de esta variación no se puede usar en una solicitud de diagnósticos."),
	status_summary = pick(
		"Generated palettes: %d · Active variations: %d · Blocked: %d",
		"Paletas geradas: %d · Variações ativas: %d · Bloqueadas: %d",
		"Paletas generadas: %d · Variaciones activas: %d · Bloqueadas: %d"),
	hooks_title = pick("Bridge hooks", "Hooks da ponte", "Hooks del puente"),
	hooks_line = pick(
		"apply=%s · remember=%s · forget=%s · slotRemember=%s · buildLocal=%s · publish=%s · battleOwner=%s",
		"apply=%s · remember=%s · forget=%s · slotRemember=%s · buildLocal=%s · publish=%s · battleOwner=%s",
		"apply=%s · remember=%s · forget=%s · slotRemember=%s · buildLocal=%s · publish=%s · battleOwner=%s"),
	hooks_calls = pick(
		"apply %d · remember %d · forget %d · slotRemember %d · suppressed packets %d · suppressed lobby %d · battle calls %d · swapped %d",
		"apply %d · remember %d · forget %d · slotRemember %d · pacotes suprimidos %d · lobby suprimido %d · chamadas de batalha %d · trocadas %d",
		"apply %d · remember %d · forget %d · slotRemember %d · paquetes suprimidos %d · lobby suprimido %d · llamadas de combate %d · intercambiadas %d"),
	battle_title = pick("Battle notation", "Batalha", "Combate"),
	battle_line = pick(
		"%d active battle variant(s); battle hook calls %d, swapped %d, unmatched %d",
		"%d variação(ões) ativa(s) em batalha; chamadas do hook de batalha %d, trocadas %d, sem correspondência %d",
		"%d variación(es) activa(s) en combate; llamadas del hook de combate %d, intercambiadas %d, sin coincidencia %d"),
	battle_variant = pick(
		"%s: preloaded=%s shadow=%s%s",
		"%s: pré-carregada=%s sombra=%s%s",
		"%s: precargada=%s sombra=%s%s"),
	hooks_warning = pick(
		"One or more hooks are unavailable; selection falls back to state/INI polling and online suppression may be incomplete.",
		"Um ou mais hooks estão indisponíveis; a seleção usa fallback por estado/INI e a supressão online pode ficar incompleta.",
		"Uno o más hooks no están disponibles; la selección usa respaldo por estado/INI y la supresión online puede quedar incompleta."),
	no_status = pick("status.json not available yet.", "status.json ainda não disponível.", "status.json aún no disponible."),
	selection_title = pick("Current local palette selection", "Seleção local de paletas atual", "Selección local de paletas actual"),
	selection_empty = pick("(no local palette selection detected)", "(nenhuma seleção local de paleta detectada)", "(ninguna selección local de paleta detectada)"),
	original_palette = pick("(original/game palette)", "(paleta original do jogo)", "(paleta original del juego)"),
	report_title = pick("Last apply report", "Último relatório de aplicação", "Último informe de aplicación"),
	report_line = pick(
		"installed %d · current %d · removed %d · skipped %d",
		"instalados %d · atuais %d · removidos %d · ignorados %d",
		"instalados %d · actuales %d · eliminados %d · ignorados %d"),
	collisions_title = pick("Palette collisions / blocked", "Colisões / bloqueios de paleta", "Colisiones / bloqueos de paleta"),
	error_prefix = pick("Error: %s", "Erro: %s", "Error: %s"),
}

local ui = {
	catalog = nil,
	catalog_error = "",
	status = nil,
	status_error = "",
	enabled = true,
	message = "",
	last_sync = -100000,
	refresh_after = -1,
	catalog_retry = 0,
	loaded = false,
}

local function trim(text)
	return (tostring(text or ""):gsub("^%s+", ""):gsub("%s+$", ""))
end

local function as_bool(value)
	return value == true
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
	if tonumber(doc.format) ~= 2 then
		ui.catalog = nil
		ui.catalog_error = T.old_catalog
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
							target = tostring(rawVariation.target or ""),
							palette = as_bool(rawVariation.palette),
							paletteTarget = tostring(rawVariation.paletteTarget or ""),
							paletteFile = tostring(rawVariation.paletteFile or ""),
							paletteSource = tostring(rawVariation.paletteSource or ""),
							paletteReady = as_bool(rawVariation.paletteReady),
							paletteGenerated = as_bool(rawVariation.paletteGenerated),
							paletteBlocked = as_bool(rawVariation.paletteBlocked),
							paletteProblem = tostring(rawVariation.paletteProblem or ""),
							active = as_bool(rawVariation.active),
							manifestFormat = tonumber(rawVariation.manifestFormat) or 0,
							valid = as_bool(rawVariation.valid),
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
	ui.catalog = { format = 2, characters = characters }
end

local function load_status()
	ui.status_error = ""
	local doc = decode_file(STATUS_PATH)
	if not doc or type(doc.hooks) ~= "table" then
		ui.status = nil
		ui.status_error = T.no_status
		return
	end
	local hooks = doc.hooks
	local parsedHooks = {}
	for _, name in ipairs({ "apply", "remember", "forget", "slotRemember", "buildLocal", "publish", "battleOwner" }) do
		parsedHooks[name] = tostring(hooks[name] or "unknown")
	end
	local selection = {}
	if type(doc.selection) == "table" then
		for _, raw in ipairs(doc.selection) do
			if type(raw) == "table" then
				table.insert(selection, {
					character = tostring(raw.character or raw.characterId or "?"),
					palette = tostring(raw.palette or ""),
				})
			end
		end
	end
	local collisions = {}
	if type(doc.paletteCollisions) == "table" then
		for _, item in ipairs(doc.paletteCollisions) do
			table.insert(collisions, tostring(item))
		end
	end
	local report = type(doc.report) == "table" and doc.report or {}
	ui.status = {
		ok = doc.ok ~= false,
		error = tostring(doc.error or ""),
		catalogOk = doc.catalogOk ~= false,
		hooks = parsedHooks,
		applyCalls = tonumber(hooks.applyCalls) or 0,
		rememberCalls = tonumber(hooks.rememberCalls) or 0,
		forgetCalls = tonumber(hooks.forgetCalls) or 0,
		slotRememberCalls = tonumber(hooks.slotRememberCalls) or 0,
		suppressedPackets = tonumber(hooks.suppressedPackets) or 0,
		suppressedLobbyPublishes = tonumber(hooks.suppressedLobbyPublishes) or 0,
		battleHook = parsedHooks.battleOwner or "unknown",
		battleCalls = tonumber(type(doc.battle) == "table" and doc.battle.calls) or 0,
		battleSwapped = tonumber(type(doc.battle) == "table" and doc.battle.swapped) or 0,
		battleUnmatched = tonumber(type(doc.battle) == "table" and doc.battle.unmatched) or 0,
		battleVariants = type(doc.battle) == "table" and type(doc.battle.variants) == "table" and doc.battle.variants or {},
		selection = selection,
		collisions = collisions,
		installed = tonumber(report.installed) or 0,
		alreadyCurrent = tonumber(report.alreadyCurrent) or 0,
		removed = tonumber(report.removed) or 0,
		skipped = tonumber(report.skipped) or 0,
	}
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
		load_status()
	end
	-- The native DLL writes catalog.json/status.json during initialization; if
	-- the first draw races with it, keep retrying periodically instead of
	-- staying empty until the user presses Refresh packages.
	if ui.catalog == nil and now >= ui.catalog_retry then
		load_catalog()
		ui.catalog_retry = now + 2000
	end
	ui.enabled = parse_enabled(uni2.config.get_string(SECTION, "Enabled", "true"))
	if ui.refresh_after >= 0 and now >= ui.refresh_after then
		ui.refresh_after = -1
		load_catalog()
		load_status()
		ui.message = T.rescanned
	end
	load_status()
end

local function write_request(path, content)
	local ok, written = pcall(uni2.fs.write, path, content or "1")
	return ok and written ~= false and written ~= nil
end

local function request_diagnostics(characterName, variation)
	local selector = nil
	if variation.id ~= "" and not variation.id:find("[|]") then
		selector = characterName .. "/" .. variation.id
	elseif variation.label ~= "" and not variation.label:find("[|]") then
		selector = variation.label
	end
	if not selector then
		ui.message = T.cannot_diagnose
		return
	end
	if write_request(DIAGNOSTICS_REQUEST, selector .. "|" .. lang) then
		ui.message = T.diagnostics_requested
	else
		ui.message = T.request_failed
	end
end

local function catalog_totals()
	local active = 0
	local blocked = 0
	local ready = 0
	if not ui.catalog then
		return active, ready, blocked
	end
	for _, character in ipairs(ui.catalog.characters) do
		for _, variation in ipairs(character.variations) do
			if variation.valid then
				if variation.active then
					active = active + 1
				end
				if variation.paletteReady then
					ready = ready + 1
				end
				if variation.paletteBlocked then
					blocked = blocked + 1
				end
			end
		end
	end
	return active, ready, blocked
end

local function draw_status_panel()
	if ui.status then
		uni2.ui.separator()
		uni2.ui.text(T.hooks_title)
		local h = ui.status.hooks
		uni2.ui.text_muted(string.format(T.hooks_line, h.apply, h.remember, h.forget, h.slotRemember,
			h.buildLocal, h.publish, h.battleOwner))
		uni2.ui.text_muted(string.format(T.hooks_calls, ui.status.applyCalls, ui.status.rememberCalls,
			ui.status.forgetCalls, ui.status.slotRememberCalls, ui.status.suppressedPackets,
			ui.status.suppressedLobbyPublishes, ui.status.battleCalls, ui.status.battleSwapped))
		local allOk = h.apply == "ok" and h.remember == "ok" and h.forget == "ok" and h.slotRemember == "ok" and
			h.buildLocal == "ok" and h.publish == "ok" and h.battleOwner == "ok"
		if not allOk then
			uni2.ui.text_warn(T.hooks_warning)
		end
		if not ui.status.ok and ui.status.error ~= "" then
			uni2.ui.text_warn(string.format(T.error_prefix, ui.status.error))
		end

		uni2.ui.text(T.selection_title)
		if #ui.status.selection == 0 then
			uni2.ui.text_muted("  " .. T.selection_empty)
		else
			for _, item in ipairs(ui.status.selection) do
				local palette = item.palette ~= "" and item.palette or T.original_palette
				uni2.ui.text("  " .. item.character .. ": " .. palette)
			end
		end

		uni2.ui.text(T.report_title)
		uni2.ui.text_muted(string.format(T.report_line, ui.status.installed, ui.status.alreadyCurrent,
			ui.status.removed, ui.status.skipped))

		if #ui.status.battleVariants > 0 or ui.status.battleCalls > 0 then
			uni2.ui.text(T.battle_title)
			uni2.ui.text_muted(string.format(T.battle_line, #ui.status.battleVariants,
				ui.status.battleCalls, ui.status.battleSwapped, ui.status.battleUnmatched))
			for _, variant in ipairs(ui.status.battleVariants) do
				local label = tostring(variant.label or "?")
				local err = tostring(variant.error or "")
				local suffix = err ~= "" and (" — " .. err) or ""
				local line = string.format(T.battle_variant, label,
					variant.preloaded and "yes" or "no", variant.shadowOwner and "yes" or "no", suffix)
				if err ~= "" then
					uni2.ui.text_warn("  " .. line)
				else
					uni2.ui.text_muted("  " .. line)
				end
			end
		end

		if #ui.status.collisions > 0 then
			uni2.ui.text_warn(T.collisions_title)
			for _, collision in ipairs(ui.status.collisions) do
				uni2.ui.text_warn("  " .. collision)
			end
		end
	else
		uni2.ui.text_muted(ui.status_error)
	end
end

local function draw_variation(character, variation, characterIndex, variationIndex)
	local title = "  " .. variation.name
	if variation.id ~= "" and variation.id ~= variation.name then
		title = title .. " (" .. variation.id .. ")"
	end
	if variation.active then
		uni2.ui.text_good("* " .. title:sub(3) .. "  [" .. T.active_tag .. "]")
	else
		uni2.ui.text(title)
	end
	local detail = "    " .. variation.label
	if variation.manifestFormat > 0 then
		detail = detail .. " · " .. string.format(T.manifest_format, variation.manifestFormat)
	end
	if variation.paletteSource ~= "" then
		detail = detail .. " · " .. string.format(T.palette_source, variation.paletteSource)
	end
	uni2.ui.text_muted(detail)

	if not variation.valid then
		uni2.ui.text_warn("    " .. T.invalid .. ": " .. variation.problem)
		return
	end

	if variation.paletteBlocked then
		uni2.ui.text_warn("    " .. string.format(T.palette_blocked, variation.paletteProblem))
	elseif variation.paletteGenerated and variation.paletteTarget ~= "" then
		uni2.ui.text_good("    " .. string.format(T.palette_generated, variation.paletteTarget))
	elseif variation.paletteReady and variation.paletteTarget ~= "" then
		uni2.ui.text("    " .. string.format(T.palette_ready, variation.paletteTarget))
	else
		uni2.ui.text_muted("    " .. T.palette_missing)
	end

	if variation.active then
		uni2.ui.text_good("    " .. T.active_note)
	else
		uni2.ui.text_muted("    " .. T.select_hint)
	end

	-- ImGui treats "##" as a label/ID separator, so never embed folder labels
	-- in widget IDs; positional IDs stay unique even for exotic names.
	local diagnostics_label = string.format("%s##diag_%d_%d", T.diagnostics_btn, characterIndex, variationIndex)
	if uni2.ui.small_button(diagnostics_label) then
		request_diagnostics(character.character, variation)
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
			ui.message = ""
		else
			ui.message = T.request_failed
		end
		ui.last_sync = -100000
	end

	local active, ready, blocked = catalog_totals()
	if ui.enabled then
		uni2.ui.text_good(string.format(T.enabled_status, active))
		uni2.ui.text_muted(string.format(T.status_summary, ready, active, blocked))
	else
		uni2.ui.text_muted(T.disabled_status)
	end

	if uni2.ui.button(T.refresh_btn) then
		if write_request(RESCAN_REQUEST) then
			ui.refresh_after = now + 900
			ui.message = T.scanning
		else
			ui.message = T.request_failed
		end
	end

	if ui.message ~= "" then
		uni2.ui.text_muted(ui.message)
	end

	draw_status_panel()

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
		for variationIndex, variation in ipairs(character.variations) do
			draw_variation(character, variation, characterIndex, variationIndex)
		end
	end
end

uni2.ui.register_window("uni2_modsprites_status", T.title, {
	summary = T.summary,
	width = 480,
	height = 600,
	min_width = 380,
	min_height = 300,
	open = false,
}, draw_menu)
