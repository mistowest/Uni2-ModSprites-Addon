#include "sprite/EditorModel.h"

#include "sprite/Common.h"
#include "sprite/Fs.h"
#include "sprite/Image.h"
#include "sprite/Reconstructor.h"
#include "sprite/Version.h"
#include "sprite/UiText.h"

#include <gtk/gtk.h>
#include <gdk-pixbuf/gdk-pixbuf.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

using namespace uni2;

// G_CONNECT_DEFAULT was added in GLib 2.74; keep building on older GLib (Ubuntu 22.04 has 2.72).
constexpr GConnectFlags kConnectDefault = static_cast<GConnectFlags>(0);

std::string entryText(GtkWidget* entry)
{
	const gchar* const text = gtk_entry_get_text(GTK_ENTRY(entry));
	return text != nullptr ? std::string(text) : std::string();
}

std::string trim(std::string text)
{
	while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r' || text.back() == '\n'))
		text.pop_back();
	size_t start = 0;
	while (start < text.size() && (text[start] == ' ' || text[start] == '\t' || text[start] == '\r' || text[start] == '\n'))
		++start;
	return text.substr(start);
}

const char* colorName(BackgroundStyle style)
{
	switch (style)
	{
	case BackgroundStyle::Checker: return ui("Checker");
	case BackgroundStyle::Transparent: return ui("Transparent");
	case BackgroundStyle::Dark: return ui("Dark");
	case BackgroundStyle::Light: return ui("Light");
	}
	return ui("Checker");
}

std::string lowercaseAscii(std::string value)
{
	for (char& ch : value)
		if (ch >= 'A' && ch <= 'Z')
			ch = static_cast<char>(ch - 'A' + 'a');
	return value;
}

bool isAdwaitaTheme(const char* value)
{
	if (value == nullptr)
		return false;
	return std::strcmp(value, "Adwaita") == 0 || std::strncmp(value, "Adwaita:", 8) == 0;
}

bool currentThemeIsDark()
{
	GtkWidget* const probe = gtk_label_new("");
	GtkStyleContext* const context = gtk_widget_get_style_context(probe);
	GdkRGBA background = { 0.0, 0.0, 0.0, 1.0 };
	const gboolean hasColor = gtk_style_context_lookup_color(context, "theme_bg_color", &background);
	g_object_ref_sink(probe);
	g_object_unref(probe);
	if (!hasColor)
		return false;
	const double luminance =
		0.2126 * background.red + 0.7152 * background.green + 0.0722 * background.blue;
	return luminance < 0.5;
}

GdkPixbuf* pixbufFromRgba(const RgbaImage& image)
{
	if (image.empty())
		return nullptr;
	GdkPixbuf* const pixbuf = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, image.width, image.height);
	if (pixbuf == nullptr)
		return nullptr;
	const int stride = gdk_pixbuf_get_rowstride(pixbuf);
	guchar* const dst = gdk_pixbuf_get_pixels(pixbuf);
	const size_t rowBytes = static_cast<size_t>(image.width) * 4;
	for (int y = 0; y < image.height; ++y)
		std::memcpy(dst + static_cast<size_t>(y) * static_cast<size_t>(stride),
			image.pixels.data() + static_cast<size_t>(y) * rowBytes, rowBytes);
	return pixbuf;
}

struct GtkEditor
{
	EditorModel model;

	GtkWidget* window = nullptr;
	GtkWidget* tree = nullptr;
	GtkListStore* store = nullptr;
	GtkTreeViewColumn* listColumn = nullptr;
	GtkWidget* searchEntry = nullptr;
	GtkWidget* onlyModifiedCheck = nullptr;
	GtkWidget* canvas = nullptr;
	GtkWidget* paletteArea = nullptr;
	GtkWidget* detailsLabel = nullptr;
	GtkWidget* statusLabel = nullptr;
	GtkWidget* zoomLabel = nullptr;
	GtkWidget* brushLabel = nullptr;
	GtkWidget* compareCheck = nullptr;
	GtkWidget* backgroundCombo = nullptr;
	GtkWidget* darkModeItem = nullptr;
	GtkWidget* externalHint = nullptr;

	bool syncing = false;
	bool syncingTheme = false;
	bool darkMode = false;
	bool compare = false;
	bool dragging = false;
	int dragX = 0;
	int dragY = 0;
	std::string externalPath;
	std::vector<uint8_t> lastDrawBuffer;

	// ------------------------------------------------------------------ info
	void setStatus(const std::string& text)
	{
		if (statusLabel != nullptr)
			gtk_label_set_text(GTK_LABEL(statusLabel), text.c_str());
	}

