#include "ModSpritesAddon.h"

#include "sprite/Common.h"
#include "sprite/Diagnostics.h"
#include "sprite/Fs.h"
#include "sprite/Json.h"
#include "sprite/JsonRead.h"
#include "sprite/PalFile.h"
#include "sprite/Sha256.h"
#include "sprite/VariantPackage.h"
#include "sprite/Version.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <map>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace uni2 {
namespace addon {

namespace {

constexpr int kStateFormat = 1;
constexpr const char* kToastTitle = "Uni2-ModSprites-Addon";

struct Candidate
{
	std::string characterFolder;
	std::string variationFolder;
	std::string characterId;
	std::string variantId;
	std::string variantName;
	std::string packageDir;
	std::string target;
	std::string sourceRel;
	std::string sha256;
	uint64_t size = 0;
	int manifestFormat = 0;
	std::string label; // CharacterFolder/VariationFolder

	// Optional custom palette (package palette.pal): parsed and validated from
	// the manifest, then expanded to the game's counted 130-row .pal layout.
	bool hasPalette = false;
	std::string paletteSourceRel;
	std::string paletteSha256;
	uint64_t paletteSize = 0;
	std::string paletteTarget; // data/chrNNN/chrNNN.pal
	std::vector<uint8_t> paletteOverrideBytes;
	std::string paletteOverrideSha256;
};

struct StateEntry
{
	std::string target;
	std::string sha256;
	uint64_t size = 0;
	std::string variant;
};

void logMessage(LogFn log, LogLevel level, const std::string& message)
{
	if (log != nullptr)
		log(level, message);
}

std::string trim(const std::string& text)
{
	size_t begin = 0;
	while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin])) != 0)
		++begin;
	size_t end = text.size();
	while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0)
		--end;
	return text.substr(begin, end - begin);
}

std::string lowerCopy(std::string text)
{
	for (char& c : text)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	return text;
}

bool endsWith(const std::string& text, const std::string& tail)
{
	return text.size() >= tail.size() && text.compare(text.size() - tail.size(), tail.size(), tail) == 0;
}

bool isHexDigest(const std::string& text)
{
	if (text.size() != 64)
		return false;
	for (const char c : text)
	{
		if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
			return false;
	}
	return true;
}

bool isSafeRelativePath(const std::string& path)
{
	if (path.empty() || path.size() > 256 || path.front() == '/' || path.find('\\') != std::string::npos ||
		path.find(':') != std::string::npos)
		return false;
	size_t start = 0;
	for (;;)
	{
		const size_t slash = path.find('/', start);
		const std::string segment = slash == std::string::npos ? path.substr(start) : path.substr(start, slash - start);
		if (segment.empty() || segment == "." || segment == "..")
			return false;
		if (slash == std::string::npos)
			break;
		start = slash + 1;
	}
	return true;
}

bool splitTargetSegments(const std::string& target, std::vector<std::string>& segments)
{
	segments.clear();
	if (!isSafeRelativePath(target))
		return false;
	size_t start = 0;
	for (;;)
	{
		const size_t slash = target.find('/', start);
		segments.push_back(slash == std::string::npos ? target.substr(start) : target.substr(start, slash - start));
		if (slash == std::string::npos)
			break;
		start = slash + 1;
	}
	return true;
}

bool isManagedTarget(const std::string& target)
{
	std::vector<std::string> segments;
	if (!splitTargetSegments(target, segments) || segments.size() != 3 || segments[0] != "data" ||
		segments[1].empty())
		return false;
	return segments[2] == segments[1] + ".cg" || segments[2] == segments[1] + ".pal";
}

std::string paletteTargetForCg(const std::string& cgTarget)
{
	std::vector<std::string> segments;
	if (!splitTargetSegments(cgTarget, segments) || segments.size() != 3 || segments[0] != "data" ||
		segments[1].empty() || segments[2] != segments[1] + ".cg")
		return {};
	return "data/" + segments[1] + "/" + segments[1] + ".pal";
}

// Every stock character palette in UNI2 has 130 rows. The add-on writes the
// same counted layout with every row set to the package's custom palette so
// whichever stock palette row the game selects resolves to the custom colours.
constexpr uint32_t kGamePaletteRowCount = 130;

std::vector<uint8_t> expandGamePalette(const PaletteRow& row)
{
	std::vector<uint8_t> out(16 + static_cast<size_t>(kGamePaletteRowCount) * pal::kRowBytes);
	const uint32_t header[4] = { 0x0000ffffu, 1u, 0u, kGamePaletteRowCount };
	for (size_t i = 0; i < 4; ++i)
	{
		out[i * 4 + 0] = static_cast<uint8_t>(header[i] & 0xffu);
		out[i * 4 + 1] = static_cast<uint8_t>((header[i] >> 8) & 0xffu);
		out[i * 4 + 2] = static_cast<uint8_t>((header[i] >> 16) & 0xffu);
		out[i * 4 + 3] = static_cast<uint8_t>((header[i] >> 24) & 0xffu);
	}
	PaletteRow opaque = row;
	for (int i = 0; i < 256; ++i)
		opaque.bytes[static_cast<size_t>(i) * 4 + 3] = 255;
	for (uint32_t r = 0; r < kGamePaletteRowCount; ++r)
		std::memcpy(out.data() + 16 + static_cast<size_t>(r) * pal::kRowBytes, opaque.bytes.data(),
			pal::kRowBytes);
	return out;
}

