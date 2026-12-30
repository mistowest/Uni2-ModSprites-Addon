#include "sprite/EditorModel.h"

#include "sprite/Common.h"
#include "sprite/Fs.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace uni2 {

const char* backgroundStyleName(BackgroundStyle style)
{
	switch (style)
	{
	case BackgroundStyle::Checker: return "checker";
	case BackgroundStyle::Transparent: return "transparent";
	case BackgroundStyle::Dark: return "dark";
	case BackgroundStyle::Light: return "light";
	}
	return "checker";
}

RgbaImage composeOnBackground(const RgbaImage& image, BackgroundStyle style)
{
	switch (style)
	{
	case BackgroundStyle::Checker:
		return compositeOnChecker(image, 8);
	case BackgroundStyle::Transparent:
		return image;
	case BackgroundStyle::Dark:
		return compositeOnColour(image, 22, 22, 27);
	case BackgroundStyle::Light:
		return compositeOnColour(image, 236, 236, 240);
	}
	return compositeOnChecker(image, 8);
}

const SpriteEntry* EditorModel::selectedEntry() const
{
	if (!hasSelection())
		return nullptr;
	return &m_project.catalog.sprites[static_cast<size_t>(m_selected)];
}

bool EditorModel::hasUnsavedChanges() const
{
	return m_open && hasSelection() && m_working.indices != m_savedIndices;
}