	void setDarkMode(bool dark)
	{
		GtkSettings* const settings = gtk_settings_get_default();
		if (settings != nullptr)
		{
			// Adwaita ships both variants inside GTK, so switching at runtime
			// works for source builds and the AppImage alike.
			g_object_set(settings, "gtk-theme-name", "Adwaita", nullptr);
			g_object_set(settings, "gtk-application-prefer-dark-theme", dark ? TRUE : FALSE, nullptr);
		}
		darkMode = dark;
		if (darkModeItem != nullptr && !syncingTheme)
		{
			syncingTheme = true;
			gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(darkModeItem), dark ? TRUE : FALSE);
			syncingTheme = false;
		}
		setStatus(dark ? ui("Dark mode enabled.") : ui("Dark mode disabled."));
	}

	void showError(const std::string& title, const std::string& message)
	{
		GtkWidget* const dialog = gtk_message_dialog_new(GTK_WINDOW(window),
			GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR, GTK_BUTTONS_OK, "%s", title.c_str());
		gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog), "%s", message.c_str());
		gtk_window_set_title(GTK_WINDOW(dialog), ui("Error"));
		gtk_dialog_run(GTK_DIALOG(dialog));
		gtk_widget_destroy(dialog);
	}

	void showInfo(const std::string& title, const std::string& message)
	{
		GtkWidget* const dialog = gtk_message_dialog_new(GTK_WINDOW(window),
			GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_OK, "%s", title.c_str());
		gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog), "%s", message.c_str());
		gtk_window_set_title(GTK_WINDOW(dialog), "Uni2-ModSprites-Addon");
		gtk_dialog_run(GTK_DIALOG(dialog));
		gtk_widget_destroy(dialog);
	}

	void updateTitle()
	{
		if (!model.isOpen())
		{
			gtk_window_set_title(GTK_WINDOW(window), "Uni2-ModSprites-Addon");
			return;
		}
		std::string title = ui("Uni2-ModSprites-Addon - ") + model.project().name;
		if (model.hasUnsavedChanges() || model.isSavedModified())
			title += " *";
		gtk_window_set_title(GTK_WINDOW(window), title.c_str());
	}

	// ------------------------------------------------------------ dialogs
	std::string chooseFolder(const char* title, const std::string& initial = std::string())
	{
		GtkWidget* const dialog = gtk_file_chooser_dialog_new(title, GTK_WINDOW(window),
			GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER, ui("_Cancel"), GTK_RESPONSE_CANCEL,
			ui("_Select"), GTK_RESPONSE_ACCEPT, nullptr);
		if (!initial.empty())
			gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(dialog), initial.c_str());
		std::string result;
		if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT)
		{
			gchar* const path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
			if (path != nullptr)
			{
				result = path;
				g_free(path);
			}
		}
		gtk_widget_destroy(dialog);
		return result;
	}

	std::string chooseFile(const char* title, const char* filterLabel = nullptr, const char* pattern = nullptr)
	{
		GtkWidget* const dialog = gtk_file_chooser_dialog_new(title, GTK_WINDOW(window),
			GTK_FILE_CHOOSER_ACTION_OPEN, ui("_Cancel"), GTK_RESPONSE_CANCEL,
			ui("_Open"), GTK_RESPONSE_ACCEPT, nullptr);
		if (filterLabel != nullptr && pattern != nullptr)
		{
			GtkFileFilter* const filter = gtk_file_filter_new();
			gtk_file_filter_set_name(filter, filterLabel);
			gtk_file_filter_add_pattern(filter, pattern);
			gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), filter);
			GtkFileFilter* const all = gtk_file_filter_new();
			gtk_file_filter_set_name(all, ui("All files"));
			gtk_file_filter_add_pattern(all, "*");
			gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), all);
		}
		std::string result;
		if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT)
		{
			gchar* const path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
			if (path != nullptr)
			{
				result = path;
				g_free(path);
			}
		}
		gtk_widget_destroy(dialog);
		return result;
	}

	// Returns false only when the user cancelled or a save failed.
	bool confirmDiscard()
	{
		if (!model.hasUnsavedChanges())
			return true;
		GtkWidget* const dialog = gtk_message_dialog_new(GTK_WINDOW(window),
			GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE,
			ui("The selected sprite has unsaved changes."));
		gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog),
			ui("Save before continuing? If you discard, the current painting will be lost."));
		gtk_dialog_add_buttons(GTK_DIALOG(dialog),
			ui("_Cancel"), GTK_RESPONSE_CANCEL,
			ui("_Discard"), GTK_RESPONSE_NO,
			ui("_Save"), GTK_RESPONSE_YES, nullptr);
		const int response = gtk_dialog_run(GTK_DIALOG(dialog));
		gtk_widget_destroy(dialog);
		if (response == GTK_RESPONSE_YES)
		{
			std::string error;
			if (!model.save(&error))
			{
				showError(ui("Could not save"), error);
				return false;
			}
			return true;
		}
		return response == GTK_RESPONSE_NO;
	}

	// ------------------------------------------------------------- palette
	void choosePalette()
	{
		if (!model.isOpen())
			return;
		const std::string path = chooseFile(ui("Choose palette (.pal) for the project"), ui("UNI2-IM palettes (*.pal)"), "*.pal");
		if (path.empty())
			return;
		std::string error;
		if (!model.applyPalette(path, &error))
		{
			showError(ui("Invalid palette"), error);
			return;
		}
		refreshList();
		refreshView();
		setStatus(ui("Palette applied to the project (preview recalculation; working PNGs use the new palette when saved)."));
	}

	void resetPalette()
	{
		if (!model.isOpen())
			return;
		std::string error;
		if (!model.resetPalette(&error))
		{
			showError(ui("Could not reset the palette"), error);
			return;
		}
		refreshList();
		refreshView();
		setStatus(ui("Project palette removed; using the stock/embedded palette."));
	}

	// -------------------------------------------------------------- project
	void newProject()
	{
		if (!confirmDiscard())
			return;

		GtkWidget* const dialog = gtk_dialog_new_with_buttons(ui("New sprite project"),
			GTK_WINDOW(window), GTK_DIALOG_MODAL,
			ui("_Cancel"), GTK_RESPONSE_CANCEL, ui("_Create project"), GTK_RESPONSE_OK, nullptr);
		gtk_window_set_default_size(GTK_WINDOW(dialog), 720, 400);
		GtkWidget* const area = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
		GtkWidget* const grid = gtk_grid_new();
		gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
		gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
		gtk_container_set_border_width(GTK_CONTAINER(grid), 12);
		gtk_box_pack_start(GTK_BOX(area), grid, TRUE, TRUE, 0);

		struct Row
		{
			const char* label;
			GtkWidget* entry;
			const char* title;
			const char* pattern;
			bool folder;
		};
		std::vector<Row> rows = {
			{ ui("Project name:"), nullptr, nullptr, nullptr, false },
			{ ui("Project folder:"), nullptr, ui("Choose project folder"), nullptr, true },
			{ ui(".cg file (required):"), nullptr, ui("Choose .cg file"), "*.cg", false },
			{ ui("Stock .pal file (optional):"), nullptr, ui("Choose stock .pal file"), "*.pal", false },
			{ ui(".pat file (optional):"), nullptr, ui("Choose .pat file"), "*.pat", false },
			{ ui(".ha6 file (optional):"), nullptr, ui("Choose .ha6 file"), "*.ha6", false },
			{ ui("csel template .cg (optional):"), nullptr, ui("Choose csel template .cg"), "*.cg", false },
			{ ui("ava template .cg (optional):"), nullptr, ui("Choose ava template .cg"), "*.cg", false },
			{ ui("Custom .pal palette (optional):"), nullptr, ui("Choose custom palette"), "*.pal", false },
		};
		for (size_t i = 0; i < rows.size(); ++i)
		{
			Row& row = rows[i];
			GtkWidget* const label = gtk_label_new(row.label);
			gtk_widget_set_halign(label, GTK_ALIGN_START);
			row.entry = gtk_entry_new();
			gtk_widget_set_hexpand(row.entry, TRUE);
			GtkWidget* const browse = gtk_button_new_with_label("Procurar...");
			struct BrowseData { GtkEditor* app; GtkWidget* entry; const char* title; const char* pattern; bool folder; };
			BrowseData* const data = new BrowseData{ this, row.entry, row.title, row.pattern, row.folder };
			g_signal_connect_data(browse, "clicked", G_CALLBACK(+[](GtkButton*, gpointer user) {
				BrowseData* const d = static_cast<BrowseData*>(user);
				std::string chosen;
				if (d->folder)
				{
					const std::string current = entryText(d->entry);
					chosen = d->app->chooseFolder(d->title, current);
				}
				else
				{
					chosen = d->app->chooseFile(d->title, d->pattern, d->pattern);
				}
				if (!chosen.empty())
					gtk_entry_set_text(GTK_ENTRY(d->entry), chosen.c_str());
			}), data, [](gpointer user, GClosure*) { delete static_cast<BrowseData*>(user); }, kConnectDefault);
			gtk_grid_attach(GTK_GRID(grid), label, 0, static_cast<gint>(i), 1, 1);
			gtk_grid_attach(GTK_GRID(grid), row.entry, 1, static_cast<gint>(i), 1, 1);
			gtk_grid_attach(GTK_GRID(grid), browse, 2, static_cast<gint>(i), 1, 1);
		}
		GtkWidget* const extractCheck = gtk_check_button_new_with_label(ui("Extract all sprites immediately"));
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(extractCheck), TRUE);
		gtk_grid_attach(GTK_GRID(grid), extractCheck, 0, static_cast<gint>(rows.size()), 3, 1);
		GtkWidget* const hint = gtk_label_new(ui("Generated layout: project.json, original/chrNNN.*, extracted/, edits/, palette/ and automation/."));
		gtk_label_set_xalign(GTK_LABEL(hint), 0.0f);
		gtk_label_set_line_wrap(GTK_LABEL(hint), TRUE);
		gtk_grid_attach(GTK_GRID(grid), hint, 0, static_cast<gint>(rows.size() + 1), 3, 1);
		gtk_widget_show_all(dialog);

		bool created = false;
		while (true)
		{
			const int response = gtk_dialog_run(GTK_DIALOG(dialog));
			if (response != GTK_RESPONSE_OK)
				break;
			CreateProjectOptions options;
			options.name = trim(entryText(rows[0].entry));
			options.projectDir = trim(entryText(rows[1].entry));
			options.cgPath = trim(entryText(rows[2].entry));
			options.palPath = trim(entryText(rows[3].entry));
			options.patPath = trim(entryText(rows[4].entry));
			options.ha6Path = trim(entryText(rows[5].entry));
			options.cselCgPath = trim(entryText(rows[6].entry));
			options.avaCgPath = trim(entryText(rows[7].entry));
			options.palettePath = trim(entryText(rows[8].entry));
			if (options.name.empty() || options.projectDir.empty() || options.cgPath.empty())
			{
				showError(ui("Required fields"), ui("Provide at least the project name, the project folder and the .cg file."));
				continue;
			}
			std::string error;
			if (!model.create(options, gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(extractCheck)), &error))
			{
				showError(ui("Failed to create project"), error);
				continue;
			}
			created = true;
			break;
		}
		gtk_widget_destroy(dialog);
		if (!created)
			return;
		compare = false;
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(compareCheck), FALSE);
		refreshList();
		refreshView();
		setStatus(ui("Project created and sprites extracted. Select a sprite and paint with the left button; right button picks an index."));
	}

	void openProject()
	{
		if (!confirmDiscard())
			return;
		const std::string dir = chooseFolder(ui("Open project folder (contains project.json)"));
		if (dir.empty())
			return;
		std::string error;
		if (!model.open(dir, &error))
		{
			showError(ui("Could not open the project"), error);
			return;
		}
		compare = false;
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(compareCheck), FALSE);
		refreshList();
		refreshView();
		setStatus(ui("Project opened: ") + model.project().name + " (" + model.project().characterName + ").");
	}

	// --------------------------------------------------------------- saving
	void saveSprite()
	{
		if (!model.hasSelection())
			return;
		if (!model.hasUnsavedChanges())
		{
			setStatus(ui("No pending changes in this sprite."));
			return;
		}
		std::string error;
		if (!model.save(&error))
		{
			showError(ui("Could not save the sprite"), error);
			return;
		}
		refreshList();
		refreshView();
		setStatus(ui("Sprite saved to edits/sprites; only edited indices are written to the .cg on reconstruction."));
	}

	void revertSprite()
	{
		if (!model.hasSelection())
			return;
		if (!model.isSavedModified() && !model.hasUnsavedChanges())
		{
			setStatus(ui("This sprite is already identical to the original."));
			return;
		}
		std::string error;
		if (!model.revert(&error))
		{
			showError(ui("Could not revert"), error);
			return;
		}
		refreshList();
		refreshView();
		setStatus(ui("Edit removed; sprite restored to the original."));
	}

	void importPng(bool acceptRgba)
	{
		if (!model.hasSelection())
			return;
		if (!confirmDiscard())
			return;
		const std::string path = chooseFile(acceptRgba ? ui("Import RGBA PNG (exact colour mapping)") : ui("Import 8-bit indexed PNG"),
			acceptRgba ? ui("PNG (*.png)") : ui("Indexed PNG (*.png)"), "*.png");
		if (path.empty())
			return;
		ImportResult result;
		std::string error;
		if (!model.importExternal(path, acceptRgba, result, &error))
		{
			showError(ui("Import rejected"), error);
			return;
		}
		refreshList();
		refreshView();
		if (result.changed)
			setStatus(ui("PNG imported: ") + std::to_string(result.changedPixels) + ui(" differing pixel(s); edit saved."));
		else
			setStatus(ui("PNG identical to the original; no edit needed."));
	}

	void openExternalEditor()
	{
		if (!model.hasSelection())
			return;
		if (compare)
		{
			setStatus(ui("Turn off Compare before using the external editor."));
			return;
		}
		if (!model.hasUnsavedChanges() && !model.isSavedModified())
		{
			// The exported file is the working original, still useful for inspection.
		}
		std::string error;
		const std::string tmpDir = fs::join(g_get_tmp_dir(), "Uni2-ModSprites-Addon-external");
		if (!fs::createDirectories(tmpDir, &error))
		{
			showError(ui("External editor"), error);
			return;
		}
		char name[64] = {};
		std::snprintf(name, sizeof(name), "sprite_%04d.png", model.selectedId());
		externalPath = fs::join(tmpDir, name);
		IndexedImage working = model.workingImage();
		working.palette = model.workingImage().palette;
		if (!savePngIndexed(externalPath, working, &error))
		{
			showError(ui("External editor"), error);
			return;
		}
		gchar* const uri = g_filename_to_uri(externalPath.c_str(), nullptr, nullptr);
		GError* gerror = nullptr;
		gboolean launched = FALSE;
		if (uri != nullptr)
		{
			launched = g_app_info_launch_default_for_uri(uri, nullptr, &gerror);
			g_free(uri);
		}
		if (!launched)
		{
			const std::string message = ui("Could not open the default external editor.").str() +
				(gerror != nullptr ? std::string(" ") + gerror->message : std::string());
			if (gerror != nullptr)
				g_error_free(gerror);
			showError(ui("External editor"), message);
			return;
		}
		if (gerror != nullptr)
			g_error_free(gerror);
		setStatus(ui("Working PNG exported to ") + externalPath + ui(". Edit it in the external editor and use 'Import external changes'."));
		if (externalHint != nullptr)
			gtk_label_set_text(GTK_LABEL(externalHint), (ui("External file: ") + externalPath).c_str());
	}

	void importExternalChanges()
	{
		if (!model.hasSelection())
			return;
		if (externalPath.empty() || !fs::exists(externalPath))
		{
			showError(ui("Import external changes"), ui("No external PNG pending. Use 'Open in external editor' first."));
			return;
		}
		if (!confirmDiscard())
			return;
		ImportResult result;
		std::string error;
		if (!model.importExternal(externalPath, false, result, &error))
		{
			showError(ui("Import rejected"), error);
			return;
		}
		refreshList();
		refreshView();
		setStatus(result.changed ? ui("External changes imported: ") + std::to_string(result.changedPixels) + ui(" pixel(s).") :
			ui("External PNG has no changes compared to the original."));
	}

	void exportWorkingPng()
	{
		if (!model.hasSelection())
			return;
		const std::string path = chooseFile(ui("Export working sprite (indexed PNG)"), nullptr, nullptr);
		if (path.empty())
			return;
		std::string error;
		if (!savePngIndexed(path, model.workingImage(), &error))
		{
			showError(ui("Export PNG"), error);
			return;
		}
		setStatus(ui("Indexed PNG exported to ") + path + ".");
	}

	void extractAll()
	{
		if (!model.isOpen())
			return;
		if (!confirmDiscard())
			return;
		ExtractionReport report;
		std::string error;
		if (!model.extractSprites(false, report, &error))
		{
			showError("Extracao", error);
			return;
		}
		refreshList();
		refreshView();
		setStatus(ui("Extraction: ") + std::to_string(report.extracted) + ui(" new, ") +
			std::to_string(report.alreadyPresent) + ui(" already present, ") +
			std::to_string(report.skippedUnsupported) + ui(" unsupported."));
	}

	// ------------------------------------------------------------ variation
	void buildPackage()
	{
		if (!model.isOpen())
			return;
		if (!confirmDiscard())
			return;
		refreshList();
		refreshView();
		const std::vector<int> edited = modifiedSpriteIds(model.project());
		if (edited.empty())
		{
			showError(ui("Build variation"), ui("No saved edited sprite. Paint and save at least one sprite before building the package."));
			return;
		}

		GtkWidget* const dialog = gtk_dialog_new_with_buttons(ui("Build visual variation package"),
			GTK_WINDOW(window), GTK_DIALOG_MODAL,
			ui("_Cancel"), GTK_RESPONSE_CANCEL, ui("_Build package"), GTK_RESPONSE_OK, nullptr);
		gtk_window_set_default_size(GTK_WINDOW(dialog), 660, 340);
		GtkWidget* const area = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
		GtkWidget* const grid = gtk_grid_new();
		gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
		gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
		gtk_container_set_border_width(GTK_CONTAINER(grid), 12);
		gtk_box_pack_start(GTK_BOX(area), grid, TRUE, TRUE, 0);

		const std::string defaultName = model.makeVariantId(model.project().name);
		std::string displayDefault = model.project().name.empty() ? ui("New Variation").str() : model.project().name;
		if (displayDefault == model.project().characterName)
			displayDefault = ui("New ") + model.project().characterName;
		const std::string defaultOut = fs::join(fs::parent(model.project().root), "variants");

		const char* labels[] = { ui("Variation name:"), ui("ID (slug):"), "Versao:", "Autor:", "Descricao:",
			ui("Output folder:"), ui("Alternative .pal palette (optional):") };
		GtkWidget* entries[7] = {};
		for (int i = 0; i < 7; ++i)
		{
			GtkWidget* const label = gtk_label_new(labels[i]);
			gtk_widget_set_halign(label, GTK_ALIGN_START);
			entries[i] = gtk_entry_new();
			gtk_widget_set_hexpand(entries[i], TRUE);
			gtk_grid_attach(GTK_GRID(grid), label, 0, i, 1, 1);
			gtk_grid_attach(GTK_GRID(grid), entries[i], 1, i, 1, 1);
		}
		gtk_entry_set_text(GTK_ENTRY(entries[0]), displayDefault.c_str());
		gtk_entry_set_text(GTK_ENTRY(entries[1]), defaultName.c_str());
		gtk_entry_set_text(GTK_ENTRY(entries[2]), "1.0.0");
		gtk_entry_set_text(GTK_ENTRY(entries[3]), "Uni2-ModSprites-Addon");
		const std::string defaultDescription = ui("Visual sprite variation for ") + model.project().characterName + ".";
		gtk_entry_set_text(GTK_ENTRY(entries[4]), defaultDescription.c_str());
		gtk_entry_set_text(GTK_ENTRY(entries[5]), defaultOut.c_str());

		struct PickData { GtkEditor* app; GtkWidget* entry; bool folder; const char* title; const char* pattern; };
		GtkWidget* browseOut = gtk_button_new_with_label("Procurar...");
		PickData* const outData = new PickData{ this, entries[5], true, ui("Choose output root folder"), nullptr };
		g_signal_connect_data(browseOut, "clicked", G_CALLBACK(+[](GtkButton*, gpointer user) {
			PickData* const d = static_cast<PickData*>(user);
			const std::string chosen = d->app->chooseFolder(d->title, entryText(d->entry));
			if (!chosen.empty())
				gtk_entry_set_text(GTK_ENTRY(d->entry), chosen.c_str());
		}), outData, [](gpointer user, GClosure*) { delete static_cast<PickData*>(user); }, kConnectDefault);
		gtk_grid_attach(GTK_GRID(grid), browseOut, 2, 5, 1, 1);

		GtkWidget* browsePal = gtk_button_new_with_label("Procurar...");
		PickData* const palData = new PickData{ this, entries[6], false, ui("Choose alternative .pal palette"), "*.pal" };
		g_signal_connect_data(browsePal, "clicked", G_CALLBACK(+[](GtkButton*, gpointer user) {
			PickData* const d = static_cast<PickData*>(user);
			const std::string chosen = d->app->chooseFile(d->title, ui("Palette (*.pal)"), "*.pal");
			if (!chosen.empty())
				gtk_entry_set_text(GTK_ENTRY(d->entry), chosen.c_str());
		}), palData, [](gpointer user, GClosure*) { delete static_cast<PickData*>(user); }, kConnectDefault);
		gtk_grid_attach(GTK_GRID(grid), browsePal, 2, 6, 1, 1);

		GtkWidget* overwrite = gtk_check_button_new_with_label(ui("Overwrite package already present in the same folder"));
		gtk_grid_attach(GTK_GRID(grid), overwrite, 0, 7, 3, 1);
		GtkWidget* note = gtk_label_new(ui("The compiled package includes the full rebuilt .cg, sprite metadata in manifest format 2 and the optional palette. No .ha6, gameplay or scripts are included."));
		gtk_label_set_xalign(GTK_LABEL(note), 0.0f);
		gtk_label_set_line_wrap(GTK_LABEL(note), TRUE);
		gtk_grid_attach(GTK_GRID(grid), note, 0, 8, 3, 1);
		gtk_widget_show_all(dialog);

		bool built = false;
		VariantBuildResult result;
		while (true)
		{
			const int response = gtk_dialog_run(GTK_DIALOG(dialog));
			if (response != GTK_RESPONSE_OK)
				break;
			VariantPackageOptions options;
			options.name = trim(entryText(entries[0]));
			options.id = trim(entryText(entries[1]));
			if (options.id.empty())
				options.id = EditorModel::makeVariantId(options.name);
			options.version = trim(entryText(entries[2]));
			options.author = trim(entryText(entries[3]));
			options.description = trim(entryText(entries[4]));
			options.outputRoot = trim(entryText(entries[5]));
			options.paletteOverride = trim(entryText(entries[6]));
			options.overwrite = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(overwrite));
			if (options.name.empty() || options.outputRoot.empty())
			{
				showError(ui("Required fields"), ui("Provide the variation name and the output folder."));
				continue;
			}
			std::string error;
			if (!model.buildPackage(options, result, &error))
			{
				showError(ui("Failed to build package"), error);
				continue;
			}
			built = true;
			break;
		}
		gtk_widget_destroy(dialog);
		if (!built)
			return;
		const std::string message = ui("Package: ") + result.packageDir + ui("\nSprites included: ") +
			std::to_string(result.spriteCount) + ui("\nPalette: ") + (result.paletteIncluded ? result.palettePath : ui("none").str()) +
			ui("\nCG: ") + std::to_string(result.cgSize) + ui(" bytes\nSHA-256: ") + result.cgSha256;
		showInfo(ui("Variation built and validated"), message);
		setStatus(ui("Package built and validated at ") + result.packageDir);
	}

	void installPackage()
	{
		GtkWidget* const dialog = gtk_dialog_new_with_buttons(ui("Install package into UNI2-IM"),
			GTK_WINDOW(window), GTK_DIALOG_MODAL,
			ui("_Cancel"), GTK_RESPONSE_CANCEL, ui("_Install"), GTK_RESPONSE_OK, nullptr);
		gtk_window_set_default_size(GTK_WINDOW(dialog), 660, 220);
		GtkWidget* const area = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
		GtkWidget* const grid = gtk_grid_new();
		gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
		gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
		gtk_container_set_border_width(GTK_CONTAINER(grid), 12);
		gtk_box_pack_start(GTK_BOX(area), grid, TRUE, TRUE, 0);

		GtkWidget* const packageEntry = gtk_entry_new();
		GtkWidget* const rootEntry = gtk_entry_new();
		gtk_widget_set_hexpand(packageEntry, TRUE);
		gtk_widget_set_hexpand(rootEntry, TRUE);
		gtk_grid_attach(GTK_GRID(grid), gtk_label_new(ui("Package folder:")), 0, 0, 1, 1);
		gtk_grid_attach(GTK_GRID(grid), packageEntry, 1, 0, 1, 1);
		gtk_grid_attach(GTK_GRID(grid), gtk_label_new(ui("UNI2-IM folder:")), 0, 1, 1, 1);
		gtk_grid_attach(GTK_GRID(grid), rootEntry, 1, 1, 1, 1);
		GtkWidget* const overwrite = gtk_check_button_new_with_label(ui("Overwrite variation already installed with the same name"));
		gtk_grid_attach(GTK_GRID(grid), overwrite, 0, 2, 2, 1);
		GtkWidget* const note = gtk_label_new(ui("Target: <UNI2-IM>/Packs/ModSprites/<Character>/<Variation name>/. The add-on reads it and generates Palettes/<Character>/<Variation name>.pal. In-game loading is handled by the Uni2-ModSprites-Addon UNI2-IM add-on."));
		gtk_label_set_line_wrap(GTK_LABEL(note), TRUE);
		gtk_label_set_xalign(GTK_LABEL(note), 0.0f);
		gtk_grid_attach(GTK_GRID(grid), note, 0, 3, 2, 1);

		struct PickData { GtkEditor* app; GtkWidget* entry; bool folder; const char* title; };
		GtkWidget* browsePkg = gtk_button_new_with_label("...");
		PickData* const pkgData = new PickData{ this, packageEntry, true, ui("Choose package folder (contains manifest.json)") };
		g_signal_connect_data(browsePkg, "clicked", G_CALLBACK(+[](GtkButton*, gpointer user) {
			PickData* const d = static_cast<PickData*>(user);
			const std::string chosen = d->app->chooseFolder(d->title, entryText(d->entry));
			if (!chosen.empty())
				gtk_entry_set_text(GTK_ENTRY(d->entry), chosen.c_str());
		}), pkgData, [](gpointer user, GClosure*) { delete static_cast<PickData*>(user); }, kConnectDefault);
		gtk_grid_attach(GTK_GRID(grid), browsePkg, 2, 0, 1, 1);
		GtkWidget* browseRoot = gtk_button_new_with_label("...");
		PickData* const rootData = new PickData{ this, rootEntry, true, ui("Choose UNI2-IM folder") };
		g_signal_connect_data(browseRoot, "clicked", G_CALLBACK(+[](GtkButton*, gpointer user) {
			PickData* const d = static_cast<PickData*>(user);
			const std::string chosen = d->app->chooseFolder(d->title, entryText(d->entry));
			if (!chosen.empty())
				gtk_entry_set_text(GTK_ENTRY(d->entry), chosen.c_str());
		}), rootData, [](gpointer user, GClosure*) { delete static_cast<PickData*>(user); }, kConnectDefault);
		gtk_grid_attach(GTK_GRID(grid), browseRoot, 2, 1, 1, 1);
		gtk_widget_show_all(dialog);

		std::string installed;
		while (true)
		{
			const int response = gtk_dialog_run(GTK_DIALOG(dialog));
			if (response != GTK_RESPONSE_OK)
				break;
			const std::string packageDir = trim(entryText(packageEntry));
			const std::string root = trim(entryText(rootEntry));
			if (packageDir.empty() || root.empty())
			{
				showError(ui("Required fields"), ui("Provide the package folder and the UNI2-IM folder."));
				continue;
			}
			std::string error;
			if (!installVariantPackage(packageDir, root, gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(overwrite)), installed, &error))
			{
				showError(ui("Failed to install"), error);
				continue;
			}
			break;
		}
		gtk_widget_destroy(dialog);
		if (!installed.empty())
		{
			showInfo(ui("Package installed"), ui("Variation installed at:\n") + installed +
				ui("\n\nEnable the Uni2-ModSprites-Addon add-on in UNI2-IM to load it into the game."));
			setStatus(ui("Package installed at ") + installed);
		}
	}

	void validateProject()
	{
		if (!model.isOpen())
			return;
		if (!confirmDiscard())
			return;
		refreshList();
		refreshView();
		std::string error;
		if (!integrityCheck(model.project(), &error))
		{
			showError(ui("Validation failed"), error);
			return;
		}
		std::vector<uint8_t> rebuilt;
		ReconstructReport report;
		if (!reconstructProjectCg(model.project(), rebuilt, report, &error))
		{
			showError(ui("Reconstruction failed"), error);
			return;
		}
		if (!verifyProjectRoundTrip(model.project(), &error))
		{
			showError(ui("Round-trip failed"), error);
			return;
		}
		const std::string message =
			ui("Original integrity: OK\n") +
			ui(".cg reconstruction: OK\n") +
			ui("Total sprites: ") + std::to_string(report.totalSprites) + "\n" +
			ui("Edited sprites: ") + std::to_string(report.editedSpriteIds.size()) + "\n" +
			ui("Changed bytes in .cg: ") + std::to_string(report.changedBytes) + "\n" +
			ui("Rebuilt SHA-256: ") + report.rebuiltSha256 + "\n" +
			ui("Round-trip (second byte-stable pass): OK");
		showInfo(ui("Project validation"), message);
		setStatus(ui("Validation complete: .cg rebuilt and byte-stable round-trip."));
	}

	// ----------------------------------------------------------- list/view
	void refreshList()
	{
		syncing = true;
		gtk_list_store_clear(store);
		if (model.isOpen())
		{
			for (int id : model.visibleIds())
			{
				RgbaImage thumb;
				std::string error;
				GdkPixbuf* pixbuf = nullptr;
				if (model.thumbnail(id, thumb, &error))
					pixbuf = pixbufFromRgba(thumb);
				const SpriteEntry& entry = model.project().catalog.sprites[static_cast<size_t>(id)];
				char line[256] = {};
				std::snprintf(line, sizeof(line), ui("%04d  %s  %dx%d%s%s"), id, entry.name.c_str(),
					entry.width, entry.height, isModified(model.project(), id) ? " *" : "",
					entry.editable ? "" : ui(" [not editable]"));
				GtkTreeIter iter;
				gtk_list_store_append(store, &iter);
				gtk_list_store_set(store, &iter, 0, id, 1, pixbuf, 2, line, -1);
				if (pixbuf != nullptr)
					g_object_unref(pixbuf);
			}
			const std::string title = ui("Sprites (") + std::to_string(model.visibleIds().size()) + ui(" of ") +
				std::to_string(model.project().catalog.sprites.size()) + ")";
			gtk_tree_view_column_set_title(listColumn, title.c_str());
			if (model.hasSelection())
			{
				GtkTreeIter iter;
				gboolean valid = gtk_tree_model_get_iter_first(GTK_TREE_MODEL(store), &iter);
				while (valid)
				{
					int id = -1;
					gtk_tree_model_get(GTK_TREE_MODEL(store), &iter, 0, &id, -1);
					if (id == model.selectedId())
					{
						GtkTreeSelection* const sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(tree));
						gtk_tree_selection_select_iter(sel, &iter);
						GtkTreePath* const path = gtk_tree_model_get_path(GTK_TREE_MODEL(store), &iter);
						gtk_tree_view_scroll_to_cell(GTK_TREE_VIEW(tree), path, nullptr, FALSE, 0.0f, 0.0f);
						gtk_tree_path_free(path);
						break;
					}
					valid = gtk_tree_model_iter_next(GTK_TREE_MODEL(store), &iter);
				}
			}
			else
			{
				gtk_tree_view_column_set_title(listColumn, title.c_str());
			}
		}
		else
		{
			gtk_tree_view_column_set_title(listColumn, "Sprites");
		}
		syncing = false;
	}

	void selectTreeRow(int id)
	{
		syncing = true;
		GtkTreeSelection* const sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(tree));
		GtkTreeIter iter;
		gboolean valid = gtk_tree_model_get_iter_first(GTK_TREE_MODEL(store), &iter);
		while (valid)
		{
			int rowId = -1;
			gtk_tree_model_get(GTK_TREE_MODEL(store), &iter, 0, &rowId, -1);
			if (rowId == id)
			{
				gtk_tree_selection_select_iter(sel, &iter);
				break;
			}
			valid = gtk_tree_model_iter_next(GTK_TREE_MODEL(store), &iter);
		}
		syncing = false;
	}

	void updateDetails()
	{
		if (!model.hasSelection())
		{
			gtk_label_set_text(GTK_LABEL(detailsLabel), model.isOpen() ?
				ui("No sprite selected.\nAdjust the filter or choose an editable sprite in the list.") :
				ui("No project open.\nUse Project > New project or Open project."));
			gtk_label_set_text(GTK_LABEL(brushLabel), ui("Brush: -"));
			return;
		}
		const SpriteEntry& entry = *model.selectedEntry();
		const Project& project = model.project();
		std::string text;
		text += ui("Sprite ") + std::to_string(entry.id) + " - " + entry.name + "\n";
		text += ui("Dimensions: ") + std::to_string(entry.width) + " x " + std::to_string(entry.height) + "\n";
		text += ui("Bounds: (") + std::to_string(entry.boundsX1) + "," + std::to_string(entry.boundsY1) + ")-(" +
			std::to_string(entry.boundsX2) + "," + std::to_string(entry.boundsY2) + ")\n";
		text += ui("Format: typeId ") + std::to_string(entry.typeId) + ", " + std::to_string(entry.bpp) + ui(" bpp\n");
		text += ui("Editable: ") + (entry.editable ? ui("yes") : ui("no")).str() + "\n";
		text += ui("Status: ") + (model.hasUnsavedChanges() ? ui("modified (unsaved)") :
			(model.isSavedModified() ? ui("saved in edits/") : ui("original"))).str() + "\n";
		text += ui(".ha6 references: ") + std::to_string(entry.referenceCount) + "\n";

		std::vector<uint32_t> seqIds;
		for (const SpriteUsage& usage : entry.usages)
		{
			if (std::find(seqIds.begin(), seqIds.end(), usage.sequenceId) == seqIds.end())
				seqIds.push_back(usage.sequenceId);
		}
		text += ui("Animations: ") + std::to_string(seqIds.size()) + "\n";
		size_t listed = 0;
		for (uint32_t seqId : seqIds)
		{
			if (listed >= 6)
			{
				text += "  ...\n";
				break;
			}
			std::string name = ui("seq ") + std::to_string(seqId);
			for (const SequenceSummary& seq : project.catalog.sequences)
			{
				if (seq.id == seqId)
				{
					name = seq.name.empty() ? name : seq.name;
					break;
				}
			}
			text += "  [" + std::to_string(seqId) + "] " + name + "\n";
			++listed;
		}
		text += ui("\nProject: ") + project.name + "\n";
		text += ui("Character: ") + project.characterName + " (" + project.characterId + ")\n";
		text += ui("Active palette: ") + model.activePaletteLabel();
		if (!entry.issue.empty())
			text += ui("\nNote: ") + entry.issue;
		gtk_label_set_text(GTK_LABEL(detailsLabel), text.c_str());

		const std::array<uint8_t, 1024> palette = model.activePalette();
		const int brush = model.brushIndex();
		char brushText[128] = {};
		if (brush == 0)
			std::snprintf(brushText, sizeof(brushText), "%s", ui("Brush: index 0 (transparent)").str().c_str());
		else
		{
			const std::string brushFormat = ui("Brush: index %d  RGB(%d,%d,%d)");
			std::snprintf(brushText, sizeof(brushText), brushFormat.c_str(), brush,
				palette[static_cast<size_t>(brush) * 4 + 0],
				palette[static_cast<size_t>(brush) * 4 + 1],
				palette[static_cast<size_t>(brush) * 4 + 2]);
		}
		gtk_label_set_text(GTK_LABEL(brushLabel), brushText);
	}

	void updateCanvasSize()
	{
		if (!model.hasSelection())
		{
			gtk_widget_set_size_request(canvas, 480, 360);
			return;
		}
		const IndexedImage& image = model.workingImage();
		int width = image.width * model.zoom();
		int height = image.height * model.zoom();
		if (compare)
			width = width * 2 + std::max(4, model.zoom() * 2);
		gtk_widget_set_size_request(canvas, std::max(1, width), std::max(1, height));
	}

	void refreshView()
	{
		updateTitle();
		updateDetails();
		updateCanvasSize();
		const std::string zoomText = ui("Zoom: ") + std::to_string(model.zoom()) + "x";
		gtk_label_set_text(GTK_LABEL(zoomLabel), zoomText.c_str());
		gtk_widget_queue_draw(paletteArea);
		gtk_widget_queue_draw(canvas);
	}

	// ---------------------------------------------------------- rendering
	void drawCanvas(cairo_t* cr, int allocW, int allocH)
	{
		const BackgroundStyle bg = model.background();
		if (bg == BackgroundStyle::Transparent)
		{
			// Neutral canvas behind real alpha so transparency is visible as
			// a flat backdrop rather than a baked pattern.
			cairo_set_source_rgb(cr, 0.12, 0.12, 0.14);
			cairo_paint(cr);
		}
		if (!model.hasSelection())
		{
			cairo_set_source_rgb(cr, 0.45, 0.45, 0.50);
			cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
			cairo_set_font_size(cr, 14.0);
			const char* const message = model.isOpen() ? ui("Select a sprite in the list") : ui("Open or create a project");
			cairo_move_to(cr, 24.0, 36.0);
			cairo_show_text(cr, message);
			return;
		}
		RgbaImage image = compare ? model.renderComparison(model.zoom(), bg) : model.renderWorking(model.zoom(), bg);
		if (image.empty())
			return;
		lastDrawBuffer.assign(static_cast<size_t>(image.width) * static_cast<size_t>(image.height) * 4, 0);
		for (size_t i = 0; i < static_cast<size_t>(image.width) * static_cast<size_t>(image.height); ++i)
		{
			const uint8_t* const s = image.pixels.data() + i * 4;
			uint8_t* const d = lastDrawBuffer.data() + i * 4;
			const unsigned a = s[3];
			d[0] = static_cast<uint8_t>((s[2] * a + 127) / 255);
			d[1] = static_cast<uint8_t>((s[1] * a + 127) / 255);
			d[2] = static_cast<uint8_t>((s[0] * a + 127) / 255);
			d[3] = static_cast<uint8_t>(a);
		}
		cairo_surface_t* const surface = cairo_image_surface_create_for_data(lastDrawBuffer.data(),
			CAIRO_FORMAT_ARGB32, image.width, image.height, image.width * 4);
		if (cairo_surface_status(surface) == CAIRO_STATUS_SUCCESS)
		{
			cairo_set_source_surface(cr, surface, 0.0, 0.0);
			cairo_paint(cr);
			if (compare)
			{
				cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
				cairo_set_font_size(cr, 13.0);
				cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
				cairo_move_to(cr, 6.0, 16.0);
				cairo_show_text(cr, "ORIGINAL");
				cairo_move_to(cr, image.width / 2 + 8.0, 16.0);
				cairo_show_text(cr, "EDITADO");
			}
		}
		cairo_surface_destroy(surface);
		(void)allocW;
		(void)allocH;
	}

	void drawPalette(cairo_t* cr)
	{
		const int cell = 14;
		const int size = cell * 16;
		cairo_set_source_rgb(cr, 0.08, 0.08, 0.10);
		cairo_rectangle(cr, 0, 0, size, size);
		cairo_fill(cr);
		if (!model.isOpen())
			return;
		const std::array<uint8_t, 1024> palette = model.activePalette();
		for (int i = 0; i < 256; ++i)
		{
			const int col = i % 16;
			const int row = i / 16;
			const double x = col * cell;
			const double y = row * cell;
			if (i == 0)
			{
				cairo_set_source_rgb(cr, 0.20, 0.20, 0.23);
				cairo_rectangle(cr, x + 1, y + 1, cell - 2, cell - 2);
				cairo_fill(cr);
				cairo_set_source_rgb(cr, 0.85, 0.25, 0.25);
				cairo_set_line_width(cr, 1.5);
				cairo_move_to(cr, x + 3, y + 3);
				cairo_line_to(cr, x + cell - 3, y + cell - 3);
				cairo_move_to(cr, x + cell - 3, y + 3);
				cairo_line_to(cr, x + 3, y + cell - 3);
				cairo_stroke(cr);
			}
			else
			{
				const size_t off = static_cast<size_t>(i) * 4;
				cairo_set_source_rgb(cr, palette[off] / 255.0, palette[off + 1] / 255.0, palette[off + 2] / 255.0);
				cairo_rectangle(cr, x + 1, y + 1, cell - 2, cell - 2);
				cairo_fill(cr);
			}
		}
		const int sel = model.brushIndex();
		const int col = sel % 16;
		const int row = sel / 16;
		cairo_set_line_width(cr, 2.0);
		cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
		cairo_rectangle(cr, col * cell + 0.5, row * cell + 0.5, cell - 1, cell - 1);
		cairo_stroke(cr);
		cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
		cairo_rectangle(cr, col * cell + 1.5, row * cell + 1.5, cell - 3, cell - 3);
		cairo_stroke(cr);
	}

	// -------------------------------------------------------------- events
	void onTreeSelectionChanged()
	{
		if (syncing)
			return;
		GtkTreeSelection* const sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(tree));
		GtkTreeModel* treeModel = nullptr;
		GtkTreeIter iter;
		int id = -1;
		if (gtk_tree_selection_get_selected(sel, &treeModel, &iter))
			gtk_tree_model_get(GTK_TREE_MODEL(store), &iter, 0, &id, -1);
		if (id < 0 || id == model.selectedId())
			return;
		const int previous = model.selectedId();
		if (!confirmDiscard())
		{
			if (previous >= 0)
				selectTreeRow(previous);
			return;
		}
		std::string error;
		if (!model.selectSprite(id, &error))
		{
			showError(ui("Could not select the sprite"), error);
			if (previous >= 0)
				selectTreeRow(previous);
			return;
		}
		refreshList();
		refreshView();
		const SpriteEntry* const entry = model.selectedEntry();
		setStatus(ui("Sprite ") + std::to_string(id) + " (" + (entry != nullptr ? entry->name : std::string()) +
			ui(") selected. Zoom ") + std::to_string(model.zoom()) + ui("x; background ") + colorName(model.background()) + ".");
	}

	void onZoomChanged(int delta)
	{
		model.setZoom(model.zoom() + delta);
		refreshView();
	}

	void onCanvasClick(double x, double y, bool rightButton)
	{
		if (!model.hasSelection() || compare)
			return;
		const int ix = static_cast<int>(x) / model.zoom();
		const int iy = static_cast<int>(y) / model.zoom();
		if (rightButton)
		{
			const int picked = model.pickIndexAt(ix, iy);
			model.setBrushIndex(picked);
			updateDetails();
			gtk_widget_queue_draw(paletteArea);
			return;
		}
		const bool changed = model.paintPixel(ix, iy, static_cast<uint8_t>(model.brushIndex()));
		if (changed)
		{
			updateTitle();
			updateDetails();
			gtk_widget_queue_draw(canvas);
		}
	}

	void onCanvasDrag(double x, double y)
	{
		if (!model.hasSelection() || compare || !dragging)
			return;
		const int ix = static_cast<int>(x) / model.zoom();
		const int iy = static_cast<int>(y) / model.zoom();
		if (model.paintLine(dragX, dragY, ix, iy, static_cast<uint8_t>(model.brushIndex())))
		{
			updateTitle();
			updateDetails();
			gtk_widget_queue_draw(canvas);
		}
		dragX = ix;
		dragY = iy;
	}

	void onPaletteClick(double x, double y)
	{
		if (!model.isOpen())
			return;
		const int col = static_cast<int>(x) / 14;
		const int row = static_cast<int>(y) / 14;
		if (col < 0 || col >= 16 || row < 0 || row >= 16)
			return;
		model.setBrushIndex(row * 16 + col);
		updateDetails();
		gtk_widget_queue_draw(paletteArea);
	}

	gboolean onKeyPress(GdkEventKey* event)
	{
		const bool ctrl = (event->state & GDK_CONTROL_MASK) != 0;
		const bool shift = (event->state & GDK_SHIFT_MASK) != 0;
		switch (event->keyval)
		{
		case GDK_KEY_s: case GDK_KEY_S:
			if (ctrl) { saveSprite(); return TRUE; }
			break;
		case GDK_KEY_z: case GDK_KEY_Z:
			if (ctrl)
			{
				if (shift ? model.redo() : model.undo())
				{
					refreshView();
					updateDetails();
				}
				return TRUE;
			}
			break;
		case GDK_KEY_y: case GDK_KEY_Y:
			if (ctrl)
			{
				if (model.redo())
					refreshView();
				return TRUE;
			}
			break;
		case GDK_KEY_Page_Down:
			if (model.isOpen() && !confirmDiscard())
				return TRUE;
			if (model.selectRelative(1, nullptr))
			{
				refreshList();
				refreshView();
			}
			return TRUE;
		case GDK_KEY_Page_Up:
			if (model.isOpen() && !confirmDiscard())
				return TRUE;
			if (model.selectRelative(-1, nullptr))
			{
				refreshList();
				refreshView();
			}
			return TRUE;
		case GDK_KEY_plus: case GDK_KEY_equal: case GDK_KEY_KP_Add:
			if (ctrl) { onZoomChanged(1); return TRUE; }
			break;
		case GDK_KEY_minus: case GDK_KEY_KP_Subtract:
			if (ctrl) { onZoomChanged(-1); return TRUE; }
			break;
		default:
			break;
		}
		return FALSE;
	}

	// --------------------------------------------------------------- build
	static GtkWidget* menuItem(GtkWidget* menu, const char* label, GCallback cb, gpointer data)
	{
		GtkWidget* const item = gtk_menu_item_new_with_label(label);
		g_signal_connect(item, "activate", cb, data);
		gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
		return item;
	}

	static GtkWidget* addMenu(GtkWidget* bar, const char* label)
	{
		GtkWidget* const item = gtk_menu_item_new_with_label(label);
		GtkWidget* const menu = gtk_menu_new();
		gtk_menu_item_set_submenu(GTK_MENU_ITEM(item), menu);
		gtk_menu_shell_append(GTK_MENU_SHELL(bar), item);
		return menu;
	}

	void buildUi()
	{
		window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
		gtk_window_set_title(GTK_WINDOW(window), "Uni2-ModSprites-Addon");
		gtk_window_set_default_size(GTK_WINDOW(window), 1380, 860);
		gtk_container_set_border_width(GTK_CONTAINER(window), 0);
		g_signal_connect(window, "delete-event", G_CALLBACK(+[](GtkWidget*, GdkEvent*, gpointer user) -> gboolean {
			GtkEditor* const app = static_cast<GtkEditor*>(user);
			return app->confirmDiscard() ? FALSE : TRUE;
		}), this);
		g_signal_connect(window, "key-press-event", G_CALLBACK(+[](GtkWidget*, GdkEventKey* event, gpointer user) -> gboolean {
			return static_cast<GtkEditor*>(user)->onKeyPress(event);
		}), this);

		GtkWidget* const rootBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
		gtk_container_add(GTK_CONTAINER(window), rootBox);

		// Menu bar.
		GtkWidget* const menuBar = gtk_menu_bar_new();
		gtk_box_pack_start(GTK_BOX(rootBox), menuBar, FALSE, FALSE, 0);

		GtkWidget* menu = addMenu(menuBar, ui("_Project"));
		menuItem(menu, ui("New project..."), G_CALLBACK(+[](GtkMenuItem*, gpointer u) { static_cast<GtkEditor*>(u)->newProject(); }), this);
		menuItem(menu, ui("Open project..."), G_CALLBACK(+[](GtkMenuItem*, gpointer u) { static_cast<GtkEditor*>(u)->openProject(); }), this);
		menuItem(menu, ui("Extract all sprites"), G_CALLBACK(+[](GtkMenuItem*, gpointer u) { static_cast<GtkEditor*>(u)->extractAll(); }), this);
		menuItem(menu, ui("Save sprite (Ctrl+S)"), G_CALLBACK(+[](GtkMenuItem*, gpointer u) { static_cast<GtkEditor*>(u)->saveSprite(); }), this);
		gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
		menuItem(menu, "Sair", G_CALLBACK(+[](GtkMenuItem*, gpointer u) {
			GtkEditor* const app = static_cast<GtkEditor*>(u);
			if (app->confirmDiscard())
				gtk_widget_destroy(app->window);
		}), this);

		menu = addMenu(menuBar, ui("_Edit"));
		menuItem(menu, ui("Undo (Ctrl+Z)"), G_CALLBACK(+[](GtkMenuItem*, gpointer u) {
			GtkEditor* const app = static_cast<GtkEditor*>(u);
			if (app->model.undo()) app->refreshView();
		}), this);
		menuItem(menu, ui("Redo (Ctrl+Y)"), G_CALLBACK(+[](GtkMenuItem*, gpointer u) {
			GtkEditor* const app = static_cast<GtkEditor*>(u);
			if (app->model.redo()) app->refreshView();
		}), this);
		gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
		menuItem(menu, ui("Revert sprite to original"), G_CALLBACK(+[](GtkMenuItem*, gpointer u) { static_cast<GtkEditor*>(u)->revertSprite(); }), this);
		menuItem(menu, ui("Import indexed PNG..."), G_CALLBACK(+[](GtkMenuItem*, gpointer u) { static_cast<GtkEditor*>(u)->importPng(false); }), this);
		menuItem(menu, ui("Import RGBA PNG (exact mapping)..."), G_CALLBACK(+[](GtkMenuItem*, gpointer u) { static_cast<GtkEditor*>(u)->importPng(true); }), this);
		menuItem(menu, ui("Export working indexed PNG..."), G_CALLBACK(+[](GtkMenuItem*, gpointer u) { static_cast<GtkEditor*>(u)->exportWorkingPng(); }), this);
		gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
		menuItem(menu, ui("Open in external editor"), G_CALLBACK(+[](GtkMenuItem*, gpointer u) { static_cast<GtkEditor*>(u)->openExternalEditor(); }), this);
		menuItem(menu, ui("Import external changes"), G_CALLBACK(+[](GtkMenuItem*, gpointer u) { static_cast<GtkEditor*>(u)->importExternalChanges(); }), this);

		menu = addMenu(menuBar, ui("_View"));
		menuItem(menu, ui("Zoom + (Ctrl++)"), G_CALLBACK(+[](GtkMenuItem*, gpointer u) { static_cast<GtkEditor*>(u)->onZoomChanged(1); }), this);
		menuItem(menu, ui("Zoom - (Ctrl+-)"), G_CALLBACK(+[](GtkMenuItem*, gpointer u) { static_cast<GtkEditor*>(u)->onZoomChanged(-1); }), this);
		menuItem(menu, ui("Actual size (1x)"), G_CALLBACK(+[](GtkMenuItem*, gpointer u) {
			GtkEditor* const app = static_cast<GtkEditor*>(u);
			app->model.setZoom(1);
			app->refreshView();
		}), this);
		gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
		darkModeItem = gtk_check_menu_item_new_with_label(ui("Dark mode"));
		gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(darkModeItem), darkMode ? TRUE : FALSE);
		g_signal_connect(darkModeItem, "toggled", G_CALLBACK(+[](GtkCheckMenuItem* item, gpointer u) {
			GtkEditor* const app = static_cast<GtkEditor*>(u);
			if (app->syncingTheme)
				return;
			app->setDarkMode(gtk_check_menu_item_get_active(item) != FALSE);
		}), this);
		gtk_menu_shell_append(GTK_MENU_SHELL(menu), darkModeItem);
		gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
		menuItem(menu, ui("Next sprite (Page Down)"), G_CALLBACK(+[](GtkMenuItem*, gpointer u) {
			GtkEditor* const app = static_cast<GtkEditor*>(u);
			if (app->confirmDiscard() && app->model.selectRelative(1, nullptr)) { app->refreshList(); app->refreshView(); }
		}), this);
		menuItem(menu, ui("Previous sprite (Page Up)"), G_CALLBACK(+[](GtkMenuItem*, gpointer u) {
			GtkEditor* const app = static_cast<GtkEditor*>(u);
			if (app->confirmDiscard() && app->model.selectRelative(-1, nullptr)) { app->refreshList(); app->refreshView(); }
		}), this);

		menu = addMenu(menuBar, ui("_Palette"));
		menuItem(menu, ui("Choose .pal for the project..."), G_CALLBACK(+[](GtkMenuItem*, gpointer u) { static_cast<GtkEditor*>(u)->choosePalette(); }), this);
		menuItem(menu, ui("Reset to stock/embedded palette"), G_CALLBACK(+[](GtkMenuItem*, gpointer u) { static_cast<GtkEditor*>(u)->resetPalette(); }), this);

		menu = addMenu(menuBar, ui("_Variation"));
		menuItem(menu, ui("Validate project and round-trip"), G_CALLBACK(+[](GtkMenuItem*, gpointer u) { static_cast<GtkEditor*>(u)->validateProject(); }), this);
		menuItem(menu, ui("Build variation package..."), G_CALLBACK(+[](GtkMenuItem*, gpointer u) { static_cast<GtkEditor*>(u)->buildPackage(); }), this);
		menuItem(menu, ui("Install package into UNI2-IM..."), G_CALLBACK(+[](GtkMenuItem*, gpointer u) { static_cast<GtkEditor*>(u)->installPackage(); }), this);

		// Toolbar.
		GtkWidget* const toolbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
		gtk_container_set_border_width(GTK_CONTAINER(toolbar), 6);
		gtk_box_pack_start(GTK_BOX(rootBox), toolbar, FALSE, FALSE, 0);
		GtkWidget* b;