bool hashFile(const std::string& path, std::string& digest, uint64_t& size, std::string* error)
{
	std::vector<uint8_t> bytes;
	if (!fs::readFile(path, bytes, error))
		return false;
	digest = sha256Hex(bytes);
	size = bytes.size();
	return true;
}

bool replaceFile(const std::string& path, const std::vector<uint8_t>& bytes, std::string* error)
{
	const std::string parent = fs::parent(path);
	if (!parent.empty() && !fs::createDirectories(parent, error))
		return false;

	const std::string temporary = path + ".unimodsprites.tmp";
	if (!fs::writeFile(temporary, bytes, error))
		return false;

	if (fs::exists(path))
	{
		std::error_code removeEc;
		std::filesystem::remove(std::filesystem::path(path), removeEc);
		if (removeEc)
		{
			std::error_code ignored;
			std::filesystem::remove(std::filesystem::path(temporary), ignored);
			setError(error, "cannot replace '" + path + "': " + removeEc.message());
			return false;
		}
	}

	std::error_code ec;
	std::filesystem::rename(std::filesystem::path(temporary), std::filesystem::path(path), ec);
	if (ec)
	{
		// Different-volume or platform fallback: write directly and clean up.
		if (!fs::writeFile(path, bytes, error))
		{
			std::error_code ignored;
			std::filesystem::remove(std::filesystem::path(temporary), ignored);
			return false;
		}
		std::error_code ignored;
		std::filesystem::remove(std::filesystem::path(temporary), ignored);
	}
	return true;
}

bool loadState(const std::string& statePath, std::map<std::string, StateEntry>& out, std::string* error)
{
	out.clear();
	if (!fs::exists(statePath))
		return true;

	JsonValue root;
	std::string detail;
	if (!JsonValue::parseFile(statePath, root, &detail))
	{
		setError(error, "cannot parse state.json: " + detail);
		return false;
	}
	if (!root.isObject())
	{
		setError(error, "state.json root must be an object");
		return false;
	}
	if (root.intOr("format", 0) != kStateFormat)
	{
		setError(error, "state.json has an unsupported format");
		return false;
	}

	const JsonValue* const files = root.find("files");
	if (files == nullptr || files->isNull())
		return true;
	if (!files->isArray())
	{
		setError(error, "state.json files must be an array");
		return false;
	}

	for (const JsonValue& item : files->array)
	{
		if (!item.isObject())
		{
			setError(error, "state.json files entries must be objects");
			return false;
		}
		StateEntry entry;
		entry.target = item.stringOr("target");
		entry.sha256 = item.stringOr("sha256");
		entry.variant = item.stringOr("variant");
		const JsonValue* const size = item.find("size");
		if (!isManagedTarget(entry.target) || !isHexDigest(entry.sha256) || size == nullptr || !size->isNumber() ||
			size->number < 0 || size->number > 9007199254740992.0)
		{
			setError(error, "state.json contains an invalid file entry");
			return false;
		}
		entry.size = static_cast<uint64_t>(size->number);
		if (!out.emplace(entry.target, entry).second)
		{
			setError(error, "state.json lists '" + entry.target + "' more than once");
			return false;
		}
	}
	return true;
}

bool saveState(const std::string& addonDir, const std::map<std::string, StateEntry>& entries,
	std::string* error)
{
	JsonWriter writer;
	writer.beginObject();
	writer.field("format", kStateFormat);
	writer.key("files");
	writer.beginArray();
	for (const auto& pair : entries)
	{
		const StateEntry& entry = pair.second;
		writer.beginObject();
		writer.field("target", entry.target);
		writer.field("sha256", entry.sha256);
		writer.field("size", entry.size);
		writer.field("variant", entry.variant);
		writer.endObject();
	}
	writer.endArray();
	writer.endObject();

	const std::string path = fs::join(addonDir, "state.json");
	const std::string temporary = path + ".tmp";
	if (!fs::writeFile(temporary, writer.str(), error))
		return false;

	std::error_code ec;
	std::filesystem::rename(std::filesystem::path(temporary), std::filesystem::path(path), ec);
	if (ec)
	{
		std::error_code removeEc;
		std::filesystem::remove(std::filesystem::path(path), removeEc);
		ec.clear();
		std::filesystem::rename(std::filesystem::path(temporary), std::filesystem::path(path), ec);
		if (ec)
		{
			if (!fs::writeFile(path, writer.str(), error))
			{
				std::error_code ignored;
				std::filesystem::remove(std::filesystem::path(temporary), ignored);
				return false;
			}
			std::error_code ignored;
			std::filesystem::remove(std::filesystem::path(temporary), ignored);
		}
	}
	return true;
}

