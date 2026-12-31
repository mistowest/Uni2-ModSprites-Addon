// Native Win32/GDI frontend for the Uni2-ModSprites-Addon.
//
// Shares EditorModel with the GTK 3 frontend; no toolkit-independent logic
// lives here. Built for ANSI Win32 (MinGW i686 and MSVC) with common controls
// (ListView), standard dialogs (GetOpenFileName/SHBrowseForFolder) and GDI
// DIB rendering through SetDIBitsToDevice.

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <objbase.h>
#include <shlobj.h>
#include <shellapi.h>

#include "sprite/EditorModel.h"
#include "sprite/Common.h"
#include "sprite/Fs.h"
#include "sprite/Image.h"
#include "sprite/Reconstructor.h"
#include "sprite/Version.h"
#include "sprite/UiText.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace uni2;

std::string makeFilter(const char* label, const char* pattern)
{
	std::string out = label;
	out.push_back('\0');
	out += pattern;
	out.push_back('\0');
	out += ui("All files (*.*)");
	out.push_back('\0');
	out += "*.*";
	out.push_back('\0');
	out.push_back('\0');
	return out;
}

const char* filterFor(const std::string& key)
{
	static const std::string pal = makeFilter(ui("UNI2 palettes (*.pal)"), "*.pal");
	static const std::string cg = makeFilter(ui("BMP Cutter3 (*.cg)"), "*.cg");
	static const std::string pat = makeFilter(ui("PAniDataFile (*.pat)"), "*.pat");
	static const std::string ha6 = makeFilter(ui("Hantei6DataFile (*.ha6)"), "*.ha6");
	static const std::string png = makeFilter(ui("PNG (*.png)"), "*.png");
	if (key == "pal") return pal.c_str();
	if (key == "cg") return cg.c_str();
	if (key == "pat") return pat.c_str();
	if (key == "ha6") return ha6.c_str();
	if (key == "png") return png.c_str();
	return png.c_str();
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

std::string windowText(HWND hwnd)
{
	char buffer[4096] = {};
	const int length = GetWindowTextA(hwnd, buffer, static_cast<int>(sizeof(buffer)));
	if (length <= 0)
		return std::string();
	return std::string(buffer, static_cast<size_t>(length));
}

const char* colorNamePt(BackgroundStyle style)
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

// Converts RGBA pixels to top-down BGRA bytes, compositing any remaining
// alpha over the dark canvas backdrop.
void toBgra(const RgbaImage& image, std::vector<uint8_t>& out, int backdropR = 26, int backdropG = 26, int backdropB = 34)
{
	out.resize(static_cast<size_t>(image.width) * static_cast<size_t>(image.height) * 4);
	const size_t count = static_cast<size_t>(image.width) * static_cast<size_t>(image.height);
	for (size_t i = 0; i < count; ++i)
	{
		const uint8_t* const s = image.pixels.data() + i * 4;
		const unsigned a = s[3];
		const unsigned inv = 255u - a;
		uint8_t* const d = out.data() + i * 4;
		d[0] = static_cast<uint8_t>((s[2] * a + static_cast<unsigned>(backdropB) * inv + 127u) / 255u);
		d[1] = static_cast<uint8_t>((s[1] * a + static_cast<unsigned>(backdropG) * inv + 127u) / 255u);
		d[2] = static_cast<uint8_t>((s[0] * a + static_cast<unsigned>(backdropR) * inv + 127u) / 255u);
		d[3] = 255;
	}
}

void fillBgraRect(std::vector<uint8_t>& buffer, int stride, int width, int height, int x, int y, int w, int h, uint8_t r, uint8_t g, uint8_t b)
{
	(void)stride;
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (x + w > width) w = width - x;
	if (y + h > height) h = height - y;
	for (int py = y; py < y + h; ++py)
	{
		uint8_t* const row = buffer.data() + (static_cast<size_t>(py) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4;
		for (int px = 0; px < w; ++px)
		{
			row[px * 4 + 0] = b;
			row[px * 4 + 1] = g;
			row[px * 4 + 2] = r;
			row[px * 4 + 3] = 255;
		}
	}
}

bool pickFile(HWND owner, const std::string& title, const char* filter, std::string& value, bool save)
{
	char buffer[4096] = {};
	if (!value.empty())
		std::snprintf(buffer, sizeof(buffer), "%s", value.c_str());
	OPENFILENAMEA ofn = {};
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = owner;
	ofn.lpstrFilter = filter;
	ofn.lpstrFile = buffer;
	ofn.nMaxFile = static_cast<DWORD>(sizeof(buffer));
	ofn.lpstrTitle = title.c_str();
	ofn.lpstrDefExt = "png";
	ofn.Flags = (save ? (OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY)
		: (OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY)) | OFN_NOCHANGEDIR;
	const BOOL ok = save ? GetSaveFileNameA(&ofn) : GetOpenFileNameA(&ofn);
	if (!ok)
		return false;
	value = buffer;
	return true;
}

bool pickFolder(HWND owner, const std::string& title, std::string& value)
{
	BROWSEINFOA info = {};
	info.hwndOwner = owner;
	info.lpszTitle = title.c_str();
	info.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
	PIDLIST_ABSOLUTE pidl = SHBrowseForFolderA(&info);
	if (pidl == nullptr)
		return false;
	char path[MAX_PATH] = {};
	const bool ok = SHGetPathFromIDListA(pidl, path) != FALSE;
	CoTaskMemFree(pidl);
	if (ok)
		value = path;
	return ok;
}

// ---------------------------------------------------------------- forms
enum FieldKind
{
	FieldText,
	FieldFolder,
	FieldOpenFile,
	FieldCheckbox
};

struct FormField
{
	std::string label;
	std::string value;
	FieldKind kind = FieldText;
	std::string filter;
	bool checked = false;
};

struct FormState
{
	std::vector<FormField>* fields = nullptr;
	std::vector<HWND> controls;
	std::vector<int> required;
	std::string note;
	bool done = false;
	bool accepted = false;
	HWND dlg = nullptr;
	int width = 800;
};

LRESULT CALLBACK formProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	FormState* state = reinterpret_cast<FormState*>(GetWindowLongPtrA(hwnd, GWLP_USERDATA));
	switch (msg)
	{
	case WM_CREATE:
	{
		CREATESTRUCTA* const cs = reinterpret_cast<CREATESTRUCTA*>(lParam);
		state = static_cast<FormState*>(cs->lpCreateParams);
		SetWindowLongPtrA(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
		state->dlg = hwnd;
		const size_t count = state->fields->size();
		state->controls.assign(count, nullptr);
		HFONT const font = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
		const int width = state->width;
		const int margin = 12;
		const int labelWidth = 218;
		const int fieldX = margin + labelWidth + 4;
		const int browseWidth = 86;
		const int editRight = width - margin - browseWidth - 8;
		const int editWidth = editRight - fieldX;
		int y = 14;
		for (size_t i = 0; i < count; ++i)
		{
			const FormField& field = (*state->fields)[i];
			if (field.kind == FieldCheckbox)
			{
				HWND const control = CreateWindowExA(0, "BUTTON", field.label.c_str(),
					WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | WS_TABSTOP,
					margin, y, width - margin * 2, 22, hwnd,
					reinterpret_cast<HMENU>(static_cast<INT_PTR>(4000 + static_cast<int>(i))), cs->hInstance, nullptr);
				if (field.checked)
					Button_SetCheck(control, BST_CHECKED);
				SendMessageA(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
				state->controls[i] = control;
				y += 28;
			}
			else
			{
				HWND const label = CreateWindowExA(0, "STATIC", field.label.c_str(),
					WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX,
					margin, y + 3, labelWidth, 20, hwnd, nullptr, cs->hInstance, nullptr);
				SendMessageA(label, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
				HWND const edit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", field.value.c_str(),
					WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | WS_TABSTOP,
					fieldX, y, editWidth, 22, hwnd,
					reinterpret_cast<HMENU>(static_cast<INT_PTR>(2000 + static_cast<int>(i))), cs->hInstance, nullptr);
				SendMessageA(edit, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
				state->controls[i] = edit;
				if (field.kind != FieldText)
				{
					HWND const browse = CreateWindowExA(0, "BUTTON",
						field.kind == FieldFolder ? ui("Folder...") : ui("File..."),
						WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP,
						editRight + 8, y, browseWidth, 22, hwnd,
						reinterpret_cast<HMENU>(static_cast<INT_PTR>(3000 + static_cast<int>(i))), cs->hInstance, nullptr);
					SendMessageA(browse, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
				}
				y += 30;
			}
		}
		if (!state->note.empty())
		{
			HWND const note = CreateWindowExA(0, "STATIC", state->note.c_str(),
				WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX,
				margin, y + 4, width - margin * 2, 36, hwnd, nullptr, cs->hInstance, nullptr);
			SendMessageA(note, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
			y += 44;
		}
		RECT rc = {};
		GetClientRect(hwnd, &rc);
		const int buttonY = rc.bottom - 38;
		HWND const ok = CreateWindowExA(0, "BUTTON", "OK",
			WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON | WS_TABSTOP,
			width - margin - 100 - 8 - 100, buttonY, 100, 26, hwnd,
			reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDOK)), cs->hInstance, nullptr);
		SendMessageA(ok, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
		HWND const cancel = CreateWindowExA(0, "BUTTON", ui("Cancel"),
			WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP,
			width - margin - 100, buttonY, 100, 26, hwnd,
			reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDCANCEL)), cs->hInstance, nullptr);
		SendMessageA(cancel, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
		return 0;
	}
	case WM_COMMAND:
	{
		if (state == nullptr)
			break;
		const int id = LOWORD(wParam);
		if (id == IDOK)
		{
			for (int index : state->required)
			{
				if (index < 0 || static_cast<size_t>(index) >= state->controls.size())
					continue;
				if (trim(windowText(state->controls[static_cast<size_t>(index)])).empty())
				{
					MessageBoxA(hwnd, ui("Fill in all required fields."), ui("Required fields"), MB_OK | MB_ICONWARNING);
					SetFocus(state->controls[static_cast<size_t>(index)]);
					return 0;
				}
			}
			for (size_t i = 0; i < state->controls.size(); ++i)
			{
				FormField& field = (*state->fields)[i];
				if (field.kind == FieldCheckbox)
					field.checked = Button_GetCheck(state->controls[i]) == BST_CHECKED;
				else
					field.value = trim(windowText(state->controls[i]));
			}
			state->accepted = true;
			state->done = true;
			DestroyWindow(hwnd);
			return 0;
		}
		if (id == IDCANCEL)
		{
			state->done = true;
			DestroyWindow(hwnd);
			return 0;
		}
		if (id >= 3000 && id < 4000)
		{
			const int index = id - 3000;
			if (index >= 0 && static_cast<size_t>(index) < state->controls.size())
			{
				const FormField& field = (*state->fields)[static_cast<size_t>(index)];
				HWND const edit = state->controls[static_cast<size_t>(index)];
				std::string value = trim(windowText(edit));
				bool picked = false;
				if (field.kind == FieldFolder)
					picked = pickFolder(hwnd, ui("Choose ") + field.label, value);
				else if (field.kind == FieldOpenFile)
					picked = pickFile(hwnd, ui("Choose ") + field.label, filterFor(field.filter), value, false);
				if (picked)
					SetWindowTextA(edit, value.c_str());
			}
			return 0;
		}
		return 0;
	}
	case WM_CLOSE:
		if (state != nullptr)
			state->done = true;
		DestroyWindow(hwnd);
		return 0;
	case WM_CTLCOLORSTATIC:
		SetBkMode(reinterpret_cast<HDC>(wParam), TRANSPARENT);
		return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));
	case WM_DESTROY:
		return 0;
	default:
		break;
	}
	return DefWindowProcA(hwnd, msg, wParam, lParam);
}

bool showForm(HWND owner, const std::string& title, const std::string& okLabel, const std::string& note,
	std::vector<FormField>& fields, const std::vector<int>& required)
{
	HINSTANCE const instance = GetModuleHandleA(nullptr);
	static bool registered = false;
	if (!registered)
	{
		WNDCLASSEXA wc = {};
		wc.cbSize = sizeof(wc);
		wc.lpfnWndProc = formProc;
		wc.hInstance = instance;
		wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
		wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
		wc.lpszClassName = "Uni2FormDialog";
		if (!RegisterClassExA(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
			return false;
		registered = true;
	}

	FormState state;
	state.fields = &fields;
	state.required = required;
	state.note = note;
	state.width = 820;
	int height = 14;
	for (const FormField& field : fields)
		height += field.kind == FieldCheckbox ? 28 : 30;
	if (!note.empty())
		height += 44;
	height += 52;

	RECT ownerRect = {};
	GetWindowRect(owner, &ownerRect);
	int x = ownerRect.left + ((ownerRect.right - ownerRect.left) - state.width) / 2;
	int y = ownerRect.top + ((ownerRect.bottom - ownerRect.top) - height) / 2;
	if (x < 0) x = 0;
	if (y < 0) y = 0;

	HWND const dlg = CreateWindowExA(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, "Uni2FormDialog",
		title.c_str(), WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
		x, y, state.width, height, owner, nullptr, instance, &state);
	if (dlg == nullptr)
		return false;

	// Replace the generic OK caption with the action-specific label.
	if (HWND const ok = GetDlgItem(dlg, IDOK))
		SetWindowTextA(ok, okLabel.c_str());
	if (HWND const first = GetDlgItem(dlg, 2000))
		SetFocus(first);

	EnableWindow(owner, FALSE);
	MSG msg = {};
	while (!state.done)
	{
		const BOOL got = GetMessageA(&msg, nullptr, 0, 0);
		if (got <= 0)
			break;
		if (!IsDialogMessageA(dlg, &msg))
		{
			TranslateMessage(&msg);
			DispatchMessageA(&msg);
		}
	}
	EnableWindow(owner, TRUE);
	SetForegroundWindow(owner);
	if (IsWindow(dlg))
		DestroyWindow(dlg);
	return state.accepted;
}

// ---------------------------------------------------------------- app
enum
{
	ID_NEW = 100,
	ID_OPEN,
	ID_EXTRACT,
	ID_SAVE,
	ID_EXIT,
	ID_UNDO,
	ID_REDO,
	ID_REVERT,
	ID_IMPORT_INDEXED,
	ID_IMPORT_RGBA,
	ID_EXPORT_PNG,
	ID_OPEN_EXTERNAL,
	ID_IMPORT_EXTERNAL,
	ID_ZOOM_IN,
	ID_ZOOM_OUT,
	ID_ZOOM_1,
	ID_NEXT,
	ID_PREV,
	ID_COMPARE,
	ID_BG_COMBO,
	ID_BUILD,
	ID_INSTALL,
	ID_VALIDATE,
	ID_PALETTE_CHOOSE,
	ID_PALETTE_RESET,
	ID_SEARCH_EDIT,
	ID_ONLY_MODIFIED,
	ID_LISTVIEW,
	ID_CANVAS,
	ID_PALETTE_AREA
};

struct Win32Editor;

Win32Editor* g_app = nullptr;

struct Win32Editor
{
	EditorModel model;
	HINSTANCE instance = nullptr;
	HWND window = nullptr;
	HACCEL accel = nullptr;

	// Toolbar and panels.
	struct ToolItem { HWND hwnd; int width; bool gapAfter; };
	std::vector<ToolItem> toolItems;
	HWND filterLabel = nullptr;
	HWND searchEdit = nullptr;
	HWND onlyModifiedCheck = nullptr;
	HWND listView = nullptr;
	HIMAGELIST imageList = nullptr;
	HWND canvas = nullptr;
	HWND paletteArea = nullptr;
	HWND inspectorTitle = nullptr;
	HWND detailsLabel = nullptr;
	HWND paletteTitle = nullptr;
	HWND brushLabel = nullptr;
	HWND helpLabel = nullptr;
	HWND externalLabel = nullptr;
	HWND saveButton = nullptr;
	HWND paletteButton = nullptr;
	HWND buildButton = nullptr;
	HWND installButton = nullptr;
	HWND zoomLabel = nullptr;
	HWND compareCheck = nullptr;
	HWND bgCombo = nullptr;
	HWND statusLabel = nullptr;

	// UI state.
	bool syncing = false;
	bool compare = false;
	bool dragging = false;
	int dragX = 0;
	int dragY = 0;
	std::string externalPath;

	// Canvas cache and scrolling.
	std::vector<uint8_t> canvasBits;
	int canvasW = 0;
	int canvasH = 0;
	int scrollX = 0;
	int scrollY = 0;
	bool cacheValid = false;
	int cacheRev = -1;
	int cacheId = -2;
	int cacheZoom = -1;
	int cacheCompare = -1;
	int cacheBg = -1;

	// Palette buffer (224x224 BGRA).
	std::vector<uint8_t> paletteBits;

	// -------------------------------------------------------------- info
	void setStatus(const std::string& text)
	{
		if (statusLabel != nullptr)
			SetWindowTextA(statusLabel, text.c_str());
	}

	void showError(const std::string& title, const std::string& message)
	{
		MessageBoxA(window, message.c_str(), title.c_str(), MB_OK | MB_ICONERROR);
	}

	void showInfo(const std::string& title, const std::string& message)
	{
		MessageBoxA(window, message.c_str(), title.c_str(), MB_OK | MB_ICONINFORMATION);
	}

	void updateTitle()
	{
		if (!model.isOpen())
		{
			SetWindowTextA(window, "Uni2-ModSprites-Addon");
			return;
		}
		std::string title = ui("Uni2-ModSprites-Addon - ") + model.project().name;
		if (model.hasUnsavedChanges() || model.isSavedModified())
			title += " *";
		SetWindowTextA(window, title.c_str());
	}

	void updateZoomLabel()
	{
		if (zoomLabel != nullptr)
		{
			const std::string text = ui("Zoom: ") + std::to_string(model.zoom()) + "x";
			SetWindowTextA(zoomLabel, text.c_str());
		}
	}

	void syncCompare()
	{
		if (compareCheck != nullptr)
			SendMessageA(compareCheck, BM_SETCHECK, compare ? BST_CHECKED : BST_UNCHECKED, 0);
		if (HMENU const menu = GetMenu(window))
			CheckMenuItem(menu, ID_COMPARE, MF_BYCOMMAND | (compare ? MF_CHECKED : MF_UNCHECKED));
	}

	bool confirmDiscard()
	{
		if (!model.hasUnsavedChanges())
			return true;
		const int response = MessageBoxA(window,
			ui("The selected sprite has unsaved changes.\n\nSave before continuing? If you discard, the current painting will be lost."),
			ui("Unsaved changes"), MB_YESNOCANCEL | MB_ICONQUESTION);
		if (response == IDYES)
		{
			std::string error;
			if (!model.save(&error))
			{
				showError(ui("Could not save"), error);
				return false;
			}
			return true;
		}
		return response == IDNO;
	}

	// ----------------------------------------------------------- renders
	HWND addToolControl(HWND control, int width, bool gapAfter)
	{
		toolItems.push_back(ToolItem{ control, width, gapAfter });
		return control;
	}

	HWND createButton(const char* text, int id, DWORD extraStyle = 0)
	{
		HFONT const font = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
		HWND const control = CreateWindowExA(0, "BUTTON", text,
			WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP | extraStyle,
			0, 0, 10, 10, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance, nullptr);
		SendMessageA(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
		return control;
	}

	HWND createStatic(const char* text, int id, DWORD extraStyle = 0)
	{
		HFONT const font = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
		HWND const control = CreateWindowExA(0, "STATIC", text,
			WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX | extraStyle,
			0, 0, 10, 10, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance, nullptr);
		SendMessageA(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
		return control;
	}

	void onZoomChanged(int delta)
	{
		model.setZoom(model.zoom() + delta);
		refreshView();
	}

	void buildUi()
	{
		HFONT const font = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));

		// Toolbar controls are stored in visual order and laid out on resize.
		addToolControl(createButton(ui("New"), ID_NEW), 56, false);
		addToolControl(createButton(ui("Open"), ID_OPEN), 58, false);
		addToolControl(createButton(ui("Save"), ID_SAVE), 60, true);
		addToolControl(createButton(ui("Undo"), ID_UNDO), 70, false);
		addToolControl(createButton(ui("Redo"), ID_REDO), 66, false);
		addToolControl(createButton(ui("Revert"), ID_REVERT), 68, false);
		addToolControl(createButton(ui("Import PNG"), ID_IMPORT_INDEXED), 92, false);
		addToolControl(createButton(ui("External editor"), ID_OPEN_EXTERNAL), 98, false);
		addToolControl(createButton(ui("Import external"), ID_IMPORT_EXTERNAL), 108, true);
		addToolControl(createButton("-", ID_ZOOM_OUT), 28, false);
		zoomLabel = createStatic(ui("Zoom: 3x"), 0, SS_CENTER);
		addToolControl(zoomLabel, 62, false);
		addToolControl(createButton("+", ID_ZOOM_IN), 28, false);
		compareCheck = CreateWindowExA(0, "BUTTON", ui("Compare"),
			WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | WS_TABSTOP,
			0, 0, 10, 10, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_COMPARE)), instance, nullptr);
		SendMessageA(compareCheck, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
		addToolControl(compareCheck, 80, false);
		bgCombo = CreateWindowExA(0, "COMBOBOX", "",
			WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
			0, 0, 10, 120, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_BG_COMBO)), instance, nullptr);
		SendMessageA(bgCombo, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
		SendMessageA(bgCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(static_cast<const char*>(ui("Background: Checker"))));
		SendMessageA(bgCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(static_cast<const char*>(ui("Background: Transparent"))));
		SendMessageA(bgCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(static_cast<const char*>(ui("Background: Dark"))));
		SendMessageA(bgCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(static_cast<const char*>(ui("Background: Light"))));
		SendMessageA(bgCombo, CB_SETCURSEL, 0, 0);
		addToolControl(bgCombo, 142, true);
		addToolControl(createButton(ui("Build package"), ID_BUILD), 108, false);
		addToolControl(createButton(ui("Validate"), ID_VALIDATE), 62, false);

		// Left: filter, sprite list.
		filterLabel = createStatic(ui("Filter:"), 0);
		searchEdit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "",
			WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | WS_TABSTOP,
			0, 0, 10, 10, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_SEARCH_EDIT)), instance, nullptr);
		SendMessageA(searchEdit, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
		onlyModifiedCheck = CreateWindowExA(0, "BUTTON", ui("Only modified sprites"),
			WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | WS_TABSTOP,
			0, 0, 10, 10, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_ONLY_MODIFIED)), instance, nullptr);
		SendMessageA(onlyModifiedCheck, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);

		listView = CreateWindowExA(WS_EX_CLIENTEDGE, "SysListView32", "",
			WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_NOSORTHEADER | WS_TABSTOP,
			0, 0, 10, 10, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_LISTVIEW)), instance, nullptr);
		SendMessageA(listView, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
		DWORD exStyle = LVS_EX_FULLROWSELECT;
#ifdef LVS_EX_DOUBLEBUFFER
		exStyle |= LVS_EX_DOUBLEBUFFER;
#endif
		ListView_SetExtendedListViewStyle(listView, exStyle);
		imageList = ImageList_Create(40, 32, ILC_COLOR32, 1, 1);
		if (imageList != nullptr)
			ListView_SetImageList(listView, imageList, LVSIL_SMALL);

		struct Column { const char* title; int width; };
		const Column columns[] = {
			{ "Sprite", 196 }, { ui("Dimensions"), 68 }, { ui("Format"), 54 }, { ui("Palette"), 82 },
			{ "Frames", 50 }, { ui("Animations"), 60 }, { "Status", 74 }
		};
		for (int i = 0; i < 7; ++i)
		{
			LVCOLUMNA column = {};
			column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
			column.cx = columns[i].width;
			column.pszText = const_cast<char*>(columns[i].title);
			column.iSubItem = i;
			ListView_InsertColumn(listView, i, &column);
		}

		// Center: canvas window.
		canvas = CreateWindowExA(0, "Uni2CanvasWindow", "",
			WS_CHILD | WS_VISIBLE | WS_HSCROLL | WS_VSCROLL | WS_TABSTOP,
			0, 0, 10, 10, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_CANVAS)), instance, nullptr);

		// Right: inspector and palette.
		inspectorTitle = createStatic(ui("Sprite inspector"), 0);
		detailsLabel = createStatic(ui("No project open."), 0);
		paletteTitle = createStatic(ui("Active palette - click to choose the brush index"), 0);
		paletteArea = CreateWindowExA(0, "Uni2PaletteWindow", "",
			WS_CHILD | WS_VISIBLE | WS_BORDER,
			0, 0, 10, 10, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_PALETTE_AREA)), instance, nullptr);
		brushLabel = createStatic(ui("Brush: -"), 0);
		helpLabel = createStatic(
			std::string(ui("Paint with the left button (drag for a line).\n") +
			ui("Right button picks the index under the cursor.\n") +
			ui("Index 0 is always transparent. Save before building the package.\n") +
			ui("Page Up/Page Down switch sprites; Ctrl+Z/Ctrl+Y undo/redo.")).c_str(), 0);
		externalLabel = createStatic("", 0);
		saveButton = createButton(ui("Save sprite to project"), ID_SAVE);
		paletteButton = createButton(ui("Choose .pal palette..."), ID_PALETTE_CHOOSE);
		buildButton = createButton(ui("Build variation package..."), ID_BUILD);
		installButton = createButton(ui("Install package into UNI2-IM..."), ID_INSTALL);
		statusLabel = createStatic(ui("Ready. Create or open a project to start."), 0, SS_SUNKEN);
	}

	void buildMenus()
	{
		HMENU const bar = CreateMenu();
		HMENU menu = CreatePopupMenu();
		AppendMenuA(menu, MF_STRING, ID_NEW, ui("&New project...\tCtrl+N"));
		AppendMenuA(menu, MF_STRING, ID_OPEN, ui("&Open project...\tCtrl+O"));
		AppendMenuA(menu, MF_STRING, ID_EXTRACT, ui("&Extract all sprites"));
		AppendMenuA(menu, MF_STRING, ID_SAVE, ui("&Save sprite\tCtrl+S"));
		AppendMenuA(menu, MF_SEPARATOR, 0, nullptr);
		AppendMenuA(menu, MF_STRING, ID_EXIT, ui("E&xit"));
		AppendMenuA(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(menu), ui("&Project"));

		menu = CreatePopupMenu();
		AppendMenuA(menu, MF_STRING, ID_UNDO, ui("&Undo\tCtrl+Z"));
		AppendMenuA(menu, MF_STRING, ID_REDO, ui("Re&do\tCtrl+Y"));
		AppendMenuA(menu, MF_SEPARATOR, 0, nullptr);
		AppendMenuA(menu, MF_STRING, ID_REVERT, ui("&Revert sprite to original"));
		AppendMenuA(menu, MF_STRING, ID_IMPORT_INDEXED, ui("Import &indexed PNG..."));
		AppendMenuA(menu, MF_STRING, ID_IMPORT_RGBA, ui("Import &RGBA PNG (exact mapping)..."));
		AppendMenuA(menu, MF_STRING, ID_EXPORT_PNG, ui("&Export working indexed PNG..."));
		AppendMenuA(menu, MF_SEPARATOR, 0, nullptr);
		AppendMenuA(menu, MF_STRING, ID_OPEN_EXTERNAL, ui("Open in &external editor"));
		AppendMenuA(menu, MF_STRING, ID_IMPORT_EXTERNAL, ui("&Import external changes"));
		AppendMenuA(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(menu), ui("&Edit"));

		menu = CreatePopupMenu();
		AppendMenuA(menu, MF_STRING, ID_ZOOM_IN, ui("Zoom +"));
		AppendMenuA(menu, MF_STRING, ID_ZOOM_OUT, ui("Zoom -"));
		AppendMenuA(menu, MF_STRING, ID_ZOOM_1, ui("Actual size (1x)"));
		AppendMenuA(menu, MF_SEPARATOR, 0, nullptr);
		AppendMenuA(menu, MF_STRING, ID_COMPARE, ui("Compare original/edited"));
		AppendMenuA(menu, MF_STRING, ID_NEXT, ui("Next sprite\tPage Down"));
		AppendMenuA(menu, MF_STRING, ID_PREV, ui("Previous sprite\tPage Up"));
		AppendMenuA(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(menu), ui("&View"));

		menu = CreatePopupMenu();
		AppendMenuA(menu, MF_STRING, ID_PALETTE_CHOOSE, ui("Choose .pal for the project..."));
		AppendMenuA(menu, MF_STRING, ID_PALETTE_RESET, ui("Reset to stock/embedded palette"));
		AppendMenuA(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(menu), ui("&Palette"));

		menu = CreatePopupMenu();
		AppendMenuA(menu, MF_STRING, ID_VALIDATE, ui("Validate project and round-trip"));
		AppendMenuA(menu, MF_STRING, ID_BUILD, ui("Build variation package..."));
		AppendMenuA(menu, MF_STRING, ID_INSTALL, ui("Install package into UNI2-IM..."));
		AppendMenuA(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(menu), ui("&Variation"));

		SetMenu(window, bar);
		if (HMENU const fileMenu = GetSubMenu(bar, 0))
			SetMenuDefaultItem(fileMenu, ID_OPEN, FALSE);
	}

	void createAccelerators()
	{
		ACCEL entries[] = {
			{ FVIRTKEY | FCONTROL, 'N', ID_NEW },
			{ FVIRTKEY | FCONTROL, 'O', ID_OPEN },
			{ FVIRTKEY | FCONTROL, 'S', ID_SAVE },
			{ FVIRTKEY | FCONTROL, 'Z', ID_UNDO },
			{ FVIRTKEY | FCONTROL, 'Y', ID_REDO },
			{ FVIRTKEY, VK_PRIOR, ID_PREV },
			{ FVIRTKEY, VK_NEXT, ID_NEXT },
			{ FVIRTKEY | FCONTROL, VK_OEM_PLUS, ID_ZOOM_IN },
			{ FVIRTKEY | FCONTROL, VK_OEM_MINUS, ID_ZOOM_OUT },
			{ FVIRTKEY | FCONTROL, VK_ADD, ID_ZOOM_IN },
			{ FVIRTKEY | FCONTROL, VK_SUBTRACT, ID_ZOOM_OUT }
		};
		accel = CreateAcceleratorTableA(entries, static_cast<int>(sizeof(entries) / sizeof(entries[0])));
	}

	void layout(int width, int height)
	{
		if (width <= 0 || height <= 0)
			return;
		const int top = 44;
		const int leftX = 4;
		const int leftW = 380;
		const int rightW = 292;
		const int rightX = width - rightW - 4;
		const int canvasX = leftX + leftW + 6;
		const int canvasW = std::max(40, rightX - canvasX - 6);
		const int statusH = 24;
		const int bodyH = std::max(100, height - top - statusH);

		// Toolbar.
		int x = 8;
		for (const ToolItem& item : toolItems)
		{
			MoveWindow(item.hwnd, x, 6, item.width, 26, TRUE);
			x += item.width + 4;
			if (item.gapAfter)
				x += 8;
		}

		// Left panel.
		MoveWindow(filterLabel, leftX, top + 4, 46, 20, TRUE);
		MoveWindow(searchEdit, leftX + 46, top + 2, leftW - 46, 24, TRUE);
		MoveWindow(onlyModifiedCheck, leftX, top + 30, leftW, 22, TRUE);
		MoveWindow(listView, leftX, top + 56, leftW, std::max(40, bodyH - 56), TRUE);

		// Canvas.
		MoveWindow(canvas, canvasX, top, canvasW, bodyH, TRUE);

		// Right panel.
		const int rx = rightX + 6;
		const int rw = rightW - 12;
		int ry = top + 2;
		MoveWindow(inspectorTitle, rx, ry, rw, 20, TRUE); ry += 20;
		MoveWindow(detailsLabel, rx, ry, rw, 218, TRUE); ry += 222;
		MoveWindow(paletteTitle, rx, ry, rw, 18, TRUE); ry += 20;
		MoveWindow(paletteArea, rx, ry, 224, 224, TRUE); ry += 228;
		MoveWindow(brushLabel, rx, ry, rw, 18, TRUE); ry += 20;
		MoveWindow(helpLabel, rx, ry, rw, 48, TRUE); ry += 52;
		MoveWindow(externalLabel, rx, ry, rw, 28, TRUE); ry += 28;
		MoveWindow(saveButton, rx, ry, rw, 24, TRUE); ry += 28;
		MoveWindow(paletteButton, rx, ry, rw, 24, TRUE); ry += 28;
		MoveWindow(buildButton, rx, ry, rw, 24, TRUE); ry += 28;
		MoveWindow(installButton, rx, ry, rw, 24, TRUE);

		// Status bar.
		MoveWindow(statusLabel, 4, height - 22, width - 8, 20, TRUE);

		updateScrollBars();
	}

	// ------------------------------------------------------------ list
	void setSubItem(int row, int column, const std::string& text)
	{
		ListView_SetItemText(listView, row, column, const_cast<char*>(text.c_str()));
	}

	int addThumb(const RgbaImage& thumb)
	{
		if (imageList == nullptr || thumb.empty())
			return -1;
		BITMAPINFO bmi = {};
		bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		bmi.bmiHeader.biWidth = 40;
		bmi.bmiHeader.biHeight = -32;
		bmi.bmiHeader.biPlanes = 1;
		bmi.bmiHeader.biBitCount = 32;
		bmi.bmiHeader.biCompression = BI_RGB;
		void* bits = nullptr;
		HBITMAP const bitmap = CreateDIBSection(nullptr, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
		if (bitmap == nullptr || bits == nullptr)
			return -1;
		std::memset(bits, 0, 40 * 32 * 4);
		std::vector<uint8_t> bgra;
		toBgra(thumb, bgra);
		const int copyW = std::min(thumb.width, 40);
		const int copyH = std::min(thumb.height, 32);
		const int ox = (40 - copyW) / 2;
		const int oy = (32 - copyH) / 2;
		uint8_t* const dst = static_cast<uint8_t*>(bits);
		for (int y = 0; y < copyH; ++y)
		{
			const uint8_t* const srcRow = bgra.data() + static_cast<size_t>(y) * static_cast<size_t>(thumb.width) * 4;
			uint8_t* const dstRow = dst + (static_cast<size_t>(y + oy) * 40 + static_cast<size_t>(ox)) * 4;
			std::memcpy(dstRow, srcRow, static_cast<size_t>(copyW) * 4);
			for (int px = 0; px < copyW; ++px)
				dstRow[px * 4 + 3] = 255;
		}
		const int index = ImageList_Add(imageList, bitmap, nullptr);
		DeleteObject(bitmap);
		return index;
	}

	void refreshList()
	{
		if (listView == nullptr)
			return;
		syncing = true;
		ListView_DeleteAllItems(listView);
		if (imageList != nullptr)
			ImageList_RemoveAll(imageList);
		std::string title = "Sprites";
		if (model.isOpen())
		{
			const std::string paletteLabel = model.project().hasCustomPalette
				? model.project().customPaletteInfo.name : std::string("Stock");
			int row = 0;
			int selectedRow = -1;
			for (int id : model.visibleIds())
			{
				const SpriteEntry& entry = model.project().catalog.sprites[static_cast<size_t>(id)];
				RgbaImage thumb;
				std::string ignored;
				int imageIndex = -1;
				if (model.thumbnail(id, thumb, &ignored))
					imageIndex = addThumb(thumb);

				char text[512] = {};
				std::snprintf(text, sizeof(text), "%04d  %s%s", id, entry.name.c_str(),
					isModified(model.project(), id) ? " *" : "");
				std::set<uint32_t> sequences;
				std::set<std::pair<uint32_t, int>> frames;
				for (const SpriteUsage& usage : entry.usages)
				{
					sequences.insert(usage.sequenceId);
					frames.insert(std::make_pair(usage.sequenceId, usage.frameIndex));
				}
				const std::string dims = std::to_string(entry.width) + "x" + std::to_string(entry.height);
				const std::string format = entry.editable ? (std::to_string(entry.bpp) + "bpp") : ui("not edit.").str();
				const std::string palette = paletteLabel.substr(0, 18);
				const std::string frameText = std::to_string(frames.size());
				const std::string animText = std::to_string(sequences.size());
				const std::string status = isModified(model.project(), id) ? ui("* edited").str() : ui("original").str();

				LVITEMA item = {};
				item.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM;
				item.iItem = row;
				item.pszText = text;
				item.iImage = imageIndex;
				item.lParam = id;
				ListView_InsertItem(listView, &item);
				setSubItem(row, 1, dims);
				setSubItem(row, 2, format);
				setSubItem(row, 3, palette);
				setSubItem(row, 4, frameText);
				setSubItem(row, 5, animText);
				setSubItem(row, 6, status);
				if (id == model.selectedId())
					selectedRow = row;
				++row;
			}
			title = ui("Sprites (") + std::to_string(model.visibleIds().size()) + ui(" of ") +
				std::to_string(model.project().catalog.sprites.size()) + ")";
			if (selectedRow >= 0)
			{
				ListView_SetItemState(listView, selectedRow, LVIS_SELECTED | LVIS_FOCUSED,
					LVIS_SELECTED | LVIS_FOCUSED);
				ListView_EnsureVisible(listView, selectedRow, FALSE);
			}
		}
		LVCOLUMNA column = {};
		column.mask = LVCF_TEXT;
		column.pszText = const_cast<char*>(title.c_str());
		ListView_SetColumn(listView, 0, &column);
		syncing = false;
	}

	void selectRow(int id)
	{
		if (listView == nullptr)
			return;
		const bool wasSyncing = syncing;
		syncing = true;
		const int count = ListView_GetItemCount(listView);
		int found = -1;
		for (int i = 0; i < count; ++i)
		{
			LVITEMA item = {};
			item.mask = LVIF_PARAM;
			item.iItem = i;
			if (ListView_GetItem(listView, &item) && item.lParam == id)
			{
				found = i;
				break;
			}
		}
		if (found >= 0)
		{
			ListView_SetItemState(listView, found, LVIS_SELECTED | LVIS_FOCUSED,
				LVIS_SELECTED | LVIS_FOCUSED);
			ListView_EnsureVisible(listView, found, FALSE);
		}
		else if (id < 0)
		{
			ListView_SetItemState(listView, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
		}
		syncing = wasSyncing;
	}

	void onListSelection(const NMLISTVIEW* change)
	{
		if (syncing || change == nullptr)
			return;
		if ((change->uChanged & LVIF_STATE) == 0)
			return;
		if ((change->uNewState & LVIS_SELECTED) == 0)
			return;
		if ((change->uOldState & LVIS_SELECTED) != 0)
			return;
		const int id = static_cast<int>(change->lParam);
		if (id < 0 || id == model.selectedId())
			return;
		const int previous = model.selectedId();
		if (!confirmDiscard())
		{
			selectRow(previous);
			return;
		}
		std::string error;
		if (!model.selectSprite(id, &error))
		{
			showError(ui("Could not select the sprite"), error);
			selectRow(previous);
			return;
		}
		refreshList();
		refreshView();
		const SpriteEntry* const entry = model.selectedEntry();
		setStatus(ui("Sprite ") + std::to_string(id) + " (" + (entry != nullptr ? entry->name : std::string()) +
			ui(") selected. Zoom ") + std::to_string(model.zoom()) + ui("x; background ") + colorNamePt(model.background()) + ".");
	}

	// ----------------------------------------------------------- view
	void updateDetails()
	{
		if (!model.hasSelection())
		{
			SetWindowTextA(detailsLabel, model.isOpen()
				? ui("No sprite selected.\nAdjust the filter or choose an editable sprite in the list.")
				: ui("No project open.\nUse Project > New project or Open project."));
			SetWindowTextA(brushLabel, ui("Brush: -"));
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
		SetWindowTextA(detailsLabel, text.c_str());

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
		SetWindowTextA(brushLabel, brushText);

		if (!externalPath.empty())
			SetWindowTextA(externalLabel, (ui("External file: ") + externalPath).c_str());
		else
			SetWindowTextA(externalLabel, "");
	}

	void invalidateCanvasCache()
	{
		cacheValid = false;
	}

	void ensureCanvasImage()
	{
		if (!model.hasSelection())
		{
			canvasW = 0;
			canvasH = 0;
			canvasBits.clear();
			cacheValid = false;
			return;
		}
		const int compareKey = compare ? 1 : 0;
		const int bgKey = static_cast<int>(model.background());
		if (cacheValid && cacheRev == model.renderRevision() && cacheId == model.selectedId() &&
			cacheZoom == model.zoom() && cacheCompare == compareKey && cacheBg == bgKey)
			return;
		RgbaImage const image = compare ? model.renderComparison(model.zoom(), model.background())
			: model.renderWorking(model.zoom(), model.background());
		canvasW = image.width;
		canvasH = image.height;
		if (image.empty())
			canvasBits.clear();
		else
			toBgra(image, canvasBits);
		cacheRev = model.renderRevision();
		cacheId = model.selectedId();
		cacheZoom = model.zoom();
		cacheCompare = compareKey;
		cacheBg = bgKey;
		cacheValid = true;
	}

	void updateScrollBars()
	{
		if (canvas == nullptr)
			return;
		RECT rc = {};
		GetClientRect(canvas, &rc);
		const int cw = rc.right - rc.left;
		const int ch = rc.bottom - rc.top;
		int imgW = 0;
		int imgH = 0;
		if (model.hasSelection())
		{
			ensureCanvasImage();
			imgW = canvasW;
			imgH = canvasH;
		}
		scrollX = imgW > cw ? std::max(0, std::min(scrollX, imgW - std::max(cw, 1))) : 0;
		scrollY = imgH > ch ? std::max(0, std::min(scrollY, imgH - std::max(ch, 1))) : 0;
		auto setBar = [&](int bar, int pos, int page, int total)
		{
			SCROLLINFO info = {};
			info.cbSize = sizeof(info);
			info.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
			info.nMin = 0;
			info.nMax = std::max(0, total - 1);
			info.nPage = static_cast<UINT>(std::max(1, page));
			info.nPos = pos;
			SetScrollInfo(canvas, bar, &info, TRUE);
			ShowScrollBar(canvas, bar, total > page);
		};
		setBar(SB_HORZ, scrollX, cw, imgW);
		setBar(SB_VERT, scrollY, ch, imgH);
	}

	void refreshView()
	{
		updateTitle();
		updateZoomLabel();
		updateDetails();
		syncCompare();
		cacheValid = false;
		updateScrollBars();
		if (canvas != nullptr)
			InvalidateRect(canvas, nullptr, FALSE);
		if (paletteArea != nullptr)
			InvalidateRect(paletteArea, nullptr, FALSE);
	}

	void afterPaint()
	{
		updateTitle();
		updateDetails();
		if (canvas != nullptr)
			InvalidateRect(canvas, nullptr, FALSE);
	}

	// ------------------------------------------------------ canvas painting
	void paintCanvas(HDC target, const RECT& rc)
	{
		const int cw = std::max(1, static_cast<int>(rc.right - rc.left));
		const int ch = std::max(1, static_cast<int>(rc.bottom - rc.top));
		HDC const mem = CreateCompatibleDC(target);
		HBITMAP const bitmap = CreateCompatibleBitmap(target, cw, ch);
		HGDIOBJ const oldBitmap = SelectObject(mem, bitmap);

		// Backdrop.
		std::vector<uint8_t> backdrop(static_cast<size_t>(cw) * static_cast<size_t>(ch) * 4);
		for (size_t i = 0; i < static_cast<size_t>(cw) * static_cast<size_t>(ch); ++i)
		{
			uint8_t* const d = backdrop.data() + i * 4;
			d[0] = 30;
			d[1] = 26;
			d[2] = 26;
			d[3] = 255;
		}
		BITMAPINFO bmi = {};
		bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		bmi.bmiHeader.biWidth = cw;
		bmi.bmiHeader.biHeight = -ch;
		bmi.bmiHeader.biPlanes = 1;
		bmi.bmiHeader.biBitCount = 32;
		bmi.bmiHeader.biCompression = BI_RGB;
		SetDIBitsToDevice(mem, 0, 0, static_cast<DWORD>(cw), static_cast<DWORD>(ch),
			0, 0, 0, static_cast<UINT>(ch), backdrop.data(), &bmi, DIB_RGB_COLORS);

		if (model.hasSelection())
		{
			ensureCanvasImage();
			if (canvasW > 0 && canvasH > 0 && !canvasBits.empty())
			{
				BITMAPINFO imageInfo = {};
				imageInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
				imageInfo.bmiHeader.biWidth = canvasW;
				imageInfo.bmiHeader.biHeight = -canvasH;
				imageInfo.bmiHeader.biPlanes = 1;
				imageInfo.bmiHeader.biBitCount = 32;
				imageInfo.bmiHeader.biCompression = BI_RGB;
				SetDIBitsToDevice(mem, -scrollX, -scrollY, static_cast<DWORD>(canvasW), static_cast<DWORD>(canvasH),
					0, 0, 0, static_cast<UINT>(canvasH), canvasBits.data(), &imageInfo, DIB_RGB_COLORS);
				if (compare && canvasW > 0)
				{
					SetBkMode(mem, TRANSPARENT);
					SetTextColor(mem, RGB(255, 255, 255));
					const std::string originalLabel = ui("ORIGINAL");
					TextOutA(mem, 6, 6, originalLabel.c_str(), static_cast<int>(originalLabel.size()));
					const std::string editedLabel = ui("EDITED");
					TextOutA(mem, canvasW / 2 + 8, 6, editedLabel.c_str(), static_cast<int>(editedLabel.size()));
				}
			}
		}
		else
		{
			SetBkMode(mem, TRANSPARENT);
			SetTextColor(mem, RGB(170, 170, 180));
			const char* const message = model.isOpen() ? ui("Select a sprite in the list") : ui("Open or create a project");
			TextOutA(mem, 24, 24, message, static_cast<int>(std::strlen(message)));
		}

		BitBlt(target, 0, 0, cw, ch, mem, 0, 0, SRCCOPY);
		SelectObject(mem, oldBitmap);
		DeleteObject(bitmap);
		DeleteDC(mem);
	}

	void paintPalette(HDC target, const RECT& rc)
	{
		const int width = 224;
		const int height = 224;
		if (paletteBits.size() != static_cast<size_t>(width) * height * 4)
			paletteBits.assign(static_cast<size_t>(width) * height * 4, 0);
		fillBgraRect(paletteBits, 0, width, height, 0, 0, width, height, 20, 20, 26);
		if (model.isOpen())
		{
			const std::array<uint8_t, 1024> palette = model.activePalette();
			for (int i = 0; i < 256; ++i)
			{
				const int col = i % 16;
				const int row = i / 16;
				const int x = col * 14 + 1;
				const int y = row * 14 + 1;
				if (i == 0)
				{
					fillBgraRect(paletteBits, 0, width, height, x, y, 12, 12, 50, 50, 58);
					for (int k = 1; k < 11; ++k)
					{
						fillBgraRect(paletteBits, 0, width, height, x + k, y + k, 1, 1, 220, 64, 64);
						fillBgraRect(paletteBits, 0, width, height, x + 11 - k, y + k, 1, 1, 220, 64, 64);
					}
				}
				else
				{
					const size_t off = static_cast<size_t>(i) * 4;
					fillBgraRect(paletteBits, 0, width, height, x, y, 12, 12,
						palette[off + 0], palette[off + 1], palette[off + 2]);
				}
			}
			const int sel = model.brushIndex();
			const int col = sel % 16;
			const int row = sel / 16;
			const int bx = col * 14;
			const int by = row * 14;
			// Double outline: black outer, white inner.
			fillBgraRect(paletteBits, 0, width, height, bx, by, 14, 1, 0, 0, 0);
			fillBgraRect(paletteBits, 0, width, height, bx, by + 13, 14, 1, 0, 0, 0);
			fillBgraRect(paletteBits, 0, width, height, bx, by, 1, 14, 0, 0, 0);
			fillBgraRect(paletteBits, 0, width, height, bx + 13, by, 1, 14, 0, 0, 0);
			fillBgraRect(paletteBits, 0, width, height, bx + 1, by + 1, 12, 1, 255, 255, 255);
			fillBgraRect(paletteBits, 0, width, height, bx + 1, by + 12, 12, 1, 255, 255, 255);
			fillBgraRect(paletteBits, 0, width, height, bx + 1, by + 1, 1, 12, 255, 255, 255);
			fillBgraRect(paletteBits, 0, width, height, bx + 12, by + 1, 1, 12, 255, 255, 255);
		}
		BITMAPINFO info = {};
		info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		info.bmiHeader.biWidth = width;
		info.bmiHeader.biHeight = -height;
		info.bmiHeader.biPlanes = 1;
		info.bmiHeader.biBitCount = 32;
		info.bmiHeader.biCompression = BI_RGB;
		const int cw = static_cast<int>(rc.right - rc.left);
		const int ch = static_cast<int>(rc.bottom - rc.top);
		SetDIBitsToDevice(target, 0, 0, static_cast<DWORD>(std::min(width, std::max(1, cw))),
			static_cast<DWORD>(std::min(height, std::max(1, ch))),
			0, 0, 0, static_cast<UINT>(height), paletteBits.data(), &info, DIB_RGB_COLORS);
	}

	// ------------------------------------------------------------ canvas
	bool pixelFromClient(LPARAM lp, int& ix, int& iy) const
	{
		if (!model.hasSelection())
			return false;
		const int x = static_cast<int>(static_cast<short>(LOWORD(lp)));
		const int y = static_cast<int>(static_cast<short>(HIWORD(lp)));
		const int zoom = std::max(1, model.zoom());
		ix = (x + scrollX) / zoom;
		iy = (y + scrollY) / zoom;
		return true;
	}

	void onCanvasLeftDown(LPARAM lp)
	{
		if (!model.hasSelection() || compare)
			return;
		int ix = 0, iy = 0;
		if (!pixelFromClient(lp, ix, iy))
			return;
		dragX = ix;
		dragY = iy;
		dragging = true;
		SetCapture(canvas);
		if (model.paintPixel(ix, iy, static_cast<uint8_t>(model.brushIndex())))
			afterPaint();
	}

	void onCanvasMouseMove(WPARAM wParam, LPARAM lp)
	{
		if (!dragging || !model.hasSelection() || compare)
			return;
		if ((wParam & MK_LBUTTON) == 0)
			return;
		int ix = 0, iy = 0;
		if (!pixelFromClient(lp, ix, iy))
			return;
		if (model.paintLine(dragX, dragY, ix, iy, static_cast<uint8_t>(model.brushIndex())))
			afterPaint();
		dragX = ix;
		dragY = iy;
	}

	void onCanvasRightDown(LPARAM lp)
	{
		if (!model.hasSelection() || compare)
			return;
		int ix = 0, iy = 0;
		if (!pixelFromClient(lp, ix, iy))
			return;
		model.setBrushIndex(model.pickIndexAt(ix, iy));
		updateDetails();
		InvalidateRect(paletteArea, nullptr, FALSE);
	}

	void onCanvasScroll(int bar, WPARAM wParam)
	{
		if (!model.hasSelection())
			return;
		ensureCanvasImage();
		RECT rc = {};
		GetClientRect(canvas, &rc);
		const int page = bar == SB_HORZ ? static_cast<int>(rc.right - rc.left) : static_cast<int>(rc.bottom - rc.top);
		const int total = bar == SB_HORZ ? canvasW : canvasH;
		const int maxPos = std::max(0, total - page);
		int& pos = bar == SB_HORZ ? scrollX : scrollY;
		int next = pos;
		SCROLLINFO info = {};
		info.cbSize = sizeof(info);
		info.fMask = SIF_TRACKPOS;
		GetScrollInfo(canvas, bar, &info);
		switch (LOWORD(wParam))
		{
		case SB_LINELEFT: next = pos - 16; break;
		case SB_LINERIGHT: next = pos + 16; break;
		case SB_PAGELEFT: next = pos - std::max(16, page); break;
		case SB_PAGERIGHT: next = pos + std::max(16, page); break;
		case SB_THUMBTRACK:
		case SB_THUMBPOSITION: next = info.nTrackPos; break;
		case SB_LEFT: next = 0; break;
		case SB_RIGHT: next = maxPos; break;
		case SB_ENDSCROLL: return;
		default: break;
		}
		pos = std::max(0, std::min(maxPos, next));
		info.fMask = SIF_POS;
		info.nPos = pos;
		SetScrollInfo(canvas, bar, &info, TRUE);
		InvalidateRect(canvas, nullptr, FALSE);
	}

	void onCanvasWheel(WPARAM wParam)
	{
		if (!model.hasSelection())
			return;
		ensureCanvasImage();
		RECT rc = {};
		GetClientRect(canvas, &rc);
		const int page = static_cast<int>(rc.bottom - rc.top);
		const int maxPos = std::max(0, canvasH - page);
		const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
		scrollY = std::max(0, std::min(maxPos, scrollY - (delta / WHEEL_DELTA) * 3 * std::max(1, model.zoom())));
		SCROLLINFO info = {};
		info.cbSize = sizeof(info);
		info.fMask = SIF_POS;
		info.nPos = scrollY;
		SetScrollInfo(canvas, SB_VERT, &info, TRUE);
		InvalidateRect(canvas, nullptr, FALSE);
	}

	void onPaletteLeftDown(LPARAM lp)
	{
		if (!model.isOpen())
			return;
		const int x = static_cast<int>(static_cast<short>(LOWORD(lp)));
		const int y = static_cast<int>(static_cast<short>(HIWORD(lp)));
		const int col = x / 14;
		const int row = y / 14;
		if (col < 0 || col >= 16 || row < 0 || row >= 16)
			return;
		model.setBrushIndex(row * 16 + col);
		updateDetails();
		InvalidateRect(paletteArea, nullptr, FALSE);
	}

	// ------------------------------------------------------ project actions
	void newProject()
	{
		if (!confirmDiscard())
			return;
		std::vector<FormField> fields;
		fields.push_back(FormField{ ui("Project name:"), "", FieldText, "", false });
		fields.push_back(FormField{ ui("Project folder:"), "", FieldFolder, "", false });
		fields.push_back(FormField{ ui(".cg file (required):"), "", FieldOpenFile, "cg", false });
		fields.push_back(FormField{ ui("Stock .pal file (optional):"), "", FieldOpenFile, "pal", false });
		fields.push_back(FormField{ ui(".pat file (optional):"), "", FieldOpenFile, "pat", false });
		fields.push_back(FormField{ ui(".ha6 file (optional):"), "", FieldOpenFile, "ha6", false });
		fields.push_back(FormField{ ui("csel template .cg (optional):"), "", FieldOpenFile, "cg", false });
		fields.push_back(FormField{ ui("ava template .cg (optional):"), "", FieldOpenFile, "cg", false });
		fields.push_back(FormField{ ui("Custom .pal palette (optional):"), "", FieldOpenFile, "pal", false });
		fields.push_back(FormField{ ui("Extract all sprites immediately"), "", FieldCheckbox, "", true });
		const std::string note = ui("Generated layout: project.json, original/chrNNN.*, extracted/, edits/, palette/ and automation/.");
		const std::vector<int> required = { 0, 1, 2 };
		for (;;)
		{
			if (!showForm(window, ui("New sprite project"), ui("Create project"), note, fields, required))
				return;
			CreateProjectOptions options;
			options.name = fields[0].value;
			options.projectDir = fields[1].value;
			options.cgPath = fields[2].value;
			options.palPath = fields[3].value;
			options.patPath = fields[4].value;
			options.ha6Path = fields[5].value;
			options.cselCgPath = fields[6].value;
			options.avaCgPath = fields[7].value;
			options.palettePath = fields[8].value;
			std::string error;
			if (!model.create(options, fields[9].checked, &error))
			{
				showError(ui("Failed to create project"), error);
				continue;
			}
			break;
		}
		compare = false;
		syncCompare();
		refreshList();
		refreshView();
		setStatus(ui("Project created and sprites extracted. Select a sprite and paint with the left button; right button picks an index."));
	}

	void openProject()
	{
		if (!confirmDiscard())
			return;
		std::string dir;
		if (!pickFolder(window, ui("Open project folder (contains project.json)"), dir))
			return;
		std::string error;
		if (!model.open(dir, &error))
		{
			showError(ui("Could not open the project"), error);
			return;
		}
		compare = false;
		syncCompare();
		refreshList();
		refreshView();
		setStatus(ui("Project opened: ") + model.project().name + " (" + model.project().characterName + ").");
	}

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
		std::string path;
		if (!pickFile(window, acceptRgba ? ui("Import RGBA PNG (exact colour mapping)").str() : ui("Import 8-bit indexed PNG").str(),
			filterFor("png"), path, false))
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
		std::string error;
		char tempPath[MAX_PATH] = {};
		GetTempPathA(MAX_PATH, tempPath);
		const std::string tempDir = fs::join(std::string(tempPath), "Uni2-ModSprites-Addon-external");
		if (!fs::createDirectories(tempDir, &error))
		{
			showError(ui("External editor"), error);
			return;
		}
		char name[64] = {};
		std::snprintf(name, sizeof(name), "sprite_%04d.png", model.selectedId());
		externalPath = fs::join(tempDir, name);
		if (!savePngIndexed(externalPath, model.workingImage(), &error))
		{
			showError(ui("External editor"), error);
			return;
		}
		HINSTANCE const launched = ShellExecuteA(window, "open", externalPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
		if (reinterpret_cast<INT_PTR>(launched) <= 32)
		{
			showError(ui("External editor"), ui("Could not open the default external editor."));
			return;
		}
		setStatus(ui("Working PNG exported to ") + externalPath + ui(". Edit it in the external editor and use 'Import external changes'."));
		updateDetails();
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
		std::string path;
		if (!pickFile(window, ui("Export working sprite (indexed PNG)"), filterFor("png"), path, true))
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

	void choosePalette()
	{
		if (!model.isOpen())
			return;
		std::string path;
		if (!pickFile(window, ui("Choose palette (.pal) for the project"), filterFor("pal"), path, false))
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
		const std::string defaultId = EditorModel::makeVariantId(model.project().name);
		std::string displayDefault = model.project().name.empty() ? ui("New Variation").str() : model.project().name;
		if (displayDefault == model.project().characterName)
			displayDefault = ui("New ") + model.project().characterName;
		const std::string defaultOut = fs::join(fs::parent(model.project().root), "variants");
		const std::string defaultDescription = ui("Visual sprite variation for ") + model.project().characterName + ".";

		std::vector<FormField> fields;
		fields.push_back(FormField{ ui("Variation name:"), displayDefault, FieldText, "", false });
		fields.push_back(FormField{ ui("ID (slug):"), defaultId, FieldText, "", false });
		fields.push_back(FormField{ "Versao:", "1.0.0", FieldText, "", false });
		fields.push_back(FormField{ "Autor:", "Uni2-ModSprites-Addon", FieldText, "", false });
		fields.push_back(FormField{ "Descricao:", defaultDescription, FieldText, "", false });
		fields.push_back(FormField{ ui("Output folder:"), defaultOut, FieldFolder, "", false });
		fields.push_back(FormField{ ui("Alternative .pal palette (optional):"), "", FieldOpenFile, "pal", false });
		fields.push_back(FormField{ ui("Overwrite package already present in the same folder"), "", FieldCheckbox, "", false });
		const std::string note = ui("The compiled package includes the full rebuilt .cg, sprite metadata in manifest format 2 and the optional palette. No .ha6, gameplay or scripts are included.");
		const std::vector<int> required = { 0, 5 };
		VariantBuildResult result;
		for (;;)
		{
			if (!showForm(window, ui("Build visual variation package"), ui("Build package"), note, fields, required))
				return;
			VariantPackageOptions options;
			options.name = fields[0].value;
			options.id = fields[1].value.empty() ? EditorModel::makeVariantId(options.name) : fields[1].value;
			options.version = fields[2].value;
			options.author = fields[3].value;
			options.description = fields[4].value;
			options.outputRoot = fields[5].value;
			options.paletteOverride = fields[6].value;
			options.overwrite = fields[7].checked;
			std::string error;
			if (!model.buildPackage(options, result, &error))
			{
				showError(ui("Failed to build package"), error);
				continue;
			}
			break;
		}
		const std::string message = ui("Package: ") + result.packageDir + ui("\nSprites included: ") +
			std::to_string(result.spriteCount) + ui("\nPalette: ") + (result.paletteIncluded ? result.palettePath : ui("none").str()) +
			ui("\nCG: ") + std::to_string(result.cgSize) + ui(" bytes\nSHA-256: ") + result.cgSha256;
		showInfo(ui("Variation built and validated"), message);
		setStatus(ui("Package built and validated at ") + result.packageDir);
	}

	void installPackage()
	{
		std::vector<FormField> fields;
		fields.push_back(FormField{ ui("Package folder:"), "", FieldFolder, "", false });
		fields.push_back(FormField{ ui("UNI2-IM folder:"), "", FieldFolder, "", false });
		fields.push_back(FormField{ ui("Overwrite variation already installed with the same name"), "", FieldCheckbox, "", false });
		const std::string note = ui("Target: <UNI2-IM>/Packs/ModSprites/<Character>/<Variation name>/. The add-on reads it and generates Palettes/<Character>/<Variation name>.pal. In-game loading is handled by the Uni2-ModSprites-Addon UNI2-IM add-on.");
		const std::vector<int> required = { 0, 1 };
		std::string installed;
		for (;;)
		{
			if (!showForm(window, ui("Install package into UNI2-IM"), ui("Install"), note, fields, required))
				return;
			std::string error;
			if (!installVariantPackage(fields[0].value, fields[1].value, fields[2].checked, installed, &error))
			{
				showError(ui("Failed to install"), error);
				continue;
			}
			break;
		}
		if (!installed.empty())
		{
			showInfo(ui("Package installed"), ui("Variation installed at:\n") + installed +
				ui("\n\nEnable the Uni2-ModSprites-Addon add-on in UNI2-IM to load it into the game."));
			setStatus(ui("Package installed at ") + installed);
		}
	}

	void selectRelative(int delta)
	{
		if (!model.isOpen())
			return;
		if (!confirmDiscard())
		{
			selectRow(model.selectedId());
			return;
		}
		std::string error;
		if (!model.selectRelative(delta, &error))
		{
			setStatus(error.empty() ? ui("No visible sprite to select.") : error);
			return;
		}
		refreshList();
		refreshView();
		const SpriteEntry* const entry = model.selectedEntry();
		setStatus(ui("Sprite ") + std::to_string(model.selectedId()) + " (" + (entry != nullptr ? entry->name : std::string()) + ") selecionado.");
	}

	void onFilterChanged()
	{
		if (syncing || !model.isOpen())
			return;
		model.setFilter(trim(windowText(searchEdit)), Button_GetCheck(onlyModifiedCheck) == BST_CHECKED);
		refreshList();
	}

	void onBackgroundChanged()
	{
		const int sel = static_cast<int>(SendMessageA(bgCombo, CB_GETCURSEL, 0, 0));
		switch (sel)
		{
		case 0: model.setBackground(BackgroundStyle::Checker); break;
		case 1: model.setBackground(BackgroundStyle::Transparent); break;
		case 2: model.setBackground(BackgroundStyle::Dark); break;
		case 3: model.setBackground(BackgroundStyle::Light); break;
		default: return;
		}
		refreshView();
		setStatus(ui("Background: ").str() + colorNamePt(model.background()) + ".");
	}

	// ------------------------------------------------------------- window
	void onCommand(int id, int code)
	{
		if (id == ID_SEARCH_EDIT)
		{
			if (code == EN_CHANGE)
				onFilterChanged();
			return;
		}
		if (id == ID_ONLY_MODIFIED)
		{
			if (code == BN_CLICKED)
				onFilterChanged();
			return;
		}
		if (id == ID_BG_COMBO)
		{
			if (code == CBN_SELCHANGE)
				onBackgroundChanged();
			return;
		}
		switch (id)
		{
		case ID_NEW: newProject(); break;
		case ID_OPEN: openProject(); break;
		case ID_EXTRACT: extractAll(); break;
		case ID_SAVE: saveSprite(); break;
		case ID_EXIT: SendMessageA(window, WM_CLOSE, 0, 0); break;
		case ID_UNDO:
			if (model.undo())
			{
				updateTitle();
				updateDetails();
				cacheValid = false;
				InvalidateRect(canvas, nullptr, FALSE);
			}
			break;
		case ID_REDO:
			if (model.redo())
			{
				updateTitle();
				updateDetails();
				cacheValid = false;
				InvalidateRect(canvas, nullptr, FALSE);
			}
			break;
		case ID_REVERT: revertSprite(); break;
		case ID_IMPORT_INDEXED: importPng(false); break;
		case ID_IMPORT_RGBA: importPng(true); break;
		case ID_EXPORT_PNG: exportWorkingPng(); break;
		case ID_OPEN_EXTERNAL: openExternalEditor(); break;
		case ID_IMPORT_EXTERNAL: importExternalChanges(); break;
		case ID_ZOOM_IN: onZoomChanged(1); break;
		case ID_ZOOM_OUT: onZoomChanged(-1); break;
		case ID_ZOOM_1:
			model.setZoom(1);
			refreshView();
			break;
		case ID_NEXT: selectRelative(1); break;
		case ID_PREV: selectRelative(-1); break;
		case ID_COMPARE:
			compare = !compare;
			syncCompare();
			cacheValid = false;
			updateScrollBars();
			InvalidateRect(canvas, nullptr, FALSE);
			break;
		case ID_BUILD: buildPackage(); break;
		case ID_INSTALL: installPackage(); break;
		case ID_VALIDATE: validateProject(); break;
		case ID_PALETTE_CHOOSE: choosePalette(); break;
		case ID_PALETTE_RESET: resetPalette(); break;
		default: break;
		}
	}

	LRESULT handleMainMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
	{
		switch (msg)
		{
		case WM_SIZE:
			if (wParam != SIZE_MINIMIZED)
				layout(LOWORD(lParam), HIWORD(lParam));
			return 0;
		case WM_GETMINMAXINFO:
		{
			MINMAXINFO* const info = reinterpret_cast<MINMAXINFO*>(lParam);
			info->ptMinTrackSize.x = 1320;
			info->ptMinTrackSize.y = 860;
			return 0;
		}
		case WM_COMMAND:
			onCommand(LOWORD(wParam), HIWORD(wParam));
			return 0;
		case WM_NOTIFY:
		{
			NMHDR* const header = reinterpret_cast<NMHDR*>(lParam);
			if (header != nullptr && header->idFrom == ID_LISTVIEW && header->code == LVN_ITEMCHANGED)
				onListSelection(reinterpret_cast<const NMLISTVIEW*>(lParam));
			return 0;
		}
		case WM_CTLCOLORSTATIC:
			SetBkMode(reinterpret_cast<HDC>(wParam), TRANSPARENT);
			return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));
		case WM_SETFOCUS:
			if (canvas != nullptr)
				SetFocus(canvas);
			return 0;
		case WM_CLOSE:
			if (confirmDiscard())
				DestroyWindow(hwnd);
			return 0;
		case WM_DESTROY:
			PostQuitMessage(0);
			return 0;
		default:
			break;
		}
		return DefWindowProcA(hwnd, msg, wParam, lParam);
	}

	LRESULT handleCanvasMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
	{
		switch (msg)
		{
		case WM_PAINT:
		{
			PAINTSTRUCT ps = {};
			HDC const dc = BeginPaint(hwnd, &ps);
			RECT rc = {};
			GetClientRect(hwnd, &rc);
			if (rc.right > 0 && rc.bottom > 0)
				paintCanvas(dc, rc);
			EndPaint(hwnd, &ps);
			return 0;
		}
		case WM_LBUTTONDOWN:
			SetFocus(hwnd);
			onCanvasLeftDown(lParam);
			return 0;
		case WM_MOUSEMOVE:
			onCanvasMouseMove(wParam, lParam);
			return 0;
		case WM_LBUTTONUP:
			if (dragging)
			{
				dragging = false;
				if (GetCapture() == hwnd)
					ReleaseCapture();
			}
			return 0;
		case WM_CAPTURECHANGED:
			dragging = false;
			return 0;
		case WM_RBUTTONDOWN:
			onCanvasRightDown(lParam);
			return 0;
		case WM_HSCROLL:
			onCanvasScroll(SB_HORZ, wParam);
			return 0;
		case WM_VSCROLL:
			onCanvasScroll(SB_VERT, wParam);
			return 0;
		case WM_MOUSEWHEEL:
			onCanvasWheel(wParam);
			return 0;
		case WM_SIZE:
			updateScrollBars();
			InvalidateRect(hwnd, nullptr, FALSE);
			return 0;
		case WM_ERASEBKGND:
			return 1;
		default:
			break;
		}
		return DefWindowProcA(hwnd, msg, wParam, lParam);
	}

	LRESULT handlePaletteMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
	{
		switch (msg)
		{
		case WM_PAINT:
		{
			PAINTSTRUCT ps = {};
			HDC const dc = BeginPaint(hwnd, &ps);
			RECT rc = {};
			GetClientRect(hwnd, &rc);
			if (rc.right > 0 && rc.bottom > 0)
				paintPalette(dc, rc);
			EndPaint(hwnd, &ps);
			return 0;
		}
		case WM_LBUTTONDOWN:
			onPaletteLeftDown(lParam);
			return 0;
		case WM_ERASEBKGND:
			return 1;
		default:
			break;
		}
		return DefWindowProcA(hwnd, msg, wParam, lParam);
	}

	static LRESULT CALLBACK mainProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
	{
		if (msg == WM_NCCREATE)
		{
			CREATESTRUCTA* const cs = reinterpret_cast<CREATESTRUCTA*>(lParam);
			if (g_app != nullptr)
			{
				g_app->window = hwnd;
				g_app->instance = cs->hInstance;
			}
		}
		if (g_app != nullptr)
			return g_app->handleMainMessage(hwnd, msg, wParam, lParam);
		return DefWindowProcA(hwnd, msg, wParam, lParam);
	}

	static LRESULT CALLBACK canvasProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
	{
		if (g_app != nullptr)
			return g_app->handleCanvasMessage(hwnd, msg, wParam, lParam);
		return DefWindowProcA(hwnd, msg, wParam, lParam);
	}

	static LRESULT CALLBACK paletteProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
	{
		if (g_app != nullptr)
			return g_app->handlePaletteMessage(hwnd, msg, wParam, lParam);
		return DefWindowProcA(hwnd, msg, wParam, lParam);
	}

	bool registerClasses()
	{
		WNDCLASSEXA wc = {};
		wc.cbSize = sizeof(wc);
		wc.hInstance = instance;
		wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
		wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
		wc.lpszClassName = "Uni2MainWindow";
		wc.lpfnWndProc = mainProc;
		if (!RegisterClassExA(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
			return false;
		wc = {};
		wc.cbSize = sizeof(wc);
		wc.hInstance = instance;
		wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
		wc.hbrBackground = nullptr;
		wc.style = CS_DBLCLKS;
		wc.lpszClassName = "Uni2CanvasWindow";
		wc.lpfnWndProc = canvasProc;
		if (!RegisterClassExA(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
			return false;
		wc = {};
		wc.cbSize = sizeof(wc);
		wc.hInstance = instance;
		wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
		wc.hbrBackground = nullptr;
		wc.lpszClassName = "Uni2PaletteWindow";
		wc.lpfnWndProc = paletteProc;
		if (!RegisterClassExA(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
			return false;
		return true;
	}

	int run(HINSTANCE hinst, int showCmd, int argc, char** argv)
	{
		instance = hinst;
		g_app = this;
		if (!registerClasses())
			return 1;

		window = CreateWindowExA(0, "Uni2MainWindow", "Uni2-ModSprites-Addon",
			WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
			CW_USEDEFAULT, CW_USEDEFAULT, 1440, 900, nullptr, nullptr, instance, nullptr);
		if (window == nullptr)
			return 1;

		buildUi();
		buildMenus();
		createAccelerators();
		RECT rc = {};
		GetClientRect(window, &rc);
		layout(rc.right - rc.left, rc.bottom - rc.top);
		refreshList();
		refreshView();

		if (argc > 1 && argv[1] != nullptr)
		{
			const std::string arg = argv[1];
			if (fs::isDirectory(arg))
			{
				std::string error;
				if (model.open(arg, &error))
				{
					compare = false;
					syncCompare();
					refreshList();
					refreshView();
					setStatus(ui("Project opened: ") + model.project().name + ".");
				}
				else
				{
					showError(ui("Could not open the project"), error);
				}
			}
		}

		ShowWindow(window, showCmd);
		UpdateWindow(window);
		if (canvas != nullptr)
			SetFocus(canvas);

		MSG msg = {};
		while (GetMessageA(&msg, nullptr, 0, 0) > 0)
		{
			if (accel != nullptr && TranslateAcceleratorA(window, accel, &msg) != 0)
				continue;
			TranslateMessage(&msg);
			DispatchMessageA(&msg);
		}

		if (accel != nullptr)
			DestroyAcceleratorTable(accel);
		if (imageList != nullptr)
			ImageList_Destroy(imageList);
		g_app = nullptr;
		return static_cast<int>(msg.wParam);
	}
};

} // namespace

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow)
{
	INITCOMMONCONTROLSEX controls = {};
	controls.dwSize = sizeof(controls);
	controls.dwICC = ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES;
	InitCommonControlsEx(&controls);

	OleInitialize(nullptr);

	Win32Editor editor;
	const int result = editor.run(hInstance, nCmdShow, __argc, __argv);

	OleUninitialize();
	return result;
}