#define TOOLBAR_BUTTON(text, body) do { \
			b = gtk_button_new_with_label(text); \
			g_signal_connect(b, "clicked", G_CALLBACK(+[](GtkButton*, gpointer u) { GtkEditor* app = static_cast<GtkEditor*>(u); body; }), this); \
			gtk_box_pack_start(GTK_BOX(toolbar), b, FALSE, FALSE, 0); \
		} while (0)
		TOOLBAR_BUTTON(ui("New"), app->newProject());
		TOOLBAR_BUTTON(ui("Open"), app->openProject());
		TOOLBAR_BUTTON(ui("Save"), app->saveSprite());
		gtk_box_pack_start(GTK_BOX(toolbar), gtk_separator_new(GTK_ORIENTATION_VERTICAL), FALSE, FALSE, 4);
		TOOLBAR_BUTTON(ui("Undo"), if (app->model.undo()) app->refreshView());
		TOOLBAR_BUTTON(ui("Redo"), if (app->model.redo()) app->refreshView());
		TOOLBAR_BUTTON(ui("Revert"), app->revertSprite());
		TOOLBAR_BUTTON(ui("Import PNG"), app->importPng(false));
		TOOLBAR_BUTTON(ui("External editor"), app->openExternalEditor());
		TOOLBAR_BUTTON(ui("Import external"), app->importExternalChanges());
		gtk_box_pack_start(GTK_BOX(toolbar), gtk_separator_new(GTK_ORIENTATION_VERTICAL), FALSE, FALSE, 4);
		TOOLBAR_BUTTON("-", app->onZoomChanged(-1));
		zoomLabel = gtk_label_new(ui("Zoom: 3x"));
		gtk_box_pack_start(GTK_BOX(toolbar), zoomLabel, FALSE, FALSE, 2);
		TOOLBAR_BUTTON("+", app->onZoomChanged(1));
		compareCheck = gtk_check_button_new_with_label(ui("Compare"));
		g_signal_connect(compareCheck, "toggled", G_CALLBACK(+[](GtkToggleButton* toggle, gpointer u) {
			GtkEditor* const app = static_cast<GtkEditor*>(u);
			app->compare = gtk_toggle_button_get_active(toggle) != FALSE;
			app->updateCanvasSize();
			gtk_widget_queue_draw(app->canvas);
		}), this);
		gtk_box_pack_start(GTK_BOX(toolbar), compareCheck, FALSE, FALSE, 4);
		backgroundCombo = gtk_combo_box_text_new();
		gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(backgroundCombo), "1", ui("Background: Transparent"));
		gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(backgroundCombo), "0", ui("Background: Checker"));
		gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(backgroundCombo), "2", ui("Background: Dark"));
		gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(backgroundCombo), "3", ui("Background: Light"));
		gtk_combo_box_set_active_id(GTK_COMBO_BOX(backgroundCombo), "0");
		g_signal_connect(backgroundCombo, "changed", G_CALLBACK(+[](GtkComboBox* combo, gpointer u) {
			GtkEditor* const app = static_cast<GtkEditor*>(u);
			const gchar* const id = gtk_combo_box_get_active_id(combo);
			if (id == nullptr)
				return;
			switch (id[0])
			{
			case '0': app->model.setBackground(BackgroundStyle::Checker); break;
			case '1': app->model.setBackground(BackgroundStyle::Transparent); break;
			case '2': app->model.setBackground(BackgroundStyle::Dark); break;
			case '3': app->model.setBackground(BackgroundStyle::Light); break;
			default: return;
			}
			app->refreshView();
			app->setStatus(ui("Background: ").str() + colorName(app->model.background()) + ".");
		}), this);
		gtk_box_pack_start(GTK_BOX(toolbar), backgroundCombo, FALSE, FALSE, 4);
		TOOLBAR_BUTTON(ui("Build package"), app->buildPackage());
		TOOLBAR_BUTTON(ui("Validate"), app->validateProject());