bool stateEquals(const std::map<std::string, StateEntry>& a, const std::map<std::string, StateEntry>& b)
{
	if (a.size() != b.size())
		return false;
	auto left = a.begin();
	auto right = b.begin();
	for (; left != a.end(); ++left, ++right)
	{
		if (left->first != right->first || left->second.sha256 != right->second.sha256 ||
			left->second.size != right->second.size || left->second.variant != right->second.variant)
			return false;
	}
	return true;
}

bool parseCandidate(const InstalledVariantInfo& info, Candidate& out, std::string* error)
{
	JsonValue manifest;
	std::string detail;
	const std::string manifestPath = fs::join(info.path, "manifest.json");
	if (!JsonValue::parseFile(manifestPath, manifest, &detail))
	{
		setError(error, "cannot parse " + manifestPath + ": " + detail);
		return false;
	}
	if (!manifest.isObject())
	{
		setError(error, manifestPath + " must contain a JSON object");
		return false;
	}
	const int64_t version = manifest.intOr("format", 0);
	if (version != kVariantManifestFormat && version != kLegacyVariantManifestFormat)
	{
		setError(error, manifestPath + " has an unsupported variant manifest format");
		return false;
	}
	const JsonValue* const assets = manifest.find("assets");
	if (assets == nullptr || !assets->isArray() || assets->array.size() != 1 || !assets->array[0].isObject())
	{
		setError(error, "manifest assets entry is missing");
		return false;
	}
	const JsonValue& asset = assets->array[0];
	const JsonValue* const size = asset.find("size");
	if (size == nullptr || !size->isNumber() || size->number < 0 || size->number > 9007199254740992.0)
	{
		setError(error, "manifest asset size is invalid");
		return false;
	}

	out = Candidate{};
	out.characterFolder = info.characterFolder;
	out.variationFolder = fs::fileName(info.path);
	out.characterId = info.characterId;
	out.variantId = info.variantId;
	out.variantName = info.variantName;
	out.packageDir = info.path;
	out.manifestFormat = static_cast<int>(version);
	out.target = asset.stringOr("target");
	out.sourceRel = asset.stringOr("path");
	out.sha256 = asset.stringOr("sha256");
	out.size = static_cast<uint64_t>(size->number);
	out.label = out.characterFolder + "/" + out.variationFolder;
	if (!isManagedTarget(out.target) || !endsWith(out.target, ".cg") || !isSafeRelativePath(out.sourceRel) ||
		!isHexDigest(out.sha256))
	{
		setError(error, "manifest asset fields are invalid");
		return false;
	}

	const JsonValue* const palette = manifest.find("palette");
	if (palette != nullptr && !palette->isNull())
	{
		if (!palette->isObject())
		{
			setError(error, "manifest palette must be an object or null");
			return false;
		}
		const JsonValue& paletteValue = *palette;
		out.paletteSourceRel = paletteValue.stringOr("path");
		out.paletteSha256 = paletteValue.stringOr("sha256");
		const JsonValue* const paletteSize = paletteValue.find("size");
		if (out.paletteSourceRel != "palette.pal" || paletteSize == nullptr || !paletteSize->isNumber() ||
			paletteSize->number < 0 || paletteSize->number > 9007199254740992.0 ||
			!isHexDigest(out.paletteSha256))
		{
			setError(error, "manifest palette fields are invalid");
			return false;
		}
		out.paletteSize = static_cast<uint64_t>(paletteSize->number);
		out.paletteTarget = paletteTargetForCg(out.target);
		if (out.paletteTarget.empty() || !isManagedTarget(out.paletteTarget))
		{
			setError(error, "cannot derive palette target from " + out.target);
			return false;
		}
		std::vector<uint8_t> paletteBytes;
		if (!fs::readFile(fs::join(info.path, out.paletteSourceRel), paletteBytes, &detail))
		{
			setError(error, "cannot read package palette: " + detail);
			return false;
		}
		if (paletteBytes.size() != out.paletteSize || sha256Hex(paletteBytes) != out.paletteSha256)
		{
			setError(error, "manifest palette size/hash does not match package palette.pal");
			return false;
		}
		PaletteRow row;
		PaletteInfo paletteInfo;
		if (!pal::parseFile(paletteBytes, row, &paletteInfo, &detail))
		{
			setError(error, "package palette.pal is invalid: " + detail);
			return false;
		}
		out.paletteOverrideBytes = expandGamePalette(row);
		out.paletteOverrideSha256 = sha256Hex(out.paletteOverrideBytes);
		out.hasPalette = true;
	}
	return true;
}

