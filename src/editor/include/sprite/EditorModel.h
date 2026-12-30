#pragma once

#include "sprite/Image.h"
#include "sprite/Project.h"
#include "sprite/Reconstructor.h"
#include "sprite/VariantPackage.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace uni2 {

const char* backgroundStyleName(BackgroundStyle style);

// Toolkit-independent editor state shared by the GTK 3 and Win32 frontends.
// Direct painting mutates the working index buffer in memory; changes become
// project edits only when save() (or an external import) succeeds.
class EditorModel
{
public:
	bool open(const std::string& projectRoot, std::string* error = nullptr);
	bool create(const CreateProjectOptions& options, bool extractSprites, std::string* error = nullptr);

	bool isOpen() const { return m_open; }
	Project& project() { return m_project; }
	const Project& project() const { return m_project; }

	int selectedId() const { return m_selected; }
	bool hasSelection() const { return m_selected >= 0 && m_selected < static_cast<int>(m_project.catalog.sprites.size()); }
	const SpriteEntry* selectedEntry() const;
	const IndexedImage& workingImage() const { return m_working; }
	const IndexedImage& originalImage() const { return m_original; }
	bool isSavedModified() const { return m_savedModified; }
	bool hasUnsavedChanges() const;
	bool selectSprite(int id, std::string* error = nullptr);
	bool selectRelative(int delta, std::string* error = nullptr);

	const std::vector<int>& visibleIds() const { return m_visibleIds; }
	void setFilter(const std::string& text, bool onlyModified);
	const std::string& filterText() const { return m_filter; }
	bool onlyModifiedFilter() const { return m_onlyModified; }
	void refreshVisible();

	bool paintPixel(int x, int y, uint8_t index);
	bool paintLine(int x0, int y0, int x1, int y1, uint8_t index);
	bool floodFill(int x, int y, uint8_t index);
	bool undo();
	bool redo();
	bool canUndo() const { return !m_undo.empty(); }
	bool canRedo() const { return !m_redo.empty(); }

	uint8_t pixelAt(int x, int y) const;
	int brushIndex() const { return m_brush; }
	void setBrushIndex(int index);
	int pickIndexAt(int x, int y) const;

	bool save(std::string* error = nullptr);
	bool revert(std::string* error = nullptr);
	bool importExternal(const std::string& pngPath, bool acceptRgba, ImportResult& result, std::string* error = nullptr);
	bool extractSprites(bool force, ExtractionReport& report, std::string* error = nullptr);
	bool buildPackage(const VariantPackageOptions& options, VariantBuildResult& result, std::string* error = nullptr);

	bool applyPalette(const std::string& palPath, std::string* error = nullptr);
	bool resetPalette(std::string* error = nullptr);
	std::array<uint8_t, 1024> activePalette() const;
	std::string activePaletteLabel() const;

	int zoom() const { return m_zoom; }
	void setZoom(int zoom);
	void zoomIn() { setZoom(m_zoom + 1); }
	void zoomOut() { setZoom(m_zoom - 1); }
	BackgroundStyle background() const { return m_background; }
	void setBackground(BackgroundStyle style) { m_background = style; }
	int renderRevision() const { return m_revision; }

	RgbaImage renderWorking(int scale, BackgroundStyle style) const;
	RgbaImage renderOriginal(int scale, BackgroundStyle style) const;
	RgbaImage renderComparison(int scale, BackgroundStyle style) const;
	// Small preview (max 40x32) on a checkerboard, cached per revision.
	bool thumbnail(int id, RgbaImage& out, std::string* error = nullptr);
	// Renders any indexed image with the active palette and background.
	RgbaImage renderIndexed(const IndexedImage& image, int scale, BackgroundStyle style) const;

	static std::string makeVariantId(const std::string& displayName);

private:
	bool attachLoaded(const std::string& root, bool extract, std::string* error);
	void clearHistory();
	void pushUndo();
	void touch();

	Project m_project;
	bool m_open = false;
	int m_selected = -1;
	IndexedImage m_working;
	IndexedImage m_original;
	// Working pixels as stored on disk (edits/sprites or extracted original);
	// used to distinguish unsaved in-memory paint from saved modifications.
	std::vector<uint8_t> m_savedIndices;
	bool m_savedModified = false;
	std::vector<int> m_visibleIds;
	std::string m_filter;
	bool m_onlyModified = false;
	std::vector<std::vector<uint8_t>> m_undo;
	std::vector<std::vector<uint8_t>> m_redo;
	int m_zoom = 3;
	BackgroundStyle m_background = BackgroundStyle::Checker;
	int m_brush = 1;
	int m_revision = 1;
	std::map<int, std::pair<int, RgbaImage>> m_thumbnails;
};

// Composes an RGBA sprite image onto a background style before scaling.
RgbaImage composeOnBackground(const RgbaImage& image, BackgroundStyle style);

} // namespace uni2