#undef TOOLBAR_BUTTON

		// Body: sprite list | canvas | inspector.
		GtkWidget* const bodyBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
		gtk_box_pack_start(GTK_BOX(rootBox), bodyBox, TRUE, TRUE, 0);

		GtkWidget* const leftBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
		gtk_container_set_border_width(GTK_CONTAINER(leftBox), 6);
		gtk_widget_set_size_request(leftBox, 340, -1);
		gtk_box_pack_start(GTK_BOX(bodyBox), leftBox, FALSE, FALSE, 0);

		GtkWidget* const filterBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
		searchEntry = gtk_search_entry_new();
		gtk_entry_set_placeholder_text(GTK_ENTRY(searchEntry), ui("Filter by ID or name..."));
		gtk_widget_set_hexpand(searchEntry, TRUE);
		gtk_box_pack_start(GTK_BOX(filterBox), searchEntry, TRUE, TRUE, 0);
		gtk_box_pack_start(GTK_BOX(leftBox), filterBox, FALSE, FALSE, 0);

		onlyModifiedCheck = gtk_check_button_new_with_label(ui("Only modified sprites"));
		gtk_box_pack_start(GTK_BOX(leftBox), onlyModifiedCheck, FALSE, FALSE, 0);

		store = gtk_list_store_new(3, G_TYPE_INT, GDK_TYPE_PIXBUF, G_TYPE_STRING);
		tree = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
		g_object_unref(store);
		gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(tree), TRUE);
		listColumn = gtk_tree_view_column_new();
		gtk_tree_view_column_set_title(listColumn, "Sprites");
		GtkCellRenderer* const iconRenderer = gtk_cell_renderer_pixbuf_new();
		g_object_set(iconRenderer, "xpad", 4, "ypad", 2, nullptr);
		gtk_tree_view_column_pack_start(listColumn, iconRenderer, FALSE);
		gtk_tree_view_column_add_attribute(listColumn, iconRenderer, "pixbuf", 1);
		GtkCellRenderer* const textRenderer = gtk_cell_renderer_text_new();
		g_object_set(textRenderer, "ypad", 4, "ellipsize", PANGO_ELLIPSIZE_END, nullptr);
		gtk_tree_view_column_pack_start(listColumn, textRenderer, TRUE);
		gtk_tree_view_column_add_attribute(listColumn, textRenderer, "text", 2);
		gtk_tree_view_column_set_expand(listColumn, TRUE);
		gtk_tree_view_append_column(GTK_TREE_VIEW(tree), listColumn);
		GtkTreeSelection* const selection = gtk_tree_view_get_selection(GTK_TREE_VIEW(tree));
		gtk_tree_selection_set_mode(selection, GTK_SELECTION_SINGLE);
		g_signal_connect(selection, "changed", G_CALLBACK(+[](GtkTreeSelection*, gpointer u) {
			static_cast<GtkEditor*>(u)->onTreeSelectionChanged();
		}), this);
		GtkWidget* const scroll = gtk_scrolled_window_new(nullptr, nullptr);
		gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
		gtk_container_add(GTK_CONTAINER(scroll), tree);
		gtk_widget_set_size_request(scroll, 330, -1);
		gtk_box_pack_start(GTK_BOX(leftBox), scroll, TRUE, TRUE, 0);

		g_signal_connect(searchEntry, "search-changed", G_CALLBACK(+[](GtkSearchEntry*, gpointer u) {
			GtkEditor* const app = static_cast<GtkEditor*>(u);
			if (!app->model.isOpen())
				return;
			app->model.setFilter(entryText(app->searchEntry),
				gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(app->onlyModifiedCheck)) != FALSE);
			app->refreshList();
		}), this);
		g_signal_connect(onlyModifiedCheck, "toggled", G_CALLBACK(+[](GtkToggleButton*, gpointer u) {
			GtkEditor* const app = static_cast<GtkEditor*>(u);
			if (!app->model.isOpen())
				return;
			app->model.setFilter(entryText(app->searchEntry),
				gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(app->onlyModifiedCheck)) != FALSE);
			app->refreshList();
		}), this);

		// Center canvas.
		GtkWidget* const canvasScroll = gtk_scrolled_window_new(nullptr, nullptr);
		gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(canvasScroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
		canvas = gtk_drawing_area_new();
		gtk_widget_set_size_request(canvas, 480, 360);
		gtk_widget_set_can_focus(canvas, TRUE);
		gtk_widget_add_events(canvas, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK |
			GDK_BUTTON1_MOTION_MASK | GDK_POINTER_MOTION_MASK);
		g_signal_connect(canvas, "draw", G_CALLBACK(+[](GtkWidget* widget, cairo_t* cr, gpointer u) -> gboolean {
			GtkEditor* const app = static_cast<GtkEditor*>(u);
			app->drawCanvas(cr, gtk_widget_get_allocated_width(widget), gtk_widget_get_allocated_height(widget));
			return TRUE;
		}), this);
		g_signal_connect(canvas, "button-press-event", G_CALLBACK(+[](GtkWidget*, GdkEventButton* event, gpointer u) -> gboolean {
			GtkEditor* const app = static_cast<GtkEditor*>(u);
			if (event->type != GDK_BUTTON_PRESS)
				return FALSE;
			if (event->button == 1)
			{
				app->dragging = true;
				app->dragX = static_cast<int>(event->x) / app->model.zoom();
				app->dragY = static_cast<int>(event->y) / app->model.zoom();
				app->onCanvasClick(event->x, event->y, false);
				return TRUE;
			}
			if (event->button == 3)
			{
				app->onCanvasClick(event->x, event->y, true);
				return TRUE;
			}
			return FALSE;
		}), this);
		g_signal_connect(canvas, "motion-notify-event", G_CALLBACK(+[](GtkWidget*, GdkEventMotion* event, gpointer u) -> gboolean {
			GtkEditor* const app = static_cast<GtkEditor*>(u);
			if (app->dragging && (event->state & GDK_BUTTON1_MASK) != 0)
			{
				app->onCanvasDrag(event->x, event->y);
				return TRUE;
			}
			return FALSE;
		}), this);
		g_signal_connect(canvas, "button-release-event", G_CALLBACK(+[](GtkWidget*, GdkEventButton* event, gpointer u) -> gboolean {
			GtkEditor* const app = static_cast<GtkEditor*>(u);
			if (event->button == 1)
				app->dragging = false;
			return TRUE;
		}), this);
		gtk_container_add(GTK_CONTAINER(canvasScroll), canvas);
		gtk_box_pack_start(GTK_BOX(bodyBox), canvasScroll, TRUE, TRUE, 0);

		// Right inspector.
		GtkWidget* const rightBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
		gtk_container_set_border_width(GTK_CONTAINER(rightBox), 8);
		gtk_widget_set_size_request(rightBox, 280, -1);
		gtk_box_pack_start(GTK_BOX(bodyBox), rightBox, FALSE, FALSE, 0);

		GtkWidget* const inspectorTitle = gtk_label_new(ui("Sprite inspector"));
		gtk_widget_set_halign(inspectorTitle, GTK_ALIGN_START);
		{
			PangoAttrList* const attrs = pango_attr_list_new();
			pango_attr_list_insert(attrs, pango_attr_weight_new(PANGO_WEIGHT_BOLD));
			gtk_label_set_attributes(GTK_LABEL(inspectorTitle), attrs);
			pango_attr_list_unref(attrs);
		}
		gtk_box_pack_start(GTK_BOX(rightBox), inspectorTitle, FALSE, FALSE, 0);
		detailsLabel = gtk_label_new(ui("No project open."));
		gtk_label_set_xalign(GTK_LABEL(detailsLabel), 0.0f);
		gtk_label_set_yalign(GTK_LABEL(detailsLabel), 0.0f);
		gtk_label_set_line_wrap(GTK_LABEL(detailsLabel), TRUE);
		gtk_label_set_selectable(GTK_LABEL(detailsLabel), FALSE);
		gtk_box_pack_start(GTK_BOX(rightBox), detailsLabel, FALSE, FALSE, 0);

		GtkWidget* const paletteTitle = gtk_label_new(ui("Active palette - click to choose the brush index"));
		gtk_label_set_xalign(GTK_LABEL(paletteTitle), 0.0f);
		gtk_label_set_line_wrap(GTK_LABEL(paletteTitle), TRUE);
		gtk_box_pack_start(GTK_BOX(rightBox), paletteTitle, FALSE, FALSE, 0);
		paletteArea = gtk_drawing_area_new();
		gtk_widget_set_size_request(paletteArea, 224, 224);
		gtk_widget_add_events(paletteArea, GDK_BUTTON_PRESS_MASK);
		g_signal_connect(paletteArea, "draw", G_CALLBACK(+[](GtkWidget*, cairo_t* cr, gpointer u) -> gboolean {
			static_cast<GtkEditor*>(u)->drawPalette(cr);
			return TRUE;
		}), this);
		g_signal_connect(paletteArea, "button-press-event", G_CALLBACK(+[](GtkWidget*, GdkEventButton* event, gpointer u) -> gboolean {
			GtkEditor* const app = static_cast<GtkEditor*>(u);
			if (event->button == 1)
			{
				app->onPaletteClick(event->x, event->y);
				return TRUE;
			}
			return FALSE;
		}), this);
		GtkWidget* const paletteFrame = gtk_frame_new(nullptr);
		gtk_container_add(GTK_CONTAINER(paletteFrame), paletteArea);
		gtk_widget_set_halign(paletteFrame, GTK_ALIGN_START);
		gtk_box_pack_start(GTK_BOX(rightBox), paletteFrame, FALSE, FALSE, 0);
		brushLabel = gtk_label_new(ui("Brush: -"));
		gtk_label_set_xalign(GTK_LABEL(brushLabel), 0.0f);
		gtk_box_pack_start(GTK_BOX(rightBox), brushLabel, FALSE, FALSE, 0);

		GtkWidget* const helpLabel = gtk_label_new(
			std::string(ui("Paint with the left button (drag for a line).\n") +
			ui("Right button picks the index under the cursor.\n") +
			ui("Index 0 is always transparent. Save before building the package.\n") +
			ui("Page Up/Page Down switch sprites; Ctrl+Z/Ctrl+Y undo/redo.")).c_str());
		gtk_label_set_xalign(GTK_LABEL(helpLabel), 0.0f);
		gtk_label_set_line_wrap(GTK_LABEL(helpLabel), TRUE);
		gtk_box_pack_start(GTK_BOX(rightBox), helpLabel, FALSE, FALSE, 4);

		GtkWidget* const saveButton = gtk_button_new_with_label(ui("Save sprite to project"));
		g_signal_connect(saveButton, "clicked", G_CALLBACK(+[](GtkButton*, gpointer u) { static_cast<GtkEditor*>(u)->saveSprite(); }), this);
		gtk_box_pack_start(GTK_BOX(rightBox), saveButton, FALSE, FALSE, 0);
		GtkWidget* const paletteButton = gtk_button_new_with_label(ui("Choose .pal palette..."));
		g_signal_connect(paletteButton, "clicked", G_CALLBACK(+[](GtkButton*, gpointer u) { static_cast<GtkEditor*>(u)->choosePalette(); }), this);
		gtk_box_pack_start(GTK_BOX(rightBox), paletteButton, FALSE, FALSE, 0);
		GtkWidget* const buildButton = gtk_button_new_with_label(ui("Build variation package..."));
		g_signal_connect(buildButton, "clicked", G_CALLBACK(+[](GtkButton*, gpointer u) { static_cast<GtkEditor*>(u)->buildPackage(); }), this);
		gtk_box_pack_start(GTK_BOX(rightBox), buildButton, FALSE, FALSE, 0);
		GtkWidget* const installButton = gtk_button_new_with_label(ui("Install package into UNI2-IM..."));
		g_signal_connect(installButton, "clicked", G_CALLBACK(+[](GtkButton*, gpointer u) { static_cast<GtkEditor*>(u)->installPackage(); }), this);
		gtk_box_pack_start(GTK_BOX(rightBox), installButton, FALSE, FALSE, 0);

		externalHint = gtk_label_new("");
		gtk_label_set_xalign(GTK_LABEL(externalHint), 0.0f);
		gtk_label_set_line_wrap(GTK_LABEL(externalHint), TRUE);
		gtk_label_set_selectable(GTK_LABEL(externalHint), FALSE);
		gtk_widget_set_tooltip_text(externalHint, ui("Path of the working PNG sent to the external editor."));
		// Only show the path when one exists; keep height minimal otherwise.
		gtk_label_set_max_width_chars(GTK_LABEL(externalHint), 1);
		gtk_box_pack_start(GTK_BOX(rightBox), externalHint, FALSE, FALSE, 0);

		// Status bar.
		statusLabel = gtk_label_new(ui("Ready. Create or open a project to start."));
		gtk_label_set_xalign(GTK_LABEL(statusLabel), 0.0f);
		gtk_label_set_ellipsize(GTK_LABEL(statusLabel), PANGO_ELLIPSIZE_END);
		GtkWidget* const statusBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
		gtk_container_set_border_width(GTK_CONTAINER(statusBox), 6);
		gtk_box_pack_start(GTK_BOX(statusBox), statusLabel, TRUE, TRUE, 0);
		gtk_box_pack_start(GTK_BOX(rootBox), statusBox, FALSE, FALSE, 0);

		gtk_widget_show_all(window);
		gtk_window_set_focus(GTK_WINDOW(window), canvas);
		refreshView();
	}
};

} // namespace