std::vector<std::string> splitSelectors(const std::string& raw)
{
	std::vector<std::string> out;
	std::string current;
	auto flush = [&]()
	{
		const std::string token = lowerCopy(trim(current));
		if (!token.empty())
			out.push_back(token);
		current.clear();
	};
	for (const char c : raw)
	{
		if (c == ',' || c == ';' || c == '|')
			flush();
		else
			current.push_back(c);
	}
	flush();
	return out;
}

bool selectorMatches(const Candidate& candidate, const std::string& selector)
{
	const std::string character = lowerCopy(candidate.characterFolder);
	const std::string variation = lowerCopy(candidate.variationFolder);
	const std::string characterId = lowerCopy(candidate.characterId);
	const std::string id = lowerCopy(candidate.variantId);
	const std::string name = lowerCopy(candidate.variantName);
	return selector == character + "/" + variation || selector == character + "/" + id ||
		selector == character + "/" + name || selector == characterId + "/" + variation ||
		selector == characterId + "/" + id || selector == characterId + "/" + name ||
		selector == variation || selector == id || selector == name;
}

std::string sanitizePathComponent(const std::string& text)
{
	std::string out;
	for (const unsigned char ch : text)
	{
		if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') ||
			ch == '.' || ch == '_' || ch == '-')
			out.push_back(static_cast<char>(ch));
		else
			out.push_back('_');
	}
	while (!out.empty() && (out.back() == '.' || out.back() == ' '))
		out.pop_back();
	if (out.size() > 80)
		out.resize(80);
	if (out.empty() || out == "." || out == "..")
		out = "Variation";
	return out;
}

} // namespace