void EditorModel::refreshVisible()
{
	m_visibleIds.clear();
	if (!m_open)
		return;
	std::string needle = m_filter;
	std::transform(needle.begin(), needle.end(), needle.begin(),
		[](unsigned char c) { return static_cast<char>(std::tolower(c)); });

	for (const SpriteEntry& sprite : m_project.catalog.sprites)
	{
		if (m_onlyModified && !isModified(m_project, sprite.id))
			continue;
		if (!needle.empty())
		{
			std::string name = sprite.name;
			std::transform(name.begin(), name.end(), name.begin(),
				[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			const std::string idText = std::to_string(sprite.id);
			const std::string padded = (sprite.id < 10 ? "000" : sprite.id < 100 ? "00" : sprite.id < 1000 ? "0" : "") + idText;
			if (name.find(needle) == std::string::npos && idText.find(needle) == std::string::npos &&
				padded.find(needle) == std::string::npos)
				continue;
		}
		m_visibleIds.push_back(sprite.id);
	}
}

void EditorModel::setFilter(const std::string& text, bool onlyModified)
{
	m_filter = text;
	m_onlyModified = onlyModified;
	refreshVisible();
}

void EditorModel::clearHistory()
{
	m_undo.clear();
	m_redo.clear();
}

void EditorModel::pushUndo()
{
	m_undo.push_back(m_working.indices);
	if (m_undo.size() > 64)
		m_undo.erase(m_undo.begin());
	m_redo.clear();
}

void EditorModel::touch()
{
	++m_revision;
	m_thumbnails.clear();
}

bool EditorModel::attachLoaded(const std::string& root, bool extract, std::string* error)
{
	m_open = false;
	m_selected = -1;
	m_working = IndexedImage{};
	m_original = IndexedImage{};
	m_savedIndices.clear();
	m_savedModified = false;
	clearHistory();
	m_thumbnails.clear();

	Project project;
	std::string detail;
	if (!loadProject(root, project, &detail))
	{
		setError(error, "cannot open project: " + detail);
		return false;
	}
	if (extract)
	{
		ExtractionReport report;
		if (!extractAll(project, false, report, &detail))
		{
			setError(error, "cannot extract sprites: " + detail);
			return false;
		}
	}
	m_project = std::move(project);
	m_open = true;
	refreshVisible();

	int first = -1;
	for (const SpriteEntry& sprite : m_project.catalog.sprites)
	{
		if (sprite.editable)
		{
			first = sprite.id;
			break;
		}
	}
	if (first >= 0)
	{
		if (!selectSprite(first, &detail))
		{
			setError(error, "cannot load first sprite: " + detail);
			return false;
		}
	}
	return true;
}

bool EditorModel::open(const std::string& projectRoot, std::string* error)
{
	return attachLoaded(projectRoot, true, error);
}

bool EditorModel::create(const CreateProjectOptions& options, bool extractSprites, std::string* error)
{
	Project created;
	std::string detail;
	if (!createProject(options, created, &detail))
	{
		setError(error, detail);
		return false;
	}
	return attachLoaded(created.root, extractSprites, error);
}

bool EditorModel::selectSprite(int id, std::string* error)
{
	if (!m_open)
	{
		setError(error, "no project is open");
		return false;
	}
	if (id < 0 || static_cast<size_t>(id) >= m_project.catalog.sprites.size())
	{
		setError(error, "sprite id " + std::to_string(id) + " is out of range");
		return false;
	}
	if (!m_project.catalog.sprites[static_cast<size_t>(id)].editable)
	{
		setError(error, "sprite " + std::to_string(id) + " is not editable: " +
			m_project.catalog.sprites[static_cast<size_t>(id)].issue);
		return false;
	}

	IndexedImage working;
	IndexedImage original;
	bool modified = false;
	std::string detail;
	if (!loadWorkingSprite(m_project, id, working, modified, &detail) ||
		!loadOriginalSprite(m_project, id, original, &detail))
	{
		setError(error, detail);
		return false;
	}
	working.palette = workingPngPalette(m_project);
	original.palette = workingPngPalette(m_project);
	m_selected = id;
	m_working = std::move(working);
	m_original = std::move(original);
	m_savedIndices = m_working.indices;
	m_savedModified = modified;
	clearHistory();
	return true;
}

bool EditorModel::selectRelative(int delta, std::string* error)
{
	if (!m_open)
	{
		setError(error, "no project is open");
		return false;
	}
	if (m_visibleIds.empty())
		return false;
	auto it = std::find(m_visibleIds.begin(), m_visibleIds.end(), m_selected);
	int pos = it == m_visibleIds.end() ? (delta >= 0 ? 0 : static_cast<int>(m_visibleIds.size()) - 1)
		: static_cast<int>(std::distance(m_visibleIds.begin(), it));
	pos = std::max(0, std::min(static_cast<int>(m_visibleIds.size()) - 1, pos + delta));
	return selectSprite(m_visibleIds[static_cast<size_t>(pos)], error);
}

uint8_t EditorModel::pixelAt(int x, int y) const
{
	if (!hasSelection() || x < 0 || y < 0 || x >= m_working.width || y >= m_working.height)
		return 0;
	return m_working.indices[static_cast<size_t>(y) * static_cast<size_t>(m_working.width) + static_cast<size_t>(x)];
}

void EditorModel::setBrushIndex(int index)
{
	m_brush = std::max(0, std::min(255, index));
}

int EditorModel::pickIndexAt(int x, int y) const
{
	if (!hasSelection() || x < 0 || y < 0 || x >= m_working.width || y >= m_working.height)
		return m_brush;
	return m_working.indices[static_cast<size_t>(y) * static_cast<size_t>(m_working.width) + static_cast<size_t>(x)];
}

bool EditorModel::paintPixel(int x, int y, uint8_t index)
{
	if (!hasSelection() || x < 0 || y < 0 || x >= m_working.width || y >= m_working.height)
		return false;
	const size_t pos = static_cast<size_t>(y) * static_cast<size_t>(m_working.width) + static_cast<size_t>(x);
	if (m_working.indices[pos] == index)
		return false;
	pushUndo();
	m_working.indices[pos] = index;
	return true;
}

bool EditorModel::paintLine(int x0, int y0, int x1, int y1, uint8_t index)
{
	if (!hasSelection())
		return false;
	if (std::abs(x1 - x0) > 100000 || std::abs(y1 - y0) > 100000)
		return false;

	struct Point { int x; int y; };
	std::vector<Point> points;
	int dx = std::abs(x1 - x0);
	int sx = x0 < x1 ? 1 : -1;
	int dy = -std::abs(y1 - y0);
	int sy = y0 < y1 ? 1 : -1;
	int err = dx + dy;
	int x = x0;
	int y = y0;
	for (;;)
	{
		points.push_back(Point{ x, y });
		if (x == x1 && y == y1)
			break;
		const int e2 = 2 * err;
		if (e2 >= dy)
		{
			err += dy;
			x += sx;
		}
		if (e2 <= dx)
		{
			err += dx;
			y += sy;
		}
	}

	bool changed = false;
	for (const Point& p : points)
	{
		if (p.x < 0 || p.y < 0 || p.x >= m_working.width || p.y >= m_working.height)
			continue;
		const size_t pos = static_cast<size_t>(p.y) * static_cast<size_t>(m_working.width) + static_cast<size_t>(p.x);
		if (m_working.indices[pos] != index)
		{
			changed = true;
			break;
		}
	}
	if (!changed)
		return false;

	pushUndo();
	for (const Point& p : points)
	{
		if (p.x < 0 || p.y < 0 || p.x >= m_working.width || p.y >= m_working.height)
			continue;
		m_working.indices[static_cast<size_t>(p.y) * static_cast<size_t>(m_working.width) + static_cast<size_t>(p.x)] = index;
	}
	return true;
}

bool EditorModel::floodFill(int x, int y, uint8_t index)
{
	if (!hasSelection() || x < 0 || y < 0 || x >= m_working.width || y >= m_working.height)
		return false;
	const size_t width = static_cast<size_t>(m_working.width);
	const size_t height = static_cast<size_t>(m_working.height);
	const uint8_t target = m_working.indices[static_cast<size_t>(y) * width + static_cast<size_t>(x)];
	if (target == index)
		return false;

	pushUndo();
	std::vector<size_t> stack;
	stack.push_back(static_cast<size_t>(y) * width + static_cast<size_t>(x));
	while (!stack.empty())
	{
		const size_t pos = stack.back();
		stack.pop_back();
		if (m_working.indices[pos] != target)
			continue;
		m_working.indices[pos] = index;
		const size_t px = pos % width;
		const size_t py = pos / width;
		if (px > 0) stack.push_back(pos - 1);
		if (px + 1 < width) stack.push_back(pos + 1);
		if (py > 0) stack.push_back(pos - width);
		if (py + 1 < height) stack.push_back(pos + width);
	}
	return true;
}

bool EditorModel::undo()
{
	if (m_undo.empty())
		return false;
	m_redo.push_back(m_working.indices);
	m_working.indices = m_undo.back();
	m_undo.pop_back();
	return true;
}

bool EditorModel::redo()
{
	if (m_redo.empty())
		return false;
	m_undo.push_back(m_working.indices);
	m_working.indices = m_redo.back();
	m_redo.pop_back();
	return true;
}

bool EditorModel::save(std::string* error)
{
	if (!hasSelection())
	{
		setError(error, "no sprite is selected");
		return false;
	}
	ImportResult result;
	std::string detail;
	if (!importSpriteImage(m_project, m_selected, m_working, result, &detail))
	{
		setError(error, detail);
		return false;
	}
	m_savedIndices = m_working.indices;
	m_savedModified = isModified(m_project, m_selected);
	m_working.palette = workingPngPalette(m_project);
	m_original.palette = workingPngPalette(m_project);
	touch();
	refreshVisible();
	return true;
}

bool EditorModel::revert(std::string* error)
{
	if (!hasSelection())
	{
		setError(error, "no sprite is selected");
		return false;
	}
	bool reverted = false;
	std::string detail;
	if (!revertSprite(m_project, m_selected, reverted, &detail))
	{
		setError(error, detail);
		return false;
	}
	IndexedImage original;
	if (!loadOriginalSprite(m_project, m_selected, original, &detail))
	{
		setError(error, detail);
		return false;
	}
	m_original = original;
	m_working = original;
	m_working.palette = workingPngPalette(m_project);
	m_savedIndices = m_working.indices;
	m_savedModified = false;
	clearHistory();
	touch();
	refreshVisible();
	return true;
}

bool EditorModel::importExternal(const std::string& pngPath, bool acceptRgba, ImportResult& result,
	std::string* error)
{
	if (!hasSelection())
	{
		setError(error, "no sprite is selected");
		return false;
	}
	std::string detail;
	if (!importSpriteFile(m_project, m_selected, pngPath, acceptRgba, result, &detail))
	{
		setError(error, detail);
		return false;
	}
	IndexedImage working;
	bool modified = false;
	if (!loadWorkingSprite(m_project, m_selected, working, modified, &detail))
	{
		setError(error, detail);
		return false;
	}
	working.palette = workingPngPalette(m_project);
	m_savedIndices = working.indices;
	m_working = std::move(working);
	m_savedModified = modified;
	clearHistory();
	touch();
	refreshVisible();
	return true;
}

bool EditorModel::extractSprites(bool force, ExtractionReport& report, std::string* error)
{
	if (!m_open)
	{
		setError(error, "no project is open");
		return false;
	}
	std::string detail;
	if (!extractAll(m_project, force, report, &detail))
	{
		setError(error, detail);
		return false;
	}
	touch();
	return true;
}

bool EditorModel::buildPackage(const VariantPackageOptions& options, VariantBuildResult& result,
	std::string* error)
{
	if (!m_open)
	{
		setError(error, "no project is open");
		return false;
	}
	std::string detail;
	if (!buildVariantPackage(m_project, options, result, &detail))
	{
		setError(error, detail);
		return false;
	}
	return true;
}

bool EditorModel::applyPalette(const std::string& palPath, std::string* error)
{
	if (!m_open)
	{
		setError(error, "no project is open");
		return false;
	}
	std::string detail;
	if (!setProjectPalette(m_project, palPath, &detail))
	{
		setError(error, detail);
		return false;
	}
	m_working.palette = workingPngPalette(m_project);
	m_original.palette = workingPngPalette(m_project);
	touch();
	return true;
}

bool EditorModel::resetPalette(std::string* error)
{
	if (!m_open)
	{
		setError(error, "no project is open");
		return false;
	}
	std::string detail;
	if (!clearProjectPalette(m_project, &detail))
	{
		setError(error, detail);
		return false;
	}
	m_working.palette = workingPngPalette(m_project);
	m_original.palette = workingPngPalette(m_project);
	touch();
	return true;
}

std::array<uint8_t, 1024> EditorModel::activePalette() const
{
	return uni2::activePalette(m_project);
}

std::string EditorModel::activePaletteLabel() const
{
	if (m_project.hasCustomPalette)
		return m_project.customPaletteInfo.name + " (custom palette)";
	if (m_project.catalog.previewPaletteFromStock)
		return "Stock character palette";
	return "Embedded cg palette";
}

void EditorModel::setZoom(int zoom)
{
	m_zoom = std::max(1, std::min(16, zoom));
}

RgbaImage EditorModel::renderIndexed(const IndexedImage& image, int scale, BackgroundStyle style) const
{
	if (image.empty())
		return RgbaImage{};
	const std::array<uint8_t, 1024>& palette = activePalette();
	const RgbaImage rgba = indexedToRgba(image, palette.data(), false);
	return scaleNearest(composeOnBackground(rgba, style), scale);
}

RgbaImage EditorModel::renderWorking(int scale, BackgroundStyle style) const
{
	if (!hasSelection())
		return RgbaImage{};
	return renderIndexed(m_working, scale, style);
}

RgbaImage EditorModel::renderOriginal(int scale, BackgroundStyle style) const
{
	if (!hasSelection())
		return RgbaImage{};
	return renderIndexed(m_original, scale, style);
}

RgbaImage EditorModel::renderComparison(int scale, BackgroundStyle style) const
{
	if (!hasSelection())
		return RgbaImage{};
	const RgbaImage left = renderOriginal(scale, style);
	const RgbaImage right = renderWorking(scale, style);
	return sideBySide(left, right, std::max(4, scale * 2));
}

bool EditorModel::thumbnail(int id, RgbaImage& out, std::string* error)
{
	IndexedImage sprite;
	bool cacheable = true;
	if (hasSelection() && id == m_selected)
	{
		// The selected sprite is rendered from the in-memory working buffer so
		// live painting (including unsaved edits) is reflected immediately.
		sprite = m_working;
		cacheable = false;
	}
	else
	{
		auto it = m_thumbnails.find(id);
		if (it != m_thumbnails.end() && it->second.first == m_revision)
		{
			out = it->second.second;
			return true;
		}
		bool modified = false;
		std::string detail;
		if (!loadWorkingSprite(m_project, id, sprite, modified, &detail))
		{
			setError(error, detail);
			return false;
		}
		sprite.palette = workingPngPalette(m_project);
	}
	const RgbaImage full = indexedToRgba(sprite, activePalette().data(), false);
	const RgbaImage composed = compositeOnChecker(full, 4, 40, 40, 46, 56, 56, 64);

	const int maxW = 40;
	const int maxH = 32;
	const int srcW = composed.width;
	const int srcH = composed.height;
	if (srcW <= 0 || srcH <= 0)
		return false;
	const double factor = std::min(1.0, std::min(static_cast<double>(maxW) / srcW, static_cast<double>(maxH) / srcH));
	const int tw = std::max(1, static_cast<int>(srcW * factor + 0.5));
	const int th = std::max(1, static_cast<int>(srcH * factor + 0.5));

	RgbaImage thumb;
	thumb.width = tw;
	thumb.height = th;
	thumb.pixels.resize(static_cast<size_t>(tw) * static_cast<size_t>(th) * 4);
	for (int y = 0; y < th; ++y)
	{
		const int sy = std::min(srcH - 1, y * srcH / th);
		for (int x = 0; x < tw; ++x)
		{
			const int sx = std::min(srcW - 1, x * srcW / tw);
			const uint8_t* const s = composed.pixels.data() + (static_cast<size_t>(sy) * srcW + sx) * 4;
			uint8_t* const d = thumb.pixels.data() + (static_cast<size_t>(y) * tw + x) * 4;
			d[0] = s[0];
			d[1] = s[1];
			d[2] = s[2];
			d[3] = 255;
		}
	}
	if (cacheable)
		m_thumbnails[id] = std::make_pair(m_revision, thumb);
	out = thumb;
	return true;
}

std::string EditorModel::makeVariantId(const std::string& displayName)
{
	std::string slug;
	bool lastDash = false;
	for (unsigned char c : displayName)
	{
		const bool alnum = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
		if (alnum)
		{
			slug.push_back(static_cast<char>(c));
			lastDash = false;
		}
		else if (c >= 'A' && c <= 'Z')
		{
			slug.push_back(static_cast<char>(c - 'A' + 'a'));
			lastDash = false;
		}
		else if (!slug.empty() && !lastDash)
		{
			slug.push_back('-');
			lastDash = true;
		}
	}
	while (!slug.empty() && (slug.back() == '-' || slug.back() == '.'))
		slug.pop_back();
	if (slug.size() > 48)
		slug.resize(48);
	while (!slug.empty() && !((slug.back() >= 'a' && slug.back() <= 'z') || (slug.back() >= '0' && slug.back() <= '9')))
		slug.pop_back();
	while (!slug.empty() && !((slug.front() >= 'a' && slug.front() <= 'z') || (slug.front() >= '0' && slug.front() <= '9')))
		slug.erase(slug.begin());
	if (slug.empty())
		slug = "variant";
	return slug;
}

} // namespace uni2