int main(int argc, char** argv)
{
	std::string requestedTheme;
	if (const char* const envTheme = std::getenv("UNI2_UI_THEME"))
		requestedTheme = lowercaseAscii(trim(envTheme));
	const bool hasRequestedTheme = requestedTheme == "dark" || requestedTheme == "light";
	const bool requestedDark = requestedTheme == "dark";

	const char* const gtkTheme = std::getenv("GTK_THEME");
	const bool adwaitaMode = std::getenv("APPIMAGE") != nullptr || isAdwaitaTheme(gtkTheme);
	bool applyTheme = false;
	bool forceDark = false;
	if (hasRequestedTheme)
	{
		applyTheme = true;
		forceDark = requestedDark;
	}
	else if (adwaitaMode)
	{
		applyTheme = true;
		// The linuxdeploy GTK hook exports GTK_THEME=Adwaita:<variant> from
		// the desktop color-scheme preference; without a variant, use dark.
		forceDark = gtkTheme == nullptr || lowercaseAscii(gtkTheme).find("dark") != std::string::npos;
	}
	// GTK_THEME overrides gtk-application-prefer-dark-theme, so drop it before
	// gtk_init when the editor manages the theme itself; this lets the View
	// menu switch between light and dark at runtime.
	if (applyTheme && gtkTheme != nullptr)
		g_unsetenv("GTK_THEME");

	gtk_init(&argc, &argv);

	GtkSettings* const settings = gtk_settings_get_default();
	if (applyTheme && settings != nullptr)
	{
		// Bind the managed theme to Adwaita (bundled inside GTK), so the
		// light/dark variant always exists and can switch at runtime.
		g_object_set(settings, "gtk-theme-name", "Adwaita", nullptr);
		g_object_set(settings, "gtk-application-prefer-dark-theme", forceDark ? TRUE : FALSE, nullptr);
	}

	GtkEditor editor;
	editor.darkMode = applyTheme ? forceDark : currentThemeIsDark();
	editor.buildUi();
	std::string startupError;
	if (argc > 1 && argv[1] != nullptr)
	{
		const std::string arg = argv[1];
		if (fs::isDirectory(arg))
		{
			if (editor.model.open(arg, &startupError))
			{
				editor.refreshList();
				editor.refreshView();
				editor.setStatus(ui("Project opened: ") + editor.model.project().name + ".");
			}
			else
			{
				editor.showError(ui("Could not open the project"), startupError);
			}
		}
	}
	g_signal_connect(editor.window, "destroy", G_CALLBACK(gtk_main_quit), nullptr);
	gtk_main();
	return 0;
}