bool applyVariations(const ApplyOptions& options, LogFn log, ToastFn toast, ApplyReport* report,
	std::string* error)
{
	ApplyReport localReport;
	ApplyReport& out = report != nullptr ? *report : localReport;
	out = ApplyReport{};

	const std::string modRoot = fs::trimTrailingSeparators(options.modRoot);
	const std::string addonDir = fs::trimTrailingSeparators(options.addonDir);
	if (modRoot.empty() || !fs::isDirectory(modRoot))
	{
		setError(error, "UNI2-IM root directory does not exist: '" + options.modRoot + "'");
		return false;
	}
	if (addonDir.empty() || !fs::isDirectory(addonDir))
	{
		setError(error, "add-on directory does not exist: '" + options.addonDir + "'");
		return false;
	}

	const std::string statePath = fs::join(addonDir, "state.json");
	std::map<std::string, StateEntry> oldState;
	std::string detail;
	if (!loadState(statePath, oldState, &detail))
	{
		setError(error, detail + "; Mods/ was left untouched");
		logMessage(log, LogLevel::Error, detail + "; Mods/ left untouched");
		return false;
	}

	std::vector<Candidate> candidates;
	if (options.enabled)
	{
		std::vector<InstalledVariantInfo> installed;
		if (!listInstalledVariants(modRoot, installed, &detail))
		{
			setError(error, "cannot scan Palettes: " + detail);
			logMessage(log, LogLevel::Error, "cannot scan Palettes: " + detail + "; Mods/ left untouched");
			return false;
		}

		for (const InstalledVariantInfo& info : installed)
		{
			if (!info.valid)
			{
				logMessage(log, LogLevel::Warn,
					"ignoring invalid variation package at " + info.path + ": " + info.problem);
				continue;
			}
			Candidate candidate;
			if (!parseCandidate(info, candidate, &detail))
			{
				logMessage(log, LogLevel::Warn, "ignoring variation package at " + info.path + ": " + detail);
				continue;
			}
			candidates.push_back(std::move(candidate));
		}
	}
	else
	{
		logMessage(log, LogLevel::Info, "disabled in add-on settings; managed sprite overrides will be removed");
	}

	std::map<std::string, std::vector<size_t>> byCharacter;
	for (size_t i = 0; i < candidates.size(); ++i)
		byCharacter[candidates[i].characterFolder].push_back(i);

	const std::string rawSelector = trim(options.variationSelector);
	const bool autoSelect = rawSelector.empty();
	std::vector<std::string> selectors = splitSelectors(rawSelector);
	// 'none' is the explicit "keep every character vanilla while Enabled is on"
	// selector emitted by the menu. Empty Variation still means auto-apply.
	selectors.erase(std::remove_if(selectors.begin(), selectors.end(), [](const std::string& value)
	{
		return value == "none" || value == "(none)";
	}), selectors.end());
	std::vector<bool> selectorUsed(selectors.size(), false);
	std::vector<const Candidate*> selected;
	for (const auto& group : byCharacter)
	{
		const std::vector<size_t>& indices = group.second;
		std::vector<size_t> chosen;
		if (selectors.empty())
		{
			if (autoSelect)
			{
				if (indices.size() == 1)
					chosen.push_back(indices[0]);
				else
					logMessage(log, LogLevel::Warn,
						"multiple variation packages are installed for " + group.first +
						"; set the add-on setting 'Variation' to Character/Variation (none applied for this character)");
			}
		}
		else
		{
			for (const size_t index : indices)
			{
				bool matched = false;
				for (size_t s = 0; s < selectors.size(); ++s)
				{
					if (selectorMatches(candidates[index], selectors[s]))
					{
						matched = true;
						selectorUsed[s] = true;
					}
				}
				if (matched)
					chosen.push_back(index);
			}
			if (chosen.size() > 1)
			{
				logMessage(log, LogLevel::Warn,
					"more than one variation matches the configured selector for " + group.first +
					"; none applied for this character");
				chosen.clear();
			}
		}

		for (const size_t index : chosen)
		{
			const Candidate& candidate = candidates[index];
			bool duplicateTarget = false;
			for (const Candidate* existing : selected)
			{
				if (existing->target == candidate.target ||
					(candidate.hasPalette && (existing->target == candidate.paletteTarget ||
						(existing->hasPalette && existing->paletteTarget == candidate.paletteTarget))) ||
					(existing->hasPalette && existing->paletteTarget == candidate.target))
					duplicateTarget = true;
			}
			if (duplicateTarget)
			{
				logMessage(log, LogLevel::Warn,
					"more than one selected variation targets " + candidate.target + "; ignoring " + candidate.label);
				continue;
			}
			selected.push_back(&candidate);
		}
	}

	for (size_t s = 0; s < selectors.size(); ++s)
	{
		if (!selectorUsed[s])
			logMessage(log, LogLevel::Warn,
				"variation selector '" + selectors[s] + "' did not match a valid installed package");
	}

	const auto isDesiredTarget = [&](const std::string& target)
	{
		for (const Candidate* candidate : selected)
			if (candidate->target == target || (candidate->hasPalette && candidate->paletteTarget == target))
				return true;
		return false;
	};

	std::map<std::string, StateEntry> newState = oldState;

	// Remove managed overrides that are no longer selected, restoring the
	// stock game state by deleting only the exact files this add-on installed.
	for (const auto& pair : oldState)
	{
		if (isDesiredTarget(pair.first))
			continue;
		const StateEntry& entry = pair.second;
		const std::string destination = fs::join(modRoot, "Mods", entry.target);
		if (!fs::exists(destination))
		{
			newState.erase(entry.target);
			continue;
		}
		std::string digest;
		uint64_t size = 0;
		if (!hashFile(destination, digest, size, &detail))
		{
			logMessage(log, LogLevel::Error,
				"cannot inspect managed override Mods/" + entry.target + ": " + detail + "; leaving it untouched");
			continue;
		}
		if (digest != entry.sha256)
		{
			logMessage(log, LogLevel::Warn,
				"Mods/" + entry.target + " was changed outside the add-on; leaving it untouched");
			newState.erase(entry.target);
			continue;
		}
		if (!fs::removeFile(destination, &detail))
		{
			logMessage(log, LogLevel::Error,
				"cannot remove managed override Mods/" + entry.target + ": " + detail);
			continue;
		}
		newState.erase(entry.target);
		out.removed += 1;
		out.touchedMods = true;
		logMessage(log, LogLevel::Info,
			std::string("removed managed ") + (endsWith(entry.target, ".pal") ? "palette" : "sprite") +
			" override Mods/" + entry.target);
	}

	const auto addActiveLabel = [&](const std::string& label)
	{
		if (std::find(out.activeVariations.begin(), out.activeVariations.end(), label) ==
			out.activeVariations.end())
			out.activeVariations.push_back(label);
	};

	struct FilePlan
	{
		std::string target;
		std::string sha256;
		uint64_t size = 0;
		std::vector<uint8_t> bytes;
		enum class State { Current, Install, Blocked } state = State::Install;
	};

	for (const Candidate* candidatePtr : selected)
	{
		const Candidate& candidate = *candidatePtr;
		std::vector<FilePlan> plans;

		const auto addPlan = [&](const std::string& target, const std::string& expectedSha,
			uint64_t expectedSize, const std::vector<uint8_t>* providedBytes, const std::string& sourceRel)
		{
			FilePlan plan;
			plan.target = target;
			plan.sha256 = expectedSha;
			plan.size = expectedSize;
			const std::string destination = fs::join(modRoot, "Mods", target);
			const auto oldIt = oldState.find(target);
			const bool haveOld = oldIt != oldState.end();
			if (fs::exists(destination))
			{
				std::string digest;
				uint64_t currentSize = 0;
				if (!hashFile(destination, digest, currentSize, &detail))
				{
					logMessage(log, LogLevel::Error,
						"cannot inspect existing Mods/" + target + ": " + detail + "; skipping " +
						candidate.label);
					plan.state = FilePlan::State::Blocked;
					plans.push_back(std::move(plan));
					return;
				}
				if (haveOld && digest != oldIt->second.sha256)
				{
					logMessage(log, LogLevel::Warn,
						"Mods/" + target + " was changed outside the add-on; not overwriting it");
					plan.state = FilePlan::State::Blocked;
					plans.push_back(std::move(plan));
					return;
				}
				if (digest == expectedSha)
				{
					plan.state = FilePlan::State::Current;
					plans.push_back(std::move(plan));
					return;
				}
				if (!haveOld)
				{
					logMessage(log, LogLevel::Warn,
						"pre-existing Mods/" + target + " is not managed by this add-on; leaving it untouched");
					plan.state = FilePlan::State::Blocked;
					plans.push_back(std::move(plan));
					return;
				}
			}
			if (providedBytes != nullptr)
			{
				plan.bytes = *providedBytes;
			}
			else
			{
				if (!fs::readFile(fs::join(candidate.packageDir, sourceRel), plan.bytes, &detail))
				{
					logMessage(log, LogLevel::Error,
						"cannot read package asset for " + candidate.label + ": " + detail);
					plan.state = FilePlan::State::Blocked;
					plans.push_back(std::move(plan));
					return;
				}
				if (plan.bytes.size() != expectedSize || sha256Hex(plan.bytes) != expectedSha)
				{
					logMessage(log, LogLevel::Error,
						"package asset for " + candidate.label + " changed during scanning; not installing");
					plan.state = FilePlan::State::Blocked;
					plans.push_back(std::move(plan));
					return;
				}
			}
			plans.push_back(std::move(plan));
		};

		addPlan(candidate.target, candidate.sha256, candidate.size, nullptr, candidate.sourceRel);
		if (candidate.hasPalette)
			addPlan(candidate.paletteTarget, candidate.paletteOverrideSha256,
				static_cast<uint64_t>(candidate.paletteOverrideBytes.size()),
				&candidate.paletteOverrideBytes, candidate.paletteSourceRel);

		bool blocked = false;
		for (const FilePlan& plan : plans)
			if (plan.state == FilePlan::State::Blocked)
				blocked = true;

		if (blocked)
			logMessage(log, LogLevel::Warn,
				"skipping " + candidate.label + " because one of its Mods/ targets cannot be replaced");

		for (FilePlan& plan : plans)
		{
			if (plan.state == FilePlan::State::Blocked)
			{
				out.skipped += 1;
				continue;
			}
			if (plan.state == FilePlan::State::Current)
			{
				out.alreadyCurrent += 1;
				addActiveLabel(candidate.label);
				const auto oldIt = oldState.find(plan.target);
				if (oldIt != oldState.end())
				{
					StateEntry updated = oldIt->second;
					updated.sha256 = plan.sha256;
					updated.size = plan.size;
					updated.variant = candidate.label;
					newState[plan.target] = updated;
				}
				logMessage(log, LogLevel::Info,
					"variation '" + candidate.label + "' (manifest format " +
					std::to_string(candidate.manifestFormat) + ") is already active at Mods/" + plan.target);
				continue;
			}
			if (blocked)
			{
				// Never leave a variation partially installed: if one target
				// is blocked, its other target is skipped as well.
				out.skipped += 1;
				continue;
			}
			const std::string destination = fs::join(modRoot, "Mods", plan.target);
			if (!replaceFile(destination, plan.bytes, &detail))
			{
				logMessage(log, LogLevel::Error,
					"cannot install Mods/" + plan.target + ": " + detail);
				out.skipped += 1;
				continue;
			}
			StateEntry entry;
			entry.target = plan.target;
			entry.sha256 = plan.sha256;
			entry.size = plan.size;
			entry.variant = candidate.label;
			newState[plan.target] = entry;
			out.installed += 1;
			out.touchedMods = true;
			addActiveLabel(candidate.label);
			logMessage(log, LogLevel::Info,
				"installed variation '" + candidate.label + "' (manifest format " +
				std::to_string(candidate.manifestFormat) + ") as Mods/" + plan.target +
				" (sha256 " + plan.sha256.substr(0, 12) + "...)");
		}
	}

	const bool stateChanged = !stateEquals(oldState, newState);
	const bool stateExists = fs::exists(statePath);
	if (stateChanged || (stateExists && newState.empty() && !oldState.empty()))
	{
		if (!saveState(addonDir, newState, &detail))
		{
			setError(error, "cannot save state.json: " + detail);
			logMessage(log, LogLevel::Error, "cannot save state.json: " + detail);
			return false;
		}
	}

	if (out.activeVariations.empty())
		logMessage(log, LogLevel::Info,
			"ready; no variation packages are active (installed " + std::to_string(out.installed) +
			", removed " + std::to_string(out.removed) + ", skipped " + std::to_string(out.skipped) + ")");
	else
		logMessage(log, LogLevel::Info,
			"active variations: " + [&]()
			{
				std::string joined;
				for (const std::string& item : out.activeVariations)
				{
					if (!joined.empty())
						joined += ", ";
					joined += item;
				}
				return joined;
			}() + " (installed " + std::to_string(out.installed) + ", current " +
			std::to_string(out.alreadyCurrent) + ", removed " + std::to_string(out.removed) +
			", skipped " + std::to_string(out.skipped) + ")");

	if (toast != nullptr)
	{
		if (out.installed > 0)
		{
			std::string names;
			for (const std::string& item : out.activeVariations)
			{
				if (!names.empty())
					names += ", ";
				names += item;
			}
			toast(1, kToastTitle,
				("Sprite variation applied: " + names + ". Restart the game if the character was already loaded.").c_str());
		}
		else if (out.removed > 0 && out.activeVariations.empty())
		{
			toast(0, kToastTitle, "Managed sprite overrides were removed.");
		}
	}

	return true;
}

