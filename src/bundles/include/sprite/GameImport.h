#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace uni2 {

// Read-only discovery of original character files inside a UNI2 game
// installation or an extracted game data folder. Search locations:
//   <root>/chrNNN, <root>/data/chrNNN
//   <root>/UNI2-IM/Packs/.../data/chrNNN
// Also accepts <root> being the UNI2-IM folder or a direct data folder.
// Only folders that contain chrNNN.cg are reported.

struct GameCharacterCandidate
{
	std::string directory;
	std::string relativeDirectory;
	std::string source; // data, pack:<name>, custom
	bool hasCg = false;
	bool hasPal = false;
	bool hasPat = false;
	bool hasHa6 = false;
	uint64_t cgSize = 0;
	uint64_t palSize = 0;
	uint64_t patSize = 0;
	uint64_t ha6Size = 0;
	std::string cgSha256; // optional; only filled when hashes are requested
};

struct GameCharacterInfo
{
	std::string characterId;
	std::string characterName;
	std::string characterFolder;
	int number = -1;
	std::vector<GameCharacterCandidate> candidates;
};

struct GameScanResult
{
	std::string gameRoot;
	size_t candidateCount = 0;
	std::vector<GameCharacterInfo> characters;
};

struct GameImportOptions
{
	std::string gameRoot;
	std::string characterId;
	std::string source; // optional: candidate relative/absolute directory or label
	std::string projectDir;
	std::string name; // optional; defaults to "<Character> Sprite Edit"
	std::string palettePath; // optional custom palette to apply
	bool extract = true;
};

struct GameImportResult
{
	std::string projectDir;
	std::string projectName;
	std::string characterId;
	std::string characterName;
	std::string characterFolder;
	GameCharacterCandidate source;
	size_t sprites = 0;
	size_t extracted = 0;
	size_t alreadyPresent = 0;
	size_t skippedUnsupported = 0;
};

bool scanGameInstall(const std::string& root, GameScanResult& result, bool includeHashes = false,
	std::string* error = nullptr);
bool importGameCharacter(const GameImportOptions& options, GameImportResult& result,
	std::string* error = nullptr);

} // namespace uni2
