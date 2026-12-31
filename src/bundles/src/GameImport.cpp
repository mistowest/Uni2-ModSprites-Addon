#include "sprite/GameImport.h"

#include "sprite/Catalog.h"
#include "sprite/Common.h"
#include "sprite/Fs.h"
#include "sprite/Project.h"
#include "sprite/Sha256.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <map>
#include <set>
#include <system_error>

namespace uni2 {

namespace {

std::string lowerCopy(std::string value)
{
	std::transform(value.begin(), value.end(), value.begin(),
		[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	return value;
}

std::string normalizedPath(const std::string& path)
{
	std::string resolved = fs::trimTrailingSeparators(fs::absolute(path));
	std::replace(resolved.begin(), resolved.end(), '\\', '/');
	return resolved;
}

bool pathIsInside(const std::string& child, const std::string& parent)
{
	const std::string c = lowerCopy(normalizedPath(child));
	const std::string p = lowerCopy(normalizedPath(parent));
	if (p.empty())
		return false;
	if (c == p)
		return true;
	if (c.size() > p.size() && c.compare(0, p.size(), p) == 0 && c[p.size()] == '/')
		return true;
	return false;
}

bool looksLikeCharacterDirName(const std::string& name, std::string& canonical)
{
	canonical.clear();
	if (name.size() != 6)
		return false;
	const std::string lower = lowerCopy(name);
	if (lower.compare(0, 3, "chr") != 0)
		return false;
	for (size_t i = 3; i < 6; ++i)
		if (!std::isdigit(static_cast<unsigned char>(lower[i])))
			return false;
	canonical = lower;
	return true;
}

bool hasUnsafeGameSegments(const std::string& path)
{
	const std::string normalized = lowerCopy(normalizedPath(path));
	std::vector<std::string> segments;
	size_t start = 0;
	while (start <= normalized.size())
	{
		const size_t slash = normalized.find('/', start);
		const std::string segment = slash == std::string::npos ? normalized.substr(start)
			: normalized.substr(start, slash - start);
		if (!segment.empty())
			segments.push_back(segment);
		if (slash == std::string::npos)
			break;
		start = slash + 1;
	}
	for (size_t i = 0; i < segments.size(); ++i)
	{
		if (segments[i] == "uni2-im")
			return true;
		if (segments[i] == "data" && i + 1 < segments.size())
		{
			std::string canonical;
			if (looksLikeCharacterDirName(segments[i + 1], canonical))
				return true;
		}
	}
	return false;
}

bool regularFile(const std::string& path)
{
	return fs::exists(path) && !fs::isDirectory(path);
}

std::string relativeLabel(const std::string& root, const std::string& dir)
{
	std::error_code ec;
	const std::filesystem::path relative = std::filesystem::relative(
		std::filesystem::path(dir), std::filesystem::path(root), ec);
	if (!ec)
	{
		const std::string generic = relative.generic_string();
		if (!generic.empty() && generic != ".")
			return generic;
	}
	return fs::fileName(dir);
}

std::string findChildDirectory(const std::string& parent, const std::vector<std::string>& subdirs,
	const std::string& name)
{
	const std::string wanted = lowerCopy(name);
	for (const std::string& subdir : subdirs)
	{
		if (lowerCopy(subdir) == wanted)
		{
			const std::string candidate = fs::join(parent, subdir);
			if (fs::isDirectory(candidate))
				return candidate;
		}
	}
	return {};
}

struct ScanState
{
	std::map<std::string, GameCharacterInfo> byId;
	std::set<std::string> seenDirectories;
	bool includeHashes = false;
	std::string* error = nullptr;
};

bool considerCharacterDirectory(ScanState& state, const std::string& root, const std::string& dir,
	const std::string& characterId, const std::string& source)
{
	const std::string absoluteDir = normalizedPath(dir);
	const std::string key = lowerCopy(absoluteDir);
	if (state.seenDirectories.count(key) != 0)
		return true;
	const std::string cgPath = fs::join(absoluteDir, characterId + ".cg");
	if (!regularFile(cgPath))
		return true;

	GameCharacterCandidate candidate;
	candidate.directory = absoluteDir;
	candidate.relativeDirectory = relativeLabel(root, absoluteDir);
	candidate.source = source;
	candidate.hasCg = true;
	candidate.cgSize = fs::fileSize(cgPath);
	if (state.includeHashes)
	{
		std::vector<uint8_t> bytes;
		std::string detail;
		if (!fs::readFile(cgPath, bytes, &detail))
		{
			setError(state.error, "cannot read " + cgPath + ": " + detail);
			return false;
		}
		candidate.cgSha256 = sha256Hex(bytes);
	}
	struct OptionalFile
	{
		const char* ext;
		bool* has;
		uint64_t* size;
	};
	OptionalFile optional[] = {
		{ ".pal", &candidate.hasPal, &candidate.palSize },
		{ ".pat", &candidate.hasPat, &candidate.patSize },
		{ ".ha6", &candidate.hasHa6, &candidate.ha6Size }
	};
	for (const OptionalFile& file : optional)
	{
		const std::string path = fs::join(absoluteDir, characterId + file.ext);
		if (regularFile(path))
		{
			*file.has = true;
			*file.size = fs::fileSize(path);
		}
	}

	state.seenDirectories.insert(key);
	auto it = state.byId.find(characterId);
	if (it == state.byId.end())
	{
		GameCharacterInfo info;
		int number = -1;
		std::string detail;
		if (!describeCharacterId(characterId, number, info.characterName, &detail))
		{
			setError(state.error, detail);
			return false;
		}
		info.characterId = characterId;
		info.number = number;
		info.characterFolder = info.characterName;
		for (char& c : info.characterFolder)
			if (c == ' ')
				c = '_';
		it = state.byId.emplace(characterId, std::move(info)).first;
	}
	it->second.candidates.push_back(std::move(candidate));
	return true;
}

bool scanCharacterSubdirectories(ScanState& state, const std::string& root, const std::string& scanDir,
	const std::string& source)
{
	std::vector<std::string> subdirs;
	std::string detail;
	if (!fs::listSubdirectories(scanDir, subdirs, &detail))
	{
		setError(state.error, "cannot scan " + scanDir + ": " + detail);
		return false;
	}
	for (const std::string& name : subdirs)
	{
		std::string canonical;
		if (!looksLikeCharacterDirName(name, canonical))
			continue;
		if (!considerCharacterDirectory(state, root, fs::join(scanDir, name), canonical, source))
			return false;
	}
	return true;
}

bool scanPackRoot(ScanState& state, const std::string& root, const std::string& collectionRoot,
	const std::string& sourcePrefix)
{
	std::vector<std::string> entries;
	std::string detail;
	if (!fs::listSubdirectories(collectionRoot, entries, &detail))
	{
		setError(state.error, "cannot scan " + collectionRoot + ": " + detail);
		return false;
	}
	for (const std::string& entry : entries)
	{
		const std::string entryDir = fs::join(collectionRoot, entry);
		std::vector<std::string> entryChildren;
		std::string listError;
		if (!fs::listSubdirectories(entryDir, entryChildren, &listError))
			continue;
		const std::string dataDir = findChildDirectory(entryDir, entryChildren, "data");
		if (dataDir.empty())
			continue;
		if (!scanCharacterSubdirectories(state, root, dataDir, sourcePrefix + ":" + entry))
			return false;
	}
	return true;
}

bool validateProjectLocation(const std::string& projectDir, const std::string& gameRoot,
	const std::string& sourceDir, std::string* error)
{
	if (pathIsInside(projectDir, gameRoot) || pathIsInside(projectDir, sourceDir) ||
		hasUnsafeGameSegments(projectDir))
	{
		setError(error, "refusing to create a project inside the game directory or a data/chrNNN or UNI2-IM path: " +
			projectDir);
		return false;
	}
	return true;
}

GameCharacterCandidate candidateFromExplicitDirectory(const std::string& dir, const std::string& characterId,
	bool includeHashes)
{
	GameCharacterCandidate candidate;
	candidate.directory = normalizedPath(dir);
	candidate.relativeDirectory = fs::fileName(candidate.directory);
	candidate.source = "custom";
	const std::string cgPath = fs::join(candidate.directory, characterId + ".cg");
	candidate.hasCg = regularFile(cgPath);
	if (candidate.hasCg)
	{
		candidate.cgSize = fs::fileSize(cgPath);
		if (includeHashes)
		{
			std::vector<uint8_t> bytes;
			if (fs::readFile(cgPath, bytes, nullptr))
				candidate.cgSha256 = sha256Hex(bytes);
		}
	}
	const struct
	{
		const char* ext;
		bool* has;
		uint64_t* size;
	} optional[] = {
		{ ".pal", &candidate.hasPal, &candidate.palSize },
		{ ".pat", &candidate.hasPat, &candidate.patSize },
		{ ".ha6", &candidate.hasHa6, &candidate.ha6Size }
	};
	for (const auto& file : optional)
	{
		const std::string path = fs::join(candidate.directory, characterId + file.ext);
		if (regularFile(path))
		{
			*file.has = true;
			*file.size = fs::fileSize(path);
		}
	}
	return candidate;
}

} // namespace

bool scanGameInstall(const std::string& root, GameScanResult& result, bool includeHashes, std::string* error)
{
	result = GameScanResult{};
	if (root.empty())
	{
		setError(error, "game directory is required");
		return false;
	}
	const std::string gameRoot = normalizedPath(root);
	if (!fs::exists(gameRoot))
	{
		setError(error, "game directory does not exist: " + root);
		return false;
	}
	if (!fs::isDirectory(gameRoot))
	{
		setError(error, "game path is not a directory: " + root);
		return false;
	}
	result.gameRoot = gameRoot;

	ScanState state;
	state.includeHashes = includeHashes;
	state.error = error;

	std::string rootBase = fs::fileName(gameRoot);
	std::string rootCharacter;
	if (looksLikeCharacterDirName(rootBase, rootCharacter))
	{
		if (!considerCharacterDirectory(state, gameRoot, gameRoot, rootCharacter, "custom"))
			return false;
	}

	std::vector<std::string> rootChildren;
	std::string detail;
	if (!fs::listSubdirectories(gameRoot, rootChildren, &detail))
	{
		setError(error, "cannot scan game directory '" + gameRoot + "': " + detail);
		return false;
	}

	// A direct folder of chrNNN directories (for example .../data) and the
	// conventional <root>/data folder are both supported.
	if (!scanCharacterSubdirectories(state, gameRoot, gameRoot, "data"))
		return false;
	{
		const std::string dataDir = findChildDirectory(gameRoot, rootChildren, "data");
		if (!dataDir.empty())
		{
			if (!scanCharacterSubdirectories(state, gameRoot, dataDir, "data"))
				return false;
		}
	}

	const std::string rootBaseLower = lowerCopy(rootBase);
	std::string packsRoot;
	if (rootBaseLower == "uni2-im")
	{
		packsRoot = findChildDirectory(gameRoot, rootChildren, "packs");
	}
	else
	{
		const std::string uni2imDir = findChildDirectory(gameRoot, rootChildren, "UNI2-IM");
		if (!uni2imDir.empty())
		{
			std::vector<std::string> uni2imChildren;
			std::string uni2imError;
			if (fs::listSubdirectories(uni2imDir, uni2imChildren, &uni2imError))
				packsRoot = findChildDirectory(uni2imDir, uni2imChildren, "packs");
		}
	}
	if (!packsRoot.empty())
		if (!scanPackRoot(state, gameRoot, packsRoot, "pack"))
			return false;

	// Allow passing a Packs folder directly.
	if (packsRoot.empty() && rootBaseLower == "packs")
		if (!scanPackRoot(state, gameRoot, gameRoot, "pack"))
			return false;

	for (auto& entry : state.byId)
		result.characters.push_back(std::move(entry.second));
	std::sort(result.characters.begin(), result.characters.end(),
		[](const GameCharacterInfo& a, const GameCharacterInfo& b) {
			if (a.number != b.number)
				return a.number < b.number;
			return a.characterId < b.characterId;
		});
	result.candidateCount = 0;
	for (const GameCharacterInfo& info : result.characters)
		result.candidateCount += info.candidates.size();
	return true;
}

bool importGameCharacter(const GameImportOptions& options, GameImportResult& result, std::string* error)
{
	result = GameImportResult{};
	if (options.gameRoot.empty())
	{
		setError(error, "game directory is required");
		return false;
	}
	if (options.characterId.empty())
	{
		setError(error, "character id is required (for example chr000)");
		return false;
	}
	if (options.projectDir.empty())
	{
		setError(error, "project directory is required");
		return false;
	}
	int number = -1;
	std::string displayName;
	if (!describeCharacterId(options.characterId, number, displayName, error))
		return false;
	const std::string canonicalId = characterIdForNumber(number);

	GameScanResult scan;
	if (!scanGameInstall(options.gameRoot, scan, false, error))
		return false;
	const GameCharacterInfo* info = nullptr;
	for (const GameCharacterInfo& character : scan.characters)
	{
		if (character.characterId == canonicalId)
		{
			info = &character;
			break;
		}
	}
	if (info == nullptr)
	{
		setError(error, "character " + canonicalId + " (" + displayName +
			") was not found in the game directory; run the character list command to inspect available folders");
		return false;
	}

	GameCharacterCandidate selected;
	bool haveSelection = false;
	const std::string requestedSource = fs::trimTrailingSeparators(options.source);
	if (requestedSource.empty())
	{
		for (const GameCharacterCandidate& candidate : info->candidates)
		{
			if (candidate.source == "data" || candidate.source == "custom")
			{
				selected = candidate;
				haveSelection = true;
				break;
			}
		}
		if (!haveSelection && !info->candidates.empty())
		{
			selected = info->candidates.front();
			haveSelection = true;
		}
	}
	else
	{
		const std::string requestedLower = lowerCopy(requestedSource);
		const std::string requestedAbs = normalizedPath(requestedSource);
		const std::string requestedFromRoot = normalizedPath(fs::join(scan.gameRoot, requestedSource));
		for (const GameCharacterCandidate& candidate : info->candidates)
		{
			if (candidate.source == requestedSource ||
				lowerCopy(candidate.source) == requestedLower ||
				candidate.relativeDirectory == requestedSource ||
				lowerCopy(candidate.relativeDirectory) == requestedLower ||
				lowerCopy(candidate.directory) == lowerCopy(requestedAbs) ||
				lowerCopy(candidate.directory) == lowerCopy(requestedFromRoot))
			{
				selected = candidate;
				haveSelection = true;
				break;
			}
		}
		if (!haveSelection)
		{
			for (const std::string& base : { requestedSource, fs::join(scan.gameRoot, requestedSource) })
			{
				if (!fs::isDirectory(base))
					continue;
				const std::string cgPath = fs::join(base, canonicalId + ".cg");
				if (!regularFile(cgPath))
					continue;
				selected = candidateFromExplicitDirectory(base, canonicalId, false);
				haveSelection = true;
				break;
			}
		}
		if (!haveSelection)
		{
			std::string available;
			for (const GameCharacterCandidate& candidate : info->candidates)
			{
				if (!available.empty())
					available += ", ";
				available += candidate.source + " (" + candidate.relativeDirectory + ")";
			}
			setError(error, "source '" + options.source + "' does not match a " + canonicalId +
				" folder in the game directory; available: " + available);
			return false;
		}
	}
	if (!haveSelection || !selected.hasCg)
	{
		setError(error, "no usable " + canonicalId + ".cg folder was found for character " + canonicalId);
		return false;
	}
	if (!validateProjectLocation(options.projectDir, scan.gameRoot, selected.directory, error))
		return false;

	CreateProjectOptions create;
	create.name = options.name.empty() ? displayName + " Sprite Edit" : options.name;
	create.projectDir = options.projectDir;
	create.cgPath = fs::join(selected.directory, canonicalId + ".cg");
	if (selected.hasPal)
		create.palPath = fs::join(selected.directory, canonicalId + ".pal");
	if (selected.hasPat)
		create.patPath = fs::join(selected.directory, canonicalId + ".pat");
	if (selected.hasHa6)
		create.ha6Path = fs::join(selected.directory, canonicalId + ".ha6");
	const std::string cselPath = fs::join(fs::join(fs::join(scan.gameRoot, "data"), "_csel"),
		"csel_" + canonicalId + ".cg");
	if (regularFile(cselPath))
		create.cselCgPath = cselPath;
	const std::string avaPath = fs::join(fs::join(fs::join(fs::join(fs::join(scan.gameRoot, "grpdat"),
		"Network"), "new"), "avater"), "ava_" + canonicalId + ".cg");
	if (regularFile(avaPath))
		create.avaCgPath = avaPath;
	create.palettePath = options.palettePath;

	Project project;
	if (!createProject(create, project, error))
		return false;

	result.projectDir = project.root;
	result.projectName = project.name;
	result.characterId = project.characterId;
	result.characterName = project.characterName;
	result.characterFolder = project.characterFolder;
	result.source = selected;
	result.sprites = project.catalog.sprites.size();
	if (options.extract)
	{
		ExtractionReport report;
		if (!extractAll(project, false, report, error))
		{
			setError(error, "project was created at " + project.root + " but sprite extraction failed: " +
				(error != nullptr ? *error : std::string("unknown error")));
			return false;
		}
		result.extracted = report.extracted;
		result.alreadyPresent = report.alreadyPresent;
		result.skippedUnsupported = report.skippedUnsupported;
	}
	return true;
}

} // namespace uni2