bool writeVariationCatalog(const std::string& modRoot, const std::string& addonDir, LogFn log,
	std::string* error)
{
	const std::string root = fs::trimTrailingSeparators(modRoot);
	const std::string addon = fs::trimTrailingSeparators(addonDir);
	if (root.empty() || !fs::isDirectory(root))
	{
		setError(error, "UNI2-IM root directory does not exist: '" + modRoot + "'");
		return false;
	}
	if (addon.empty() || !fs::isDirectory(addon))
	{
		setError(error, "add-on directory does not exist: '" + addonDir + "'");
		return false;
	}

	std::vector<InstalledVariantInfo> installed;
	std::string detail;
	if (!listInstalledVariants(root, installed, &detail))
	{
		setError(error, "cannot scan Palettes: " + detail);
		logMessage(log, LogLevel::Error, "cannot build variation catalog: " + detail);
		return false;
	}

	struct CatalogEntry
	{
		std::string folder;
		std::string id;
		std::string name;
		std::string label;
		std::string target;
		std::string paletteTarget;
		std::string problem;
		int manifestFormat = 0;
		bool valid = false;
		bool palette = false;
	};
	struct CatalogGroup
	{
		std::string character;
		std::string characterId;
		std::vector<CatalogEntry> variations;
	};

	std::vector<CatalogGroup> groups;
	for (const InstalledVariantInfo& info : installed)
	{
		CatalogEntry entry;
		entry.folder = fs::fileName(info.path);
		entry.name = entry.folder;
		entry.label = info.characterFolder + "/" + entry.folder;
		entry.manifestFormat = info.manifestFormat;
		if (info.valid)
		{
			Candidate candidate;
			if (parseCandidate(info, candidate, &detail))
			{
				entry.valid = true;
				entry.id = candidate.variantId;
				entry.name = candidate.variantName.empty() ? entry.folder : candidate.variantName;
				entry.label = candidate.label;
				entry.target = candidate.target;
				entry.palette = candidate.hasPalette;
				entry.paletteTarget = candidate.paletteTarget;
				entry.manifestFormat = candidate.manifestFormat;
			}
			else
			{
				entry.problem = detail;
			}
		}
		else
		{
			entry.problem = info.problem.empty() ? "invalid variation package" : info.problem;
		}

		auto groupIt = std::find_if(groups.begin(), groups.end(), [&](const CatalogGroup& group)
		{
			return group.character == info.characterFolder;
		});
		if (groupIt == groups.end())
		{
			CatalogGroup group;
			group.character = info.characterFolder;
			group.characterId = entry.valid ? info.characterId : std::string();
			groupIt = groups.insert(groups.end(), std::move(group));
		}
		if (groupIt->characterId.empty() && entry.valid)
			groupIt->characterId = info.characterId;
		groupIt->variations.push_back(std::move(entry));
	}

	JsonWriter writer;
	writer.beginObject();
	writer.field("format", 1);
	writer.key("characters");
	writer.beginArray();
	for (const CatalogGroup& group : groups)
	{
		writer.beginObject();
		writer.field("character", group.character);
		writer.field("characterId", group.characterId);
		writer.key("variations");
		writer.beginArray();
		for (const CatalogEntry& entry : group.variations)
		{
			writer.beginObject();
			writer.field("folder", entry.folder);
			writer.field("id", entry.id);
			writer.field("name", entry.name);
			writer.field("label", entry.label);
			writer.field("target", entry.target);
			writer.field("palette", entry.palette);
			writer.field("paletteTarget", entry.paletteTarget);
			writer.field("manifestFormat", entry.manifestFormat);
			writer.field("valid", entry.valid);
			writer.field("problem", entry.problem);
			writer.endObject();
		}
		writer.endArray();
		writer.endObject();
	}
	writer.endArray();
	writer.endObject();

	const std::string path = fs::join(addon, "catalog.json");
	if (!fs::writeFile(path, writer.str(), &detail))
	{
		setError(error, "cannot write catalog.json: " + detail);
		logMessage(log, LogLevel::Error, "cannot write catalog.json: " + detail);
		return false;
	}
	return true;
}

