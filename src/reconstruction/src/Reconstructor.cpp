#include "sprite/Reconstructor.h"

#include "sprite/Common.h"
#include "sprite/Sha256.h"

#include <algorithm>
#include <map>
#include <set>

namespace uni2 {

namespace {

bool sameAlignment(const CgAlignmentInfo& a, const CgAlignmentInfo& b)
{
	return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height &&
		a.sourceX == b.sourceX && a.sourceY == b.sourceY && a.sourceImage == b.sourceImage &&
		a.copyFlag == b.copyFlag && a.dataOffset == b.dataOffset;
}

bool validateEdits(const CgFile& original, const std::vector<SpriteEdit>& edits,
	std::map<int, const IndexedImage*>& byId, std::string* error)
{
	byId.clear();
	if (!original.inPlaceSafe())
	{
		setError(error, "original cg file is not safe for in-place editing");
		return false;
	}
	for (const SpriteEdit& edit : edits)
	{
		if (edit.id < 0 || static_cast<size_t>(edit.id) >= original.imageCount())
		{
			setError(error, "edited sprite id " + std::to_string(edit.id) + " is out of range");
			return false;
		}
		if (!byId.emplace(edit.id, &edit.image).second)
		{
			setError(error, "duplicate edit for sprite " + std::to_string(edit.id));
			return false;
		}
		const CgImageInfo& info = original.image(static_cast<size_t>(edit.id));
		if (!info.supported)
		{
			setError(error, "sprite " + std::to_string(edit.id) + " is not editable (" + info.issue + ")");
			return false;
		}
		if (edit.image.width != info.width() || edit.image.height != info.height() ||
			edit.image.indices.size() != static_cast<size_t>(info.width()) * static_cast<size_t>(info.height()))
		{
			setError(error, "edit for sprite " + std::to_string(edit.id) + " has invalid dimensions or pixel count");
			return false;
		}
	}
	return true;
}

bool validateImpl(const CgFile& original, const std::vector<SpriteEdit>& edits,
	const std::vector<uint8_t>& rebuilt, std::string* error)
{
	const std::vector<uint8_t>& orig = original.bytes();
	if (rebuilt.size() != orig.size())
	{
		setError(error, "rebuilt cg size changed: expected " + std::to_string(orig.size()) +
			" bytes, found " + std::to_string(rebuilt.size()));
		return false;
	}

	std::map<int, const IndexedImage*> editById;
	if (!validateEdits(original, edits, editById, error))
		return false;

	CgFile check;
	std::string detail;
	if (!check.parse(rebuilt, &detail))
	{
		setError(error, "rebuilt cg does not parse: " + detail);
		return false;
	}
	if (!check.inPlaceSafe())
	{
		setError(error, "rebuilt cg is not in-place safe");
		return false;
	}

	const CgFormatStats& a = original.stats();
	const CgFormatStats& b = check.stats();
	if (a.pages != b.pages || a.tableUnknown != b.tableUnknown || a.alignCount != b.alignCount ||
		a.imageCount != b.imageCount || a.pixelBytes != b.pixelBytes || a.unusedImages != b.unusedImages ||
		a.unsupportedImages != b.unsupportedImages || a.overlappingSpans != b.overlappingSpans ||
		a.outOfBoundsSpans != b.outOfBoundsSpans)
	{
		setError(error, "rebuilt cg table statistics differ from the original");
		return false;
	}
	if (check.embeddedPalette() != original.embeddedPalette())
	{
		setError(error, "rebuilt cg embedded palette changed");
		return false;
	}
	if (original.alignments().size() != check.alignments().size())
	{
		setError(error, "rebuilt cg alignment count changed");
		return false;
	}
	for (size_t i = 0; i < original.alignments().size(); ++i)
	{
		if (!sameAlignment(original.alignments()[i], check.alignments()[i]))
		{
			setError(error, "rebuilt cg alignment " + std::to_string(i) + " changed");
			return false;
		}
	}

	for (size_t i = 0; i < original.imageCount(); ++i)
	{
		const CgImageInfo& oi = original.image(i);
		const CgImageInfo& ri = check.image(i);
		if (oi.name != ri.name || oi.typeId != ri.typeId || oi.canvasWidth != ri.canvasWidth ||
			oi.canvasHeight != ri.canvasHeight || oi.bpp != ri.bpp || oi.boundsX1 != ri.boundsX1 ||
			oi.boundsY1 != ri.boundsY1 || oi.boundsX2 != ri.boundsX2 || oi.boundsY2 != ri.boundsY2 ||
			oi.alignStart != ri.alignStart || oi.alignLength != ri.alignLength ||
			oi.headerOffset != ri.headerOffset || oi.pixelOffset != ri.pixelOffset ||
			oi.unused != ri.unused || oi.supported != ri.supported)
		{
			setError(error, "rebuilt cg image header " + std::to_string(i) + " changed");
			return false;
		}
		const std::vector<CgAlignmentInfo> oa = original.imageAlignments(i);
		const std::vector<CgAlignmentInfo> ra = check.imageAlignments(i);
		if (oa.size() != ra.size())
		{
			setError(error, "rebuilt cg image " + std::to_string(i) + " alignment list changed");
			return false;
		}
		for (size_t k = 0; k < oa.size(); ++k)
		{
			if (!sameAlignment(oa[k], ra[k]))
			{
				setError(error, "rebuilt cg image " + std::to_string(i) + " alignment " + std::to_string(k) + " changed");
				return false;
			}
		}
		if (!oi.supported)
			continue;

		CgBitmap oldBitmap;
		CgBitmap newBitmap;
		if (!original.readImage(i, oldBitmap, &detail) || !check.readImage(i, newBitmap, &detail))
		{
			setError(error, "cannot decode image " + std::to_string(i) + " during validation: " + detail);
			return false;
		}
		auto it = editById.find(static_cast<int>(i));
		if (it != editById.end())
		{
			const IndexedImage& expected = *it->second;
			if (newBitmap.width != expected.width || newBitmap.height != expected.height ||
				newBitmap.pixels != expected.indices)
			{
				setError(error, "rebuilt sprite " + std::to_string(i) + " does not match the edited indexed image");
				return false;
			}
		}
		else if (oldBitmap.width != newBitmap.width || oldBitmap.height != newBitmap.height ||
			oldBitmap.pixels != newBitmap.pixels)
		{
			setError(error, "unedited sprite " + std::to_string(i) + " changed during reconstruction");
			return false;
		}
	}

	// Bytes outside the pixel spans of edited sprites must be identical.
	std::vector<uint8_t> allowed(orig.size(), 0);
	for (const SpriteEdit& edit : edits)
	{
		for (const auto& span : original.imageSpans(static_cast<size_t>(edit.id)))
		{
			if (span.second > orig.size() || span.first > span.second)
			{
				setError(error, "invalid pixel span for edited sprite " + std::to_string(edit.id));
				return false;
			}
			std::fill(allowed.begin() + static_cast<std::ptrdiff_t>(span.first),
				allowed.begin() + static_cast<std::ptrdiff_t>(span.second), 1);
		}
	}
	for (size_t i = 0; i < orig.size(); ++i)
	{
		if (!allowed[i] && orig[i] != rebuilt[i])
		{
			setError(error, "rebuilt cg modified byte outside edited pixel spans at offset " + std::to_string(i));
			return false;
		}
	}

	return true;
}

} // namespace

bool validateRebuiltCg(const CgFile& original, const std::vector<SpriteEdit>& edits,
	const std::vector<uint8_t>& rebuilt, std::string* error)
{
	return validateImpl(original, edits, rebuilt, error);
}

bool reconstructCg(const CgFile& original, const std::vector<SpriteEdit>& edits,
	std::vector<uint8_t>& rebuilt, ReconstructReport& report, std::string* error)
{
	rebuilt.clear();
	report = ReconstructReport{};
	report.totalSprites = original.imageCount();
	report.originalBytes = original.bytes().size();
	report.originalSha256 = sha256Hex(original.bytes());

	std::map<int, const IndexedImage*> editById;
	if (!validateEdits(original, edits, editById, error))
		return false;

	CgFile copy = original;
	for (const SpriteEdit& edit : edits)
	{
		report.editedSpriteIds.push_back(edit.id);
		CgBitmap bitmap;
		bitmap.width = edit.image.width;
		bitmap.height = edit.image.height;
		bitmap.pixels = edit.image.indices;
		std::string detail;
		if (!copy.writeImage(static_cast<size_t>(edit.id), bitmap, &detail))
		{
			setError(error, "cannot write sprite " + std::to_string(edit.id) + ": " + detail);
			return false;
		}
		report.editedPixelBytes += bitmap.pixels.size();
	}
	std::sort(report.editedSpriteIds.begin(), report.editedSpriteIds.end());

	rebuilt = copy.takeBytes();
	report.rebuiltBytes = rebuilt.size();
	report.rebuiltSha256 = sha256Hex(rebuilt);

	const std::vector<uint8_t>& orig = original.bytes();
	if (rebuilt.size() != orig.size())
	{
		setError(error, "rebuilt cg size differs from the original");
		return false;
	}
	size_t begin = std::string::npos;
	for (size_t i = 0; i <= orig.size(); ++i)
	{
		const bool differs = i < orig.size() && orig[i] != rebuilt[i];
		if (differs)
		{
			++report.changedBytes;
			if (begin == std::string::npos)
				begin = i;
		}
		else if (begin != std::string::npos)
		{
			report.changedRanges.emplace_back(begin, i);
			begin = std::string::npos;
		}
	}
	report.unmodifiedByteIdentical = report.changedBytes == 0;

	std::string detail;
	if (!validateImpl(original, edits, rebuilt, &detail))
	{
		setError(error, "reconstruction validation failed: " + detail);
		return false;
	}
	report.validationPassed = true;
	return true;
}

bool verifyRoundTrip(const CgFile& original, const std::vector<SpriteEdit>& edits, std::string* error)
{
	std::vector<uint8_t> first;
	ReconstructReport report;
	if (!reconstructCg(original, edits, first, report, error))
		return false;

	CgFile reparsed;
	std::string detail;
	if (!reparsed.parse(first, &detail))
	{
		setError(error, "round-trip parse failed: " + detail);
		return false;
	}
	for (const SpriteEdit& edit : edits)
	{
		CgBitmap bitmap;
		if (!reparsed.readImage(static_cast<size_t>(edit.id), bitmap, &detail))
		{
			setError(error, detail);
			return false;
		}
		if (bitmap.width != edit.image.width || bitmap.height != edit.image.height ||
			bitmap.pixels != edit.image.indices)
		{
			setError(error, "round-trip mismatch for sprite " + std::to_string(edit.id));
			return false;
		}
	}

	std::vector<uint8_t> second;
	ReconstructReport report2;
	if (!reconstructCg(reparsed, edits, second, report2, &detail))
	{
		setError(error, "second reconstruction failed: " + detail);
		return false;
	}
	if (first != second)
	{
		setError(error, "reconstruction is not byte-stable on a second pass");
		return false;
	}
	return true;
}

} // namespace uni2