bool exportVariationDiagnostics(const std::string& modRoot, const std::string& addonDir,
	const std::string& variationSelector, const std::string& language,
	DiagnosticsExportReport* report, LogFn log, ToastFn toast, std::string* error)
{
	DiagnosticsExportReport localReport;
	DiagnosticsExportReport& out = report != nullptr ? *report : localReport;
	out = DiagnosticsExportReport{};

	const std::string root = fs::trimTrailingSeparators(modRoot);
	const std::string addon = fs::trimTrailingSeparators(addonDir);
	if (root.empty() || !fs::isDirectory(root))
	{
		setError(error, "UNI2-IM root directory does not exist: '" + modRoot + "'");
		return false;
	}
	if (addon.empty() || !fs::isDirectory(addon))
	{
		setError(error, "add-on directory does not exist: '" + addonDir + "'");
		return false;
	}
	const std::string selector = trim(variationSelector);
	if (selector.empty())
	{
		setError(error, "no variation selected for diagnostics export");
		return false;
	}

	std::vector<InstalledVariantInfo> installed;
	std::string detail;
	if (!listInstalledVariants(root, installed, &detail))
	{
		setError(error, "cannot scan Palettes: " + detail);
		logMessage(log, LogLevel::Error, std::string("cannot scan Palettes for diagnostics export: ") + detail);
		return false;
	}

	const std::string lowered = lowerCopy(selector);
	bool found = false;
	Candidate matched;
	for (const InstalledVariantInfo& info : installed)
	{
		if (!info.valid)
			continue;
		Candidate candidate;
		if (!parseCandidate(info, candidate, &detail))
			continue;
		if (!selectorMatches(candidate, lowered))
			continue;
		if (found)
		{
			setError(error, "variation selector '" + selector + "' matches more than one installed package");
			return false;
		}
		matched = candidate;
		found = true;
	}
	if (!found)
	{
		setError(error, "no valid installed variation matches '" + selector + "'");
		return false;
	}

	const std::string folder = sanitizePathComponent(matched.characterFolder) + "_" +
		sanitizePathComponent(matched.variationFolder);
	DiagnosticsOptions options;
	options.outputDir = fs::join(addon, "diagnostics", folder);
	options.language = language;
	options.paletteMode = "original";
	options.spriteSource = "working";
	options.createZip = false;
	options.overwrite = true;

	DiagnosticsResult result;
	if (!exportPackageDiagnostics(matched.packageDir, options, result, &detail))
	{
		const std::string message = "diagnostics export failed for " + matched.label + ": " + detail;
		setError(error, message);
		logMessage(log, LogLevel::Error, message);
		if (toast != nullptr)
			toast(3, kToastTitle, ("Diagnostics export failed: " + detail).c_str());
		return false;
	}

	out.outputDir = result.outputDir;
	out.label = result.label;
	out.language = result.language;
	out.spriteCount = result.spriteCount;
	out.usedIndexCount = result.usedIndexList.size();
	out.maskCount = result.maskCount;
	out.totalBytes = result.totalBytes;
	logMessage(log, LogLevel::Info,
		"exported diagnostics for " + matched.label + " to " + result.outputDir + " (" +
		std::to_string(result.spriteCount) + " sprites, " + std::to_string(result.maskCount) + " masks)");
	if (toast != nullptr)
		toast(1, kToastTitle, ("Diagnostics exported: " + matched.label + " -> diagnostics/" + folder).c_str());
	return true;
}

bool takeDiagnosticsRequest(const std::string& addonDir, DiagnosticsRequest& request,
	std::string* error)
{
	request = DiagnosticsRequest{};
	if (error != nullptr)
		error->clear();

	const std::string addon = fs::trimTrailingSeparators(addonDir);
	if (addon.empty())
	{
		setError(error, "add-on directory is empty");
		return false;
	}
	const std::string requestPath = fs::join(addon, "diagnostics.request");
	if (!fs::exists(requestPath))
		return false;

	std::vector<uint8_t> bytes;
	std::string detail;
	if (!fs::readFile(requestPath, bytes, &detail))
	{
		setError(error, "cannot read diagnostics.request: " + detail);
		return false;
	}
	if (!fs::removeFile(requestPath, &detail))
	{
		setError(error, "cannot remove diagnostics.request: " + detail);
		return false;
	}

	std::string selector = bytes.empty() ? std::string() : std::string(bytes.begin(), bytes.end());
	std::string language = "en";
	const size_t separator = selector.find('|');
	if (separator != std::string::npos)
	{
		language = trim(selector.substr(separator + 1));
		selector = selector.substr(0, separator);
	}
	if (language.empty())
		language = "en";
	request.selector = trim(selector);
	request.language = language;
	return true;
}

bool processDiagnosticsRequest(const std::string& modRoot, const std::string& addonDir,
	LogFn log, ToastFn toast, std::string* error)
{
	DiagnosticsRequest request;
	std::string detail;
	if (!takeDiagnosticsRequest(addonDir, request, &detail))
	{
		if (!detail.empty())
		{
			setError(error, detail);
			logMessage(log, LogLevel::Error, detail);
		}
		return false;
	}
	const std::string addon = fs::trimTrailingSeparators(addonDir);
	exportVariationDiagnostics(modRoot, addon, request.selector, request.language, nullptr, log, toast, error);
	return true;
}

} // namespace addon
} // namespace uni2
