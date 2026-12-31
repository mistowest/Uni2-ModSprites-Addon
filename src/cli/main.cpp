#include "sprite/Bundle.h"
#include "sprite/Catalog.h"
#include "sprite/CgFile.h"
#include "sprite/Common.h"
#include "sprite/Diagnostics.h"
#include "sprite/Fs.h"
#include "sprite/GameImport.h"
#include "sprite/Ha6File.h"
#include "sprite/Image.h"
#include "sprite/Json.h"
#ifdef UNI2_SPRITE_HAVE_LUA
#include "sprite/LuaAutomation.h"
#endif
#include "sprite/PalFile.h"
#include "sprite/PatFile.h"
#include "sprite/Project.h"
#include "sprite/Reconstructor.h"
#include "sprite/Sha256.h"
#include "sprite/VariantPackage.h"
#include "sprite/Version.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace uni2;

struct Cli
{
	std::vector<std::string> pos;
	std::map<std::string, std::string> values;
	std::set<std::string> flags;
	bool json = false;

	std::string value(const std::string& key, const std::string& fallback = std::string()) const
	{
		const auto it = values.find(key);
		return it == values.end() ? fallback : it->second;
	}
	bool has(const std::string& key) const { return values.count(key) != 0; }
	bool flag(const std::string& key) const { return flags.count(key) != 0; }
};

const std::set<std::string>& valueOptions()
{
	static const std::set<std::string> options = {
		"name", "cg", "out", "pal", "pat", "ha6", "csel", "ava", "palette", "project", "id", "png",
		"scale", "background", "filter", "source", "script", "root", "package", "version",
		"author", "description", "limit", "format", "bundle", "character",
		"label", "lang", "palette-file"
	};
	return options;
}

const std::set<std::string>& flagOptions()
{
	static const std::set<std::string> options = {
		"json", "no-extract", "force", "all", "modified", "accept-rgba", "indexed", "help", "checker",
		"dry-run", "hashes", "no-palette", "zip"
	};
	return options;
}

std::string usage()
{
	return
		"Uni2-ModSprites-Addon 0.2.0 - real sprite editing and variation packaging for UNI2 Sys:Celes\n"
		"\n"
		"Usage:\n"
		"  uni2-sprite version [--json]\n"
		"  uni2-sprite inspect cg  <file.cg>  [--limit N] [--json]\n"
		"  uni2-sprite inspect pat <file.pat> [--json]\n"
		"  uni2-sprite inspect ha6 <file.ha6> [--limit N] [--json]\n"
		"  uni2-sprite inspect pal <file.pal> [--json]\n"
		"  uni2-sprite project create --name NAME --cg FILE --out DIR [--pal FILE] [--pat FILE]\n"
		"                             [--ha6 FILE] [--csel FILE] [--ava FILE] [--palette FILE]\n"
		"                             [--no-extract] [--json]\n"
		"  uni2-sprite project info --project DIR [--json]\n"
		"  uni2-sprite extract --project DIR [--id N] [--force] [--json]\n"
		"  uni2-sprite list --project DIR [--filter TEXT] [--modified] [--json]\n"
		"  uni2-sprite export --project DIR --id N --out FILE.png [--source working|original]\n"
		"                     [--scale N] [--checker] [--background transparent|checker|dark|light]\n"
		"                     [--indexed] [--json]\n"
		"  uni2-sprite compare --project DIR --id N --out FILE.png [--scale N]\n"
		"                      [--background transparent|checker|dark|light] [--json]\n"
		"  uni2-sprite import --project DIR --id N --png FILE.png [--accept-rgba] [--json]\n"
		"  uni2-sprite revert --project DIR (--id N | --all) [--json]\n"
		"  uni2-sprite palette set --project DIR --pal FILE.pal [--json]\n"
		"  uni2-sprite palette reset --project DIR [--json]\n"
		"  uni2-sprite palette info --project DIR [--json]\n"
		"  uni2-sprite validate --project DIR [--json]\n"
		"  uni2-sprite build --project DIR --out OUTPUT_ROOT --id SLUG --name DISPLAY_NAME\n"
		"                    [--version V] [--author A] [--description D] [--palette FILE.pal]\n"
		"                    [--force] [--json]\n"
		"  uni2-sprite package validate --package DIR [--json]\n"
		"  uni2-sprite package install --package DIR --root UNI2_IM_DIR [--force] [--json]\n"
		"  uni2-sprite package list --root UNI2_IM_DIR [--json]\n"
		"  uni2-sprite bundle export --project DIR --out PATH [--format directory|zip|tar|tar.gz|tgz]\n"
		"                            [--id N] [--modified] [--no-palette] [--force] [--json]\n"
		"  uni2-sprite bundle import --project DIR --bundle PATH [--format F] [--accept-rgba]\n"
		"                            [--dry-run] [--force] [--json]\n"
		"  uni2-sprite bundle inspect --bundle PATH [--format F] [--json]\n"
		"  uni2-sprite bundle validate --project DIR --bundle PATH [--format F] [--accept-rgba]\n"
		"                             [--json]\n"
		"  uni2-sprite diagnostics export (--project DIR | --package DIR) --out DIR [--source working|original]\n"
		"                             [--palette original|active|embedded|custom] [--palette-file FILE.pal]\n"
		"                             [--label NAME] [--lang en|pt-BR|es] [--zip] [--force] [--json]\n"
		"  uni2-sprite game list --root GAME_DIR [--hashes] [--json]\n"
		"  uni2-sprite game import --root GAME_DIR --character chrNNN --out DIR [--source SEL]\n"
		"                           [--name NAME] [--palette FILE.pal] [--no-extract] [--json]\n"
		"  uni2-sprite lua run --script FILE [--project DIR] [--json]\n"
		"\n"
		"Exit codes: 0 success, 1 command or validation failure, 2 usage error.\n";
}

bool parseCli(int argc, char** argv, Cli& cli, std::string& error)
{
	for (int i = 1; i < argc; ++i)
	{
		std::string arg = argv[i];
		if (arg.size() > 2 && arg.compare(0, 2, "--") == 0)
		{
			std::string key = arg.substr(2);
			std::string value;
			bool inlineValue = false;
			const size_t eq = key.find('=');
			if (eq != std::string::npos)
			{
				value = key.substr(eq + 1);
				key = key.substr(0, eq);
				inlineValue = true;
			}
			if (flagOptions().count(key) != 0)
			{
				if (inlineValue)
				{
					error = "flag --" + key + " does not take a value";
					return false;
				}
				cli.flags.insert(key);
			}
			else if (valueOptions().count(key) != 0)
			{
				if (!inlineValue)
				{
					if (i + 1 >= argc)
					{
						error = "option --" + key + " requires a value";
						return false;
					}
					value = argv[++i];
				}
				if (cli.values.count(key) != 0)
				{
					error = "option --" + key + " was supplied more than once";
					return false;
				}
				cli.values[key] = value;
			}
			else
			{
				error = "unknown option --" + key;
				return false;
			}
		}
		else
		{
			cli.pos.push_back(arg);
		}
	}
	cli.json = cli.flag("json");
	return true;
}

int jsonError(const Cli& cli, const std::string& message)
{
	if (cli.json)
	{
		JsonWriter w;
		w.beginObject();
		w.field("ok", false);
		w.field("error", message);
		w.endObject();
		std::cout << w.str();
	}
	else
	{
		std::cerr << "error: " << message << "\n";
	}
	return 1;
}

bool parseInt(const std::string& text, int& out)
{
	if (text.empty())
		return false;
	char* end = nullptr;
	errno = 0;
	const long value = std::strtol(text.c_str(), &end, 10);
	if (errno != 0 || end == nullptr || *end != '\0' || value < -2147483647L || value > 2147483647L)
		return false;
	out = static_cast<int>(value);
	return true;
}

bool parseBackground(const Cli& cli, BackgroundStyle& style, std::string& error)
{
	std::string name = cli.value("background", "transparent");
	if (cli.flag("checker"))
		name = "checker";
	if (name == "transparent") { style = BackgroundStyle::Transparent; return true; }
	if (name == "checker") { style = BackgroundStyle::Checker; return true; }
	if (name == "dark") { style = BackgroundStyle::Dark; return true; }
	if (name == "light") { style = BackgroundStyle::Light; return true; }
	error = "unknown background '" + name + "' (expected transparent, checker, dark or light)";
	return false;
}

int parseScale(const Cli& cli, int& scale, std::string& error)
{
	scale = 1;
	if (!cli.has("scale"))
		return 1;
	if (!parseInt(cli.value("scale"), scale) || scale < 1 || scale > 32)
	{
		error = "--scale must be an integer between 1 and 32";
		return 0;
	}
	return 1;
}

// Returns the first missing required option or empty string.
std::string requireOptions(const Cli& cli, const std::vector<std::string>& keys)
{
	for (const std::string& key : keys)
	{
		if (!cli.has(key) || cli.value(key).empty())
			return "missing required option --" + key;
	}
	return {};
}

// ---------------------------------------------------------------------------

int cmdVersion(const Cli& cli)
{
	if (cli.json)
	{
		JsonWriter w;
		w.beginObject();
		w.field("ok", true);
		w.field("name", kProjectName);
		w.field("version", kVersion);
		w.field("generator", kGenerator);
		w.field("projectFormat", kProjectFormat);
		w.field("variantManifestFormat", kVariantManifestFormat);
#ifdef UNI2_SPRITE_HAVE_LUA
		w.field("luaOptionalAutomation", true);
#else
		w.field("luaOptionalAutomation", false);
#endif
		w.endObject();
		std::cout << w.str();
	}
	else
	{
		std::cout << kProjectName << " " << kVersion << "\n";
	}
	return 0;
}

int cmdInspect(const Cli& cli)
{
	if (cli.pos.size() < 3)
		return jsonError(cli, "usage: inspect cg|pat|ha6|pal <file>");
	const std::string kind = cli.pos[1];
	const std::string path = cli.pos[2];
	int limit = 20;
	if (cli.has("limit") && (!parseInt(cli.value("limit"), limit) || limit < 0))
		return jsonError(cli, "--limit must be a non-negative integer");

	if (kind == "cg")
	{
		std::vector<uint8_t> bytes;
		std::string detail;
		if (!fs::readFile(path, bytes, &detail))
			return jsonError(cli, detail);
		CgFile cg;
		if (!cg.parse(std::move(bytes), &detail))
			return jsonError(cli, detail);
		const CgFormatStats& s = cg.stats();
		if (cli.json)
		{
			JsonWriter w;
			w.beginObject();
			w.field("ok", true);
			w.field("kind", "cg");
			w.field("file", path);
			w.field("fileBytes", s.fileBytes);
			w.field("pages", s.pages);
			w.field("tableUnknown", s.tableUnknown);
			w.field("alignments", s.alignCount);
			w.field("images", s.imageCount);
			w.field("unusedImages", s.unusedImages);
			w.field("unsupportedImages", s.unsupportedImages);
			w.field("pixelBytes", s.pixelBytes);
			w.field("overlappingSpans", s.overlappingSpans);
			w.field("outOfBoundsSpans", s.outOfBoundsSpans);
			w.field("inPlaceSafe", s.inPlaceSafe);
			w.key("images");
			w.beginArray();
			for (size_t i = 0; i < cg.imageCount() && (limit == 0 || i < static_cast<size_t>(limit)); ++i)
			{
				const CgImageInfo& im = cg.image(i);
				w.beginObject();
				w.field("id", static_cast<int>(i));
				w.field("name", im.name);
				w.field("typeId", im.typeId);
				w.field("bpp", im.bpp);
				w.field("supported", im.supported);
				w.field("unused", im.unused);
				w.field("width", im.supported ? im.width() : 0);
				w.field("height", im.supported ? im.height() : 0);
				w.field("alignments", im.alignLength);
				w.field("issue", im.issue);
				w.endObject();
			}
			w.endArray();
			w.endObject();
			std::cout << w.str();
		}
		else
		{
			std::cout << "CG: " << path << "\n"
				<< "  bytes=" << s.fileBytes << " pages=" << s.pages << " images=" << s.imageCount
				<< " alignments=" << s.alignCount << " pixelBytes=" << s.pixelBytes << "\n"
				<< "  unused=" << s.unusedImages << " unsupported=" << s.unsupportedImages
				<< " overlaps=" << s.overlappingSpans << " outOfBounds=" << s.outOfBoundsSpans
				<< " inPlaceSafe=" << (s.inPlaceSafe ? "yes" : "no") << "\n";
			for (size_t i = 0; i < cg.imageCount() && (limit == 0 || i < static_cast<size_t>(limit)); ++i)
			{
				const CgImageInfo& im = cg.image(i);
				std::cout << "  [" << i << "] " << im.name << " type=" << im.typeId << " bpp=" << im.bpp;
				if (im.supported)
					std::cout << " " << im.width() << "x" << im.height() << " alignments=" << im.alignLength;
				else
					std::cout << " (" << im.issue << ")";
				std::cout << "\n";
			}
		}
		return 0;
	}

	if (kind == "pat")
	{
		std::vector<uint8_t> bytes;
		std::string detail;
		if (!fs::readFile(path, bytes, &detail))
			return jsonError(cli, detail);
		PatDocument pat;
		if (!parsePat(bytes, pat, &detail))
			return jsonError(cli, detail);
		if (cli.json)
		{
			JsonWriter w;
			w.beginObject();
			w.field("ok", true);
			w.field("kind", "pat");
			w.field("file", path);
			w.field("patterns", static_cast<uint64_t>(pat.patterns.size()));
			w.field("parts", static_cast<uint64_t>(pat.parts.size()));
			w.field("atlases", static_cast<uint64_t>(pat.atlases.size()));
			w.field("shapes", pat.shapeCount);
			w.field("complete", pat.complete);
			w.field("endOffset", static_cast<uint64_t>(pat.endOffset));
			w.key("atlasesList");
			w.beginArray();
			for (const PatAtlas& a : pat.atlases)
			{
				w.beginObject();
				w.field("id", a.id);
				w.field("name", a.name);
				w.field("width", a.width);
				w.field("height", a.height);
				w.field("format", a.format);
				w.endObject();
			}
			w.endArray();
			w.endObject();
			std::cout << w.str();
		}
		else
		{
			std::cout << "PAT: " << path << "\n  patterns=" << pat.patterns.size() << " parts=" << pat.parts.size()
				<< " atlases=" << pat.atlases.size() << " shapes=" << pat.shapeCount
				<< " complete=" << (pat.complete ? "yes" : "no") << "\n";
			for (const PatAtlas& a : pat.atlases)
				std::cout << "  atlas " << a.id << " " << a.name << " " << a.width << "x" << a.height
					<< " " << a.format << "\n";
		}
		return 0;
	}

	if (kind == "ha6")
	{
		std::vector<uint8_t> bytes;
		std::string detail;
		if (!fs::readFile(path, bytes, &detail))
			return jsonError(cli, detail);
		Ha6Document ha6;
		if (!parseHa6(bytes, ha6, &detail))
			return jsonError(cli, detail);
		size_t frames = 0;
		size_t layers = 0;
		size_t hitboxes = 0;
		size_t attackboxes = 0;
		for (const Ha6Sequence& s : ha6.sequences)
		{
			frames += s.frames.size();
			for (const Ha6Frame& f : s.frames)
			{
				layers += f.layers.size();
				hitboxes += static_cast<size_t>(f.hitboxCount);
				attackboxes += static_cast<size_t>(f.attackboxCount);
			}
		}
		if (cli.json)
		{
			JsonWriter w;
			w.beginObject();
			w.field("ok", true);
			w.field("kind", "ha6");
			w.field("file", path);
			w.field("readOnly", true);
			w.field("complete", ha6.complete);
			w.field("sequences", static_cast<uint64_t>(ha6.sequences.size()));
			w.field("frames", static_cast<uint64_t>(frames));
			w.field("layers", static_cast<uint64_t>(layers));
			w.field("hitboxRecords", static_cast<uint64_t>(hitboxes));
			w.field("attackboxRecords", static_cast<uint64_t>(attackboxes));
			w.key("sequenceList");
			w.beginArray();
			size_t emitted = 0;
			for (const Ha6Sequence& s : ha6.sequences)
			{
				if (limit > 0 && emitted >= static_cast<size_t>(limit))
					break;
				++emitted;
				size_t seqLayers = 0;
				for (const Ha6Frame& f : s.frames)
					seqLayers += f.layers.size();
				w.beginObject();
				w.field("id", s.id);
				w.field("name", asciiPreview(s.name));
				w.field("frames", static_cast<uint64_t>(s.frames.size()));
				w.field("layers", static_cast<uint64_t>(seqLayers));
				w.endObject();
			}
			w.endArray();
			w.endObject();
			std::cout << w.str();
		}
		else
		{
			std::cout << "HA6 (read-only): " << path << "\n  sequences=" << ha6.sequences.size()
				<< " frames=" << frames << " layers=" << layers << " hitboxRecords=" << hitboxes
				<< " attackboxRecords=" << attackboxes << " complete=" << (ha6.complete ? "yes" : "no") << "\n";
			size_t emitted = 0;
			for (const Ha6Sequence& s : ha6.sequences)
			{
				if (limit > 0 && emitted >= static_cast<size_t>(limit))
					break;
				++emitted;
				std::cout << "  [" << s.id << "] " << asciiPreview(s.name) << " frames=" << s.frames.size() << "\n";
			}
		}
		return 0;
	}

	if (kind == "pal")
	{
		std::vector<uint8_t> bytes;
		std::string detail;
		if (!fs::readFile(path, bytes, &detail))
			return jsonError(cli, detail);

		PaletteSet stock;
		if (pal::loadStock(bytes, stock, &detail))
		{
			if (cli.json)
			{
				JsonWriter w;
				w.beginObject();
				w.field("ok", true);
				w.field("kind", "pal");
				w.field("file", path);
				w.field("format", "stock");
				w.field("rows", static_cast<uint64_t>(stock.count()));
				w.field("bytes", static_cast<uint64_t>(bytes.size()));
				w.endObject();
				std::cout << w.str();
			}
			else
			{
				std::cout << "PAL: " << path << "\n  format=stock (character palette set) rows=" << stock.count()
					<< " bytes=" << bytes.size() << "\n";
			}
			return 0;
		}

		PaletteRow row;
		PaletteInfo info;
		if (!pal::parseFile(bytes, row, &info, &detail))
			return jsonError(cli, detail);
		if (cli.json)
		{
			JsonWriter w;
			w.beginObject();
			w.field("ok", true);
			w.field("kind", "pal");
			w.field("file", path);
			w.field("format", "custom");
			w.field("bytes", static_cast<uint64_t>(bytes.size()));
			w.field("name", info.name);
			w.field("creator", info.creator);
			w.field("description", info.description);
			w.key("colours");
			w.beginArray();
			for (int i = 0; i < 16; ++i)
			{
				char buf[16];
				std::snprintf(buf, sizeof(buf), "#%02x%02x%02x%02x", row.red(i), row.green(i), row.blue(i), row.alpha(i));
				w.value(std::string(buf));
			}
			w.endArray();
			w.endObject();
			std::cout << w.str();
		}
		else
		{
			std::cout << "PAL: " << path << "\n  format=custom (UNI2-IM palette) name=\"" << info.name << "\" bytes="
				<< bytes.size() << "\n";
		}
		return 0;
	}

	return jsonError(cli, "unknown inspect target '" + kind + "' (expected cg, pat, ha6 or pal)");
}

int loadProjectForCli(const Cli& cli, Project& project)
{
	const std::string message = requireOptions(cli, { "project" });
	if (!message.empty())
		return jsonError(cli, message);
	std::string detail;
	if (!loadProject(cli.value("project"), project, &detail))
		return jsonError(cli, detail);
	return 0;
}

int cmdProject(const Cli& cli)
{
	if (cli.pos.size() < 2)
		return jsonError(cli, "usage: project create|info ...");
	const std::string sub = cli.pos[1];

	if (sub == "create")
	{
		const std::string missing = requireOptions(cli, { "name", "cg", "out" });
		if (!missing.empty())
			return jsonError(cli, missing);
		CreateProjectOptions options;
		options.name = cli.value("name");
		options.projectDir = cli.value("out");
		options.cgPath = cli.value("cg");
		options.palPath = cli.value("pal");
		options.patPath = cli.value("pat");
		options.ha6Path = cli.value("ha6");
		options.cselCgPath = cli.value("csel");
		options.avaCgPath = cli.value("ava");
		options.palettePath = cli.value("palette");

		Project project;
		std::string detail;
		if (!createProject(options, project, &detail))
			return jsonError(cli, detail);

		ExtractionReport report;
		bool extracted = false;
		if (!cli.flag("no-extract"))
		{
			if (!extractAll(project, false, report, &detail))
				return jsonError(cli, "project created at " + project.root + " but extraction failed: " + detail);
			extracted = true;
		}

		if (cli.json)
		{
			JsonWriter w;
			w.beginObject();
			w.field("ok", true);
			w.field("project", project.root);
			w.field("name", project.name);
			w.field("characterId", project.characterId);
			w.field("characterName", project.characterName);
			w.field("sprites", static_cast<uint64_t>(project.catalog.sprites.size()));
			w.field("extracted", extracted);
			w.field("extractedCount", static_cast<uint64_t>(report.extracted));
			w.field("skippedUnsupported", static_cast<uint64_t>(report.skippedUnsupported));
			w.endObject();
			std::cout << w.str();
		}
		else
		{
			std::cout << "Created project '" << project.name << "' at " << project.root << "\n"
				<< "  character: " << project.characterName << " (" << project.characterId << ")\n"
				<< "  sprites: " << project.catalog.sprites.size()
				<< " (editable " << (project.catalog.sprites.size() - project.catalog.cgStats.unsupportedImages - project.catalog.cgStats.unusedImages)
				<< ", unused " << project.catalog.cgStats.unusedImages
				<< ", unsupported " << project.catalog.cgStats.unsupportedImages << ")\n";
			if (extracted)
				std::cout << "  extracted PNGs: " << report.extracted << " new, " << report.alreadyPresent
					<< " already present, " << report.skippedUnsupported << " skipped\n";
		}
		return 0;
	}

	if (sub == "info")
	{
		Project project;
		if (const int rc = loadProjectForCli(cli, project))
			return rc;
		const std::vector<int> edited = modifiedSpriteIds(project);
		if (cli.json)
		{
			JsonWriter w;
			w.beginObject();
			w.field("ok", true);
			w.field("project", project.root);
			w.field("name", project.name);
			w.field("characterId", project.characterId);
			w.field("characterNumber", project.characterNumber);
			w.field("characterName", project.characterName);
			w.field("characterFolder", project.characterFolder);
			w.field("sprites", static_cast<uint64_t>(project.catalog.sprites.size()));
			w.field("sequences", static_cast<uint64_t>(project.catalog.sequences.size()));
			w.field("editedSprites", static_cast<uint64_t>(edited.size()));
			w.field("inPlaceSafe", project.cgFile.inPlaceSafe());
			w.field("hasPat", project.catalog.hasPat);
			w.field("hasHa6", project.catalog.hasHa6);
			w.field("hasCselTemplate", !project.csel.file.empty());
			w.field("hasAvaTemplate", !project.ava.file.empty());
			w.field("hasStockPalette", project.catalog.hasPal);
			w.field("stockPaletteRows", project.catalog.stockPaletteRows);
			w.field("customPalette", project.hasCustomPalette);
			w.field("paletteName", project.hasCustomPalette ? project.customPaletteInfo.name : std::string());
			w.field("cgSha256", project.cg.sha256);
			w.field("cgBytes", project.cg.size);
			w.endObject();
			std::cout << w.str();
		}
		else
		{
			std::cout << "Project: " << project.name << "\n"
				<< "  path: " << project.root << "\n"
				<< "  character: " << project.characterName << " (" << project.characterId << ")\n"
				<< "  sprites: " << project.catalog.sprites.size() << ", animations: " << project.catalog.sequences.size()
				<< ", edited sprites: " << edited.size() << "\n"
				<< "  cg: " << project.cg.size << " bytes, sha256 " << project.cg.sha256 << "\n"
				<< "  files: pal=" << (!project.pal.file.empty() ? "yes" : "no")
				<< " pat=" << (!project.pat.file.empty() ? "yes" : "no")
				<< " ha6=" << (!project.ha6.file.empty() ? "yes" : "no")
				<< " csel=" << (!project.csel.file.empty() ? "yes" : "no")
				<< " ava=" << (!project.ava.file.empty() ? "yes" : "no") << "\n"
				<< "  palette: " << (project.hasCustomPalette ? project.customPaletteInfo.name + " (custom)" : "stock/default")
				<< "\n";
		}
		return 0;
	}

	return jsonError(cli, "unknown project subcommand '" + sub + "' (expected create or info)");
}

int cmdExtract(const Cli& cli)
{
	Project project;
	if (const int rc = loadProjectForCli(cli, project))
		return rc;
	std::string detail;
	if (cli.has("id"))
	{
		int id = -1;
		if (!parseInt(cli.value("id"), id))
			return jsonError(cli, "--id must be an integer");
		bool wrote = false;
		if (!extractSprite(project, id, cli.flag("force"), wrote, &detail))
			return jsonError(cli, detail);
		if (cli.json)
		{
			JsonWriter w;
			w.beginObject();
			w.field("ok", true);
			w.field("id", id);
			w.field("extracted", wrote);
			w.field("file", extractedSpritePath(project, id));
			w.endObject();
			std::cout << w.str();
		}
		else
		{
			std::cout << (wrote ? "Extracted " : "Already extracted or updated metadata for ") << "sprite " << id
				<< " -> " << extractedSpritePath(project, id) << "\n";
		}
		return 0;
	}

	ExtractionReport report;
	if (!extractAll(project, cli.flag("force"), report, &detail))
		return jsonError(cli, detail);
	if (cli.json)
	{
		JsonWriter w;
		w.beginObject();
		w.field("ok", true);
		w.field("total", static_cast<uint64_t>(report.total));
		w.field("extracted", static_cast<uint64_t>(report.extracted));
		w.field("alreadyPresent", static_cast<uint64_t>(report.alreadyPresent));
		w.field("skippedUnsupported", static_cast<uint64_t>(report.skippedUnsupported));
		w.endObject();
		std::cout << w.str();
	}
	else
	{
		std::cout << "Extraction complete: " << report.extracted << " written, " << report.alreadyPresent
			<< " already present, " << report.skippedUnsupported << " unsupported slots skipped (total "
			<< report.total << ")\n";
	}
	return 0;
}

int cmdList(const Cli& cli)
{
	Project project;
	if (const int rc = loadProjectForCli(cli, project))
		return rc;
	std::string needle = cli.value("filter");
	std::transform(needle.begin(), needle.end(), needle.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	const bool onlyModified = cli.flag("modified");

	JsonWriter w;
	if (cli.json)
	{
		w.beginObject();
		w.field("ok", true);
		w.key("sprites");
		w.beginArray();
	}
	size_t count = 0;
	for (const SpriteEntry& s : project.catalog.sprites)
	{
		const bool modified = isModified(project, s.id);
		if (onlyModified && !modified)
			continue;
		if (!needle.empty())
		{
			std::string name = s.name;
			std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			if (name.find(needle) == std::string::npos && std::to_string(s.id).find(needle) == std::string::npos)
				continue;
		}
		++count;
		if (cli.json)
		{
			w.beginObject();
			w.field("id", s.id);
			w.field("name", s.name);
			w.field("width", s.width);
			w.field("height", s.height);
			w.field("editable", s.editable);
			w.field("unused", s.unused);
			w.field("modified", modified);
			w.field("references", static_cast<uint64_t>(s.referenceCount));
			w.field("file", "extracted/sprites/" + [&] { char b[16]; std::snprintf(b, sizeof(b), "%04d.png", s.id); return std::string(b); }());
			w.field("issue", s.issue);
			w.endObject();
		}
		else
		{
			std::cout << (modified ? "* " : "  ");
			char buf[16];
			std::snprintf(buf, sizeof(buf), "%04d", s.id);
			std::cout << buf << "  " << s.name << "  " << s.width << "x" << s.height;
			if (!s.editable)
				std::cout << "  [" << (s.unused ? "unused" : "read-only") << "]";
			std::cout << "  refs=" << s.referenceCount << "\n";
		}
	}
	if (cli.json)
	{
		w.endArray();
		w.endObject();
		std::cout << w.str();
	}
	else
	{
		std::cout << count << " sprite(s)\n";
	}
	return 0;
}

int cmdExport(const Cli& cli, bool comparison)
{
	const std::string missing = requireOptions(cli, { "id", "out" });
	if (!missing.empty())
		return jsonError(cli, missing);
	Project project;
	if (const int rc = loadProjectForCli(cli, project))
		return rc;
	int id = -1;
	if (!parseInt(cli.value("id"), id))
		return jsonError(cli, "--id must be an integer");
	BackgroundStyle background;
	std::string detail;
	if (!parseBackground(cli, background, detail))
		return jsonError(cli, detail);
	int scale = 1;
	if (!parseScale(cli, scale, detail))
		return jsonError(cli, detail);
	const std::string outPath = cli.value("out");

	IndexedImage original;
	bool modified = false;
	IndexedImage working;
	if (!loadOriginalSprite(project, id, original, &detail) ||
		!loadWorkingSprite(project, id, working, modified, &detail))
		return jsonError(cli, detail);

	if (cli.flag("indexed"))
	{
		if (comparison)
			return jsonError(cli, "--indexed cannot be combined with compare");
		if (scale != 1 || cli.has("background") || cli.flag("checker"))
			return jsonError(cli, "--indexed writes the raw indexed PNG and cannot scale or add a background");
		IndexedImage image;
		if (cli.value("source", "working") == "original")
			image = original;
		else
			image = working;
		image.palette = workingPngPalette(project);
		if (!savePngIndexed(outPath, image, &detail))
			return jsonError(cli, detail);
		if (cli.json)
		{
			JsonWriter w;
			w.beginObject();
			w.field("ok", true);
			w.field("file", outPath);
			w.field("indexed", true);
			w.field("width", image.width);
			w.field("height", image.height);
			w.endObject();
			std::cout << w.str();
		}
		else
		{
			std::cout << "Wrote indexed PNG " << outPath << " (" << image.width << "x" << image.height << ")\n";
		}
		return 0;
	}

	const std::array<uint8_t, 1024>& palette = activePalette(project);
	auto render = [&](const IndexedImage& image) -> RgbaImage
	{
		RgbaImage rgba = indexedToRgba(image, palette.data(), false);
		RgbaImage composed;
		switch (background)
		{
		case BackgroundStyle::Checker: composed = compositeOnChecker(rgba, 8); break;
		case BackgroundStyle::Transparent: composed = rgba; break;
		case BackgroundStyle::Dark: composed = compositeOnColour(rgba, 22, 22, 27); break;
		case BackgroundStyle::Light: composed = compositeOnColour(rgba, 236, 236, 240); break;
		}
		return scaleNearest(composed, scale);
	};

	RgbaImage result;
	size_t changedPixels = 0;
	if (comparison)
	{
		RgbaImage left = render(original);
		RgbaImage right = render(working);
		result = sideBySide(left, right, std::max(4, scale * 2));
		for (size_t i = 0; i < working.indices.size() && i < original.indices.size(); ++i)
			if (working.indices[i] != original.indices[i])
				++changedPixels;
	}
	else
	{
		const IndexedImage& image = cli.value("source", "working") == "original" ? original : working;
		result = render(image);
	}
	if (!savePngRgba(outPath, result, &detail))
		return jsonError(cli, detail);

	if (cli.json)
	{
		JsonWriter w;
		w.beginObject();
		w.field("ok", true);
		w.field("file", outPath);
		w.field("id", id);
		w.field("comparison", comparison);
		w.field("width", result.width);
		w.field("height", result.height);
		w.field("scale", scale);
		w.field("modified", modified);
		w.field("changedPixels", static_cast<uint64_t>(changedPixels));
		w.endObject();
		std::cout << w.str();
	}
	else
	{
		std::cout << (comparison ? "Wrote comparison PNG " : "Wrote preview PNG ") << outPath << " ("
			<< result.width << "x" << result.height << ")\n";
	}
	return 0;
}

int cmdImport(const Cli& cli)
{
	const std::string missing = requireOptions(cli, { "id", "png" });
	if (!missing.empty())
		return jsonError(cli, missing);
	Project project;
	if (const int rc = loadProjectForCli(cli, project))
		return rc;
	int id = -1;
	if (!parseInt(cli.value("id"), id))
		return jsonError(cli, "--id must be an integer");
	ImportResult result;
	std::string detail;
	if (!importSpriteFile(project, id, cli.value("png"), cli.flag("accept-rgba"), result, &detail))
		return jsonError(cli, detail);
	if (cli.json)
	{
		JsonWriter w;
		w.beginObject();
		w.field("ok", true);
		w.field("id", id);
		w.field("changed", result.changed);
		w.field("changedPixels", static_cast<uint64_t>(result.changedPixels));
		w.field("modified", isModified(project, id));
		w.endObject();
		std::cout << w.str();
	}
	else
	{
		if (result.changed)
			std::cout << "Imported sprite " << id << ": " << result.changedPixels << " pixel(s) differ -> edits/sprites/"
				<< (id < 10 ? "000" : id < 100 ? "00" : id < 1000 ? "0" : "") << id << ".png\n";
		else
			std::cout << "Imported sprite " << id << ": identical to original, edit reverted\n";
	}
	return 0;
}

int cmdRevert(const Cli& cli)
{
	Project project;
	if (const int rc = loadProjectForCli(cli, project))
		return rc;
	std::string detail;
	if (cli.flag("all"))
	{
		const size_t count = revertAllSprites(project, &detail);
		if (!detail.empty())
			return jsonError(cli, detail);
		if (cli.json)
		{
			JsonWriter w;
			w.beginObject();
			w.field("ok", true);
			w.field("reverted", static_cast<uint64_t>(count));
			w.endObject();
			std::cout << w.str();
		}
		else
		{
			std::cout << "Reverted " << count << " edited sprite(s)\n";
		}
		return 0;
	}
	if (!cli.has("id"))
		return jsonError(cli, "revert requires --id N or --all");
	int id = -1;
	if (!parseInt(cli.value("id"), id))
		return jsonError(cli, "--id must be an integer");
	bool reverted = false;
	if (!revertSprite(project, id, reverted, &detail))
		return jsonError(cli, detail);
	if (cli.json)
	{
		JsonWriter w;
		w.beginObject();
		w.field("ok", true);
		w.field("id", id);
		w.field("reverted", reverted);
		w.endObject();
		std::cout << w.str();
	}
	else
	{
		std::cout << (reverted ? "Reverted sprite " : "Sprite was not edited: ") << id << "\n";
	}
	return 0;
}

int cmdPalette(const Cli& cli)
{
	if (cli.pos.size() < 2)
		return jsonError(cli, "usage: palette set|reset|info ...");
	const std::string sub = cli.pos[1];
	Project project;
	if (const int rc = loadProjectForCli(cli, project))
		return rc;
	std::string detail;
	if (sub == "set")
	{
		if (cli.value("pal").empty())
			return jsonError(cli, "missing required option --pal");
		if (!setProjectPalette(project, cli.value("pal"), &detail))
			return jsonError(cli, detail);
	}
	else if (sub == "reset")
	{
		if (!clearProjectPalette(project, &detail))
			return jsonError(cli, detail);
	}
	else if (sub != "info")
	{
		return jsonError(cli, "unknown palette subcommand '" + sub + "' (expected set, reset or info)");
	}

	if (cli.json)
	{
		JsonWriter w;
		w.beginObject();
		w.field("ok", true);
		w.field("customPalette", project.hasCustomPalette);
		w.field("paletteName", project.hasCustomPalette ? project.customPaletteInfo.name : std::string());
		w.field("creator", project.hasCustomPalette ? project.customPaletteInfo.creator : std::string());
		w.field("description", project.hasCustomPalette ? project.customPaletteInfo.description : std::string());
		w.field("source", project.hasCustomPalette ? "custom" : (project.catalog.previewPaletteFromStock ? "stock" : "embedded"));
		w.endObject();
		std::cout << w.str();
	}
	else
	{
		std::cout << "Palette: " << (project.hasCustomPalette ? project.customPaletteInfo.name + " (custom)" : "stock/default")
			<< "\n";
	}
	return 0;
}

int cmdValidate(const Cli& cli)
{
	Project project;
	if (const int rc = loadProjectForCli(cli, project))
		return rc;
	std::string detail;
	if (!integrityCheck(project, &detail))
		return jsonError(cli, detail);
	std::vector<uint8_t> rebuilt;
	ReconstructReport report;
	if (!reconstructProjectCg(project, rebuilt, report, &detail))
		return jsonError(cli, detail);
	if (!verifyProjectRoundTrip(project, &detail))
		return jsonError(cli, detail);
	if (cli.json)
	{
		JsonWriter w;
		w.beginObject();
		w.field("ok", true);
		w.field("project", project.root);
		w.field("characterId", project.characterId);
		w.field("sprites", static_cast<uint64_t>(report.totalSprites));
		w.field("editedSprites", static_cast<uint64_t>(report.editedSpriteIds.size()));
		w.field("changedBytes", report.changedBytes);
		w.field("editedPixelBytes", report.editedPixelBytes);
		w.field("originalCgSha256", report.originalSha256);
		w.field("rebuiltCgSha256", report.rebuiltSha256);
		w.field("validationPassed", report.validationPassed);
		w.field("roundTrip", true);
		w.key("editedIds");
		w.beginArray();
		for (int id : report.editedSpriteIds)
			w.value(id);
		w.endArray();
		w.endObject();
		std::cout << w.str();
	}
	else
	{
		std::cout << "Project validation passed\n"
			<< "  sprites=" << report.totalSprites << " edited=" << report.editedSpriteIds.size()
			<< " changedBytes=" << report.changedBytes << "\n"
			<< "  rebuilt sha256=" << report.rebuiltSha256 << " (round-trip stable)\n";
	}
	return 0;
}

int cmdBuild(const Cli& cli)
{
	const std::string missing = requireOptions(cli, { "out", "id", "name" });
	if (!missing.empty())
		return jsonError(cli, missing);
	Project project;
	if (const int rc = loadProjectForCli(cli, project))
		return rc;
	std::string detail;
	if (!integrityCheck(project, &detail))
		return jsonError(cli, detail);

	VariantPackageOptions options;
	options.outputRoot = cli.value("out");
	options.id = cli.value("id");
	options.name = cli.value("name");
	options.version = cli.value("version", "1.0.0");
	options.author = cli.value("author");
	options.description = cli.value("description");
	options.paletteOverride = cli.value("palette");
	options.overwrite = cli.flag("force");

	VariantBuildResult result;
	if (!buildVariantPackage(project, options, result, &detail))
		return jsonError(cli, detail);

	if (cli.json)
	{
		JsonWriter w;
		w.beginObject();
		w.field("ok", true);
		w.field("packageDir", result.packageDir);
		w.field("manifest", result.manifestPath);
		w.field("characterId", result.characterId);
		w.field("characterFolder", result.characterFolder);
		w.field("variantId", result.variantId);
		w.field("variantName", result.variantName);
		w.field("cgPath", result.cgPath);
		w.field("cgSha256", result.cgSha256);
		w.field("cgSize", result.cgSize);
		w.field("manifestFormat", result.manifestFormat);
		w.field("spriteCount", static_cast<uint64_t>(result.spriteCount));
		w.field("paletteIncluded", result.paletteIncluded);
		w.field("palettePath", result.palettePath);
		w.key("assets");
		w.beginArray();
		for (const VariantAssetResult& a : result.assets)
		{
			w.beginObject();
			w.field("target", a.target);
			w.field("path", a.path);
			w.field("size", a.size);
			w.field("sha256", a.sha256);
			w.field("images", a.images);
			w.endObject();
		}
		w.endArray();
		w.key("spriteIds");
		w.beginArray();
		for (int id : result.spriteIds)
			w.value(id);
		w.endArray();
		w.endObject();
		std::cout << w.str();
	}
	else
	{
		std::cout << "Built variation package: " << result.packageDir << "\n"
			<< "  variation: " << result.variantName << " [" << result.variantId << "]\n"
			<< "  character: " << result.characterFolder << " (" << result.characterId << ")\n"
			<< "  manifest format: " << result.manifestFormat << "\n"
			<< "  sprites overridden: " << result.spriteCount << "\n"
			<< "  cg payload: " << result.cgPath << " (" << result.cgSize << " bytes, sha256 "
			<< result.cgSha256 << ")\n";
		for (size_t i = 1; i < result.assets.size(); ++i)
			std::cout << "  extra asset: " << result.assets[i].target << " (" << result.assets[i].size << " bytes)\n";
		std::cout
			<< "  palette: " << (result.paletteIncluded ? result.palettePath : std::string("none")) << "\n";
	}
	return 0;
}

int cmdPackage(const Cli& cli)
{
	if (cli.pos.size() < 2)
		return jsonError(cli, "usage: package validate|install|list ...");
	const std::string sub = cli.pos[1];
	std::string detail;
	if (sub == "validate")
	{
		if (cli.value("package").empty())
			return jsonError(cli, "missing required option --package");
		VariantValidation v;
		if (!validateVariantPackage(cli.value("package"), v, &detail))
			return jsonError(cli, detail);
		if (cli.json)
		{
			JsonWriter w;
			w.beginObject();
			w.field("ok", true);
			w.field("packageDir", v.packageDir);
			w.field("manifestFormat", v.manifestFormat);
			w.field("spriteCount", static_cast<uint64_t>(v.spriteIds.size()));
			w.field("variantId", v.variantId);
			w.field("variantName", v.variantName);
			w.field("version", v.version);
			w.field("characterId", v.characterId);
			w.field("characterName", v.characterName);
			w.field("characterFolder", v.characterFolder);
			w.field("cgSha256", v.cgSha256);
			w.field("cgSize", v.cgSize);
			w.field("cgImages", v.cgImages);
			w.field("hasPalette", v.hasPalette);
			w.field("paletteSha256", v.paletteSha256);
			w.key("assets");
			w.beginArray();
			for (const VariantAssetValidation& a : v.assets)
			{
				w.beginObject();
				w.field("target", a.target);
				w.field("path", a.path);
				w.field("size", a.size);
				w.field("sha256", a.sha256);
				w.field("images", a.images);
				w.endObject();
			}
			w.endArray();
			w.key("targetPaths");
			w.beginArray();
			for (const std::string& t : v.targetPaths)
				w.value(t);
			w.endArray();
			w.key("spriteIds");
			w.beginArray();
			for (int id : v.spriteIds)
				w.value(id);
			w.endArray();
			w.endObject();
			std::cout << w.str();
		}
		else
		{
			std::cout << "Valid variation package: " << v.variantName << " [" << v.variantId << "]\n"
				<< "  character: " << v.characterName << " (" << v.characterId << ")\n"
				<< "  manifest format: " << v.manifestFormat << "\n"
				<< "  target: " << (v.targetPaths.empty() ? std::string() : v.targetPaths[0]) << "\n";
			for (size_t i = 1; i < v.targetPaths.size(); ++i)
				std::cout << "  extra target: " << v.targetPaths[i] << "\n";
			std::cout << "  sprite overrides: " << v.spriteIds.size() << ", palette: " << (v.hasPalette ? "palette.pal" : "none") << "\n";
		}
		return 0;
	}
	if (sub == "install")
	{
		const std::string missing = requireOptions(cli, { "package", "root" });
		if (!missing.empty())
			return jsonError(cli, missing);
		std::string installed;
		if (!installVariantPackage(cli.value("package"), cli.value("root"), cli.flag("force"), installed, &detail))
			return jsonError(cli, detail);
		if (cli.json)
		{
			JsonWriter w;
			w.beginObject();
			w.field("ok", true);
			w.field("installedPath", installed);
			w.endObject();
			std::cout << w.str();
		}
		else
		{
			std::cout << "Installed variation package to " << installed << "\n"
				<< "  (loaded in-game by the Uni2-ModSprites-Addon UNI2-IM add-on)\n";
		}
		return 0;
	}
	if (sub == "list")
	{
		if (cli.value("root").empty())
			return jsonError(cli, "missing required option --root");
		std::vector<InstalledVariantInfo> entries;
		if (!listInstalledVariants(cli.value("root"), entries, &detail))
			return jsonError(cli, detail);
		if (cli.json)
		{
			JsonWriter w;
			w.beginObject();
			w.field("ok", true);
			w.key("variants");
			w.beginArray();
			for (const InstalledVariantInfo& e : entries)
			{
				w.beginObject();
				w.field("valid", e.valid);
				w.field("characterFolder", e.characterFolder);
				w.field("characterId", e.characterId);
				w.field("variantId", e.variantId);
				w.field("variantName", e.variantName);
				w.field("path", e.path);
				w.field("problem", e.problem);
				w.endObject();
			}
			w.endArray();
			w.endObject();
			std::cout << w.str();
		}
		else
		{
			for (const InstalledVariantInfo& e : entries)
			{
				std::cout << (e.valid ? "  [valid] " : "  [invalid] ") << e.characterFolder << " / "
					<< e.variantName << (e.valid ? " (" + e.variantId + ")" : " - " + e.problem) << "\n";
			}
			std::cout << entries.size() << " variation package(s) under " << cli.value("root") << "\n";
		}
		return 0;
	}
	return jsonError(cli, "unknown package subcommand '" + sub + "' (expected validate, install or list)");
}

void writeCandidateJson(JsonWriter& w, const GameCharacterCandidate& candidate, bool includeHash)
{
	w.beginObject();
	w.field("source", candidate.source);
	w.field("directory", candidate.directory);
	w.field("relativeDirectory", candidate.relativeDirectory);
	w.field("hasCg", candidate.hasCg);
	w.field("hasPal", candidate.hasPal);
	w.field("hasPat", candidate.hasPat);
	w.field("hasHa6", candidate.hasHa6);
	w.field("cgSize", candidate.cgSize);
	w.field("palSize", candidate.palSize);
	w.field("patSize", candidate.patSize);
	w.field("ha6Size", candidate.ha6Size);
	if (includeHash)
		w.field("cgSha256", candidate.cgSha256);
	w.endObject();
}

int cmdBundle(const Cli& cli)
{
	if (cli.pos.size() < 2)
		return jsonError(cli, "usage: bundle export|import|inspect ...");
	const std::string sub = cli.pos[1];
	std::string detail;

	if (sub == "export")
	{
		const std::string missing = requireOptions(cli, { "out" });
		if (!missing.empty())
			return jsonError(cli, missing);
		Project project;
		if (const int rc = loadProjectForCli(cli, project))
			return rc;
		BundleExportOptions options;
		options.outputPath = cli.value("out");
		options.format = cli.value("format");
		options.overwrite = cli.flag("force");
		options.includePalette = !cli.flag("no-palette");
		options.onlyModified = cli.flag("modified");
		if (cli.has("id"))
		{
			int id = -1;
			if (!parseInt(cli.value("id"), id))
				return jsonError(cli, "--id must be an integer");
			options.ids.push_back(id);
		}
		BundleExportResult result;
		if (!exportBundle(project, options, result, &detail))
			return jsonError(cli, detail);
		if (cli.json)
		{
			JsonWriter w;
			w.beginObject();
			w.field("ok", true);
			w.field("path", result.path);
			w.field("format", result.format);
			w.field("manifestSha256", result.manifestSha256);
			w.field("spriteCount", result.spriteCount);
			w.field("modifiedCount", result.modifiedCount);
			w.field("pngEntries", result.pngEntries);
			w.field("archiveBytes", result.archiveBytes);
			w.field("paletteIncluded", result.paletteIncluded);
			w.key("spriteIds");
			w.beginArray();
			for (int id : result.spriteIds)
				w.value(id);
			w.endArray();
			w.endObject();
			std::cout << w.str();
		}
		else
		{
			std::cout << "Exported sprite bundle (" << result.format << "): " << result.path << "\n"
				<< "  sprites: " << result.spriteCount << " (" << result.modifiedCount << " modified), png entries: "
				<< result.pngEntries << "\n"
				<< "  palette included: " << (result.paletteIncluded ? "yes" : "no") << "\n"
				<< "  manifest sha256: " << result.manifestSha256 << "\n";
		}
		return 0;
	}

	if (sub == "import")
	{
		const std::string missing = requireOptions(cli, { "bundle" });
		if (!missing.empty())
			return jsonError(cli, missing);
		Project project;
		if (const int rc = loadProjectForCli(cli, project))
			return rc;
		BundleImportOptions options;
		options.bundlePath = cli.value("bundle");
		options.format = cli.value("format");
		options.acceptRgba = cli.flag("accept-rgba");
		options.overwriteExistingEdits = cli.flag("force");
		options.dryRun = cli.flag("dry-run");
		BundleImportResult result;
		if (!importBundle(project, options, result, &detail))
			return jsonError(cli, detail);
		if (cli.json)
		{
			JsonWriter w;
			w.beginObject();
			w.field("ok", true);
			w.field("bundle", result.bundlePath);
			w.field("format", result.format);
			w.field("characterId", result.characterId);
			w.field("entries", result.entries);
			w.field("edited", result.edited);
			w.field("reverted", result.reverted);
			w.field("unchanged", result.unchanged);
			w.field("changedPixels", result.changedPixels);
			w.field("dryRun", result.dryRun);
			w.field("palettePresent", result.palettePresent);
			w.field("paletteApplied", result.paletteApplied);
			auto writeIds = [&](const char* key, const std::vector<int>& ids) {
				w.key(key);
				w.beginArray();
				for (int id : ids)
					w.value(id);
				w.endArray();
			};
			writeIds("editedIds", result.editedIds);
			writeIds("revertedIds", result.revertedIds);
			writeIds("unchangedIds", result.unchangedIds);
			w.endObject();
			std::cout << w.str();
		}
		else
		{
			std::cout << (result.dryRun ? "Bundle import dry run" : "Imported bundle") << " (" << result.format
				<< "): " << result.bundlePath << "\n"
				<< "  character: " << result.characterId << ", entries: " << result.entries << "\n"
				<< "  edited: " << result.edited << ", reverted: " << result.reverted
				<< ", unchanged: " << result.unchanged << ", changed pixels: " << result.changedPixels << "\n"
				<< "  palette: " << (result.palettePresent ? "declared" : "not declared")
				<< (result.paletteApplied ? ", applied to project" : ", project palette kept") << "\n";
		}
		return 0;
	}

	if (sub == "inspect")
	{
		if (cli.value("bundle").empty())
			return jsonError(cli, "missing required option --bundle");
		BundleInspectResult result;
		if (!inspectBundle(cli.value("bundle"), cli.value("format"), result, &detail))
			return jsonError(cli, detail);
		if (cli.json)
		{
			JsonWriter w;
			w.beginObject();
			w.field("ok", true);
			w.field("path", result.path);
			w.field("format", result.format);
			w.key("manifest");
			w.beginObject();
			w.field("format", result.manifest.format);
			w.field("kind", result.manifest.kind);
			w.field("generator", result.manifest.generator);
			w.field("characterId", result.manifest.characterId);
			w.field("characterName", result.manifest.characterName);
			w.field("characterFolder", result.manifest.characterFolder);
			w.field("projectName", result.manifest.projectName);
			w.field("sourceCgSha256", result.manifest.sourceCgSha256);
			w.field("customPalette", result.manifest.customPalette);
			w.field("paletteName", result.manifest.paletteName);
			w.field("paletteFile", result.manifest.paletteFile);
			w.key("sprites");
			w.beginArray();
			for (const BundleManifestEntry& entry : result.manifest.sprites)
			{
				w.beginObject();
				w.field("id", entry.id);
				w.field("name", entry.name);
				w.field("width", entry.width);
				w.field("height", entry.height);
				w.field("modified", entry.modified);
				w.field("file", entry.file);
				w.field("size", entry.size);
				w.field("sha256", entry.sha256);
				w.endObject();
			}
			w.endArray();
			w.endObject();
			w.field("fileCount", result.fileCount);
			w.field("pngCount", result.pngCount);
			w.field("totalBytes", result.totalBytes);
			w.field("paletteIncluded", result.paletteIncluded);
			w.field("modifiedSinceExport", result.modifiedSinceExport);
			w.key("entries");
			w.beginArray();
			for (const BundleEntrySummary& entry : result.entries)
			{
				w.beginObject();
				w.field("path", entry.path);
				w.field("kind", entry.kind);
				w.field("size", entry.size);
				w.field("sha256", entry.sha256);
				w.field("id", entry.id);
				w.field("width", entry.width);
				w.field("height", entry.height);
				w.field("manifestHashMatches", entry.manifestHashMatches);
				w.endObject();
			}
			w.endArray();
			w.key("warnings");
			w.beginArray();
			for (const std::string& warning : result.warnings)
				w.value(warning);
			w.endArray();
			w.endObject();
			std::cout << w.str();
		}
		else
		{
			std::cout << "Bundle (" << result.format << "): " << result.path << "\n"
				<< "  character: " << result.manifest.characterName << " (" << result.manifest.characterId << ")\n"
				<< "  files: " << result.fileCount << ", sprites: " << result.pngCount << ", bytes: "
				<< result.totalBytes << "\n"
				<< "  palette included: " << (result.paletteIncluded ? "yes" : "no") << "\n"
				<< "  modified since export: " << (result.modifiedSinceExport ? "yes" : "no") << "\n";
			for (const std::string& warning : result.warnings)
				std::cout << "  warning: " << warning << "\n";
		}
		return 0;
	}

	if (sub == "validate")
	{
		if (cli.value("bundle").empty())
			return jsonError(cli, "missing required option --bundle");
		Project project;
		if (const int rc = loadProjectForCli(cli, project))
			return rc;
		BundleValidationResult result;
		if (!validateBundle(project, cli.value("bundle"), cli.value("format"), cli.flag("accept-rgba"),
			result, &detail))
			return jsonError(cli, detail);
		if (cli.json)
		{
			JsonWriter w;
			w.beginObject();
			w.field("ok", result.valid);
			w.field("valid", result.valid);
			w.field("path", result.path);
			w.field("format", result.format);
			w.field("characterId", result.characterId);
			w.field("projectCharacterId", result.projectCharacterId);
			w.field("acceptRgba", result.acceptRgba);
			w.field("errorCount", static_cast<uint64_t>(result.errorCount));
			w.field("warningCount", static_cast<uint64_t>(result.warningCount));
			w.field("spriteCount", static_cast<uint64_t>(result.spriteCount));
			w.field("validSpriteCount", static_cast<uint64_t>(result.validSpriteCount));
			w.field("invalidSpriteCount", static_cast<uint64_t>(result.invalidSpriteCount));
			w.key("issues");
			w.beginArray();
			for (const BundleIssue& issue : result.issues)
			{
				w.beginObject();
				w.field("code", issue.code);
				w.field("severity", issue.severity);
				w.field("scope", issue.scope);
				w.field("spriteId", issue.spriteId);
				w.field("file", issue.file);
				w.field("message", issue.message);
				w.endObject();
			}
			w.endArray();
			w.key("sprites");
			w.beginArray();
			for (const BundleSpriteValidation& sprite : result.sprites)
			{
				w.beginObject();
				w.field("id", sprite.id);
				w.field("name", sprite.name);
				w.field("file", sprite.file);
				w.field("present", sprite.present);
				w.field("projectSpriteFound", sprite.projectSpriteFound);
				w.field("manifestWidth", sprite.manifestWidth);
				w.field("manifestHeight", sprite.manifestHeight);
				w.field("actualWidth", sprite.actualWidth);
				w.field("actualHeight", sprite.actualHeight);
				w.field("projectWidth", sprite.projectWidth);
				w.field("projectHeight", sprite.projectHeight);
				w.field("colorType", sprite.colorType);
				w.field("bitDepth", sprite.bitDepth);
				w.field("indexed", sprite.indexed);
				w.field("mappedFromRgba", sprite.mappedFromRgba);
				w.field("sizeMatches", sprite.sizeMatches);
				w.field("hashMatches", sprite.hashMatches);
				w.field("pixelCount", sprite.pixelCount);
				w.field("changedPixels", sprite.changedPixels);
				w.field("outsideSpanNonZero", sprite.outsideSpanNonZero);
				w.field("semiTransparentPixels", sprite.semiTransparentPixels);
				w.field("unmatchedColors", static_cast<uint64_t>(sprite.unmatchedColors));
				w.field("unmatchedPixels", sprite.unmatchedPixels);
				w.field("ambiguousColors", static_cast<uint64_t>(sprite.ambiguousColors));
				w.field("ambiguousPixels", sprite.ambiguousPixels);
				w.field("representable", sprite.representable);
				w.field("valid", sprite.valid);
				w.key("issues");
				w.beginArray();
				for (const BundleIssue& issue : sprite.issues)
				{
					w.beginObject();
					w.field("code", issue.code);
					w.field("severity", issue.severity);
					w.field("scope", issue.scope);
					w.field("spriteId", issue.spriteId);
					w.field("file", issue.file);
					w.field("message", issue.message);
					w.endObject();
				}
				w.endArray();
				w.endObject();
			}
			w.endArray();
			w.field("writesPerformed", false);
			w.endObject();
			std::cout << w.str();
		}
		else
		{
			std::cout << "Bundle validation " << (result.valid ? "passed" : "failed") << " (" << result.format
				<< "): " << result.path << "\n"
				<< "  character: " << (result.characterId.empty() ? std::string("?") : result.characterId)
				<< " (project " << result.projectCharacterId << "), accept-rgba: "
				<< (result.acceptRgba ? "yes" : "no") << "\n"
				<< "  sprites: " << result.spriteCount << " (" << result.validSpriteCount << " valid, "
				<< result.invalidSpriteCount << " invalid), errors: " << result.errorCount
				<< ", warnings: " << result.warningCount << "\n";
			auto printIssues = [&](const std::vector<BundleIssue>& issues, const std::string& prefix) {
				for (const BundleIssue& issue : issues)
					std::cout << "  " << prefix << issue.severity << " [" << issue.code << "] "
						<< (issue.file.empty() ? std::string("bundle") : issue.file) << ": "
						<< issue.message << "\n";
			};
			printIssues(result.issues, "");
			for (const BundleSpriteValidation& sprite : result.sprites)
				printIssues(sprite.issues, "sprite " + std::to_string(sprite.id) + " ");
			if (!result.valid)
				std::cout << "  bundle cannot be imported as-is; fix the listed errors and validate again\n";
		}
		return result.valid ? 0 : 1;
	}

	return jsonError(cli, "unknown bundle subcommand '" + sub + "' (expected export, import, inspect or validate)");
}

int cmdGame(const Cli& cli)
{
	if (cli.pos.size() < 2)
		return jsonError(cli, "usage: game list|import ...");
	const std::string sub = cli.pos[1];
	std::string detail;

	if (sub == "list")
	{
		if (cli.value("root").empty())
			return jsonError(cli, "missing required option --root");
		const bool includeHashes = cli.flag("hashes");
		GameScanResult result;
		if (!scanGameInstall(cli.value("root"), result, includeHashes, &detail))
			return jsonError(cli, detail);
		if (cli.json)
		{
			JsonWriter w;
			w.beginObject();
			w.field("ok", true);
			w.field("gameRoot", result.gameRoot);
			w.field("candidateCount", result.candidateCount);
			w.key("characters");
			w.beginArray();
			for (const GameCharacterInfo& character : result.characters)
			{
				w.beginObject();
				w.field("characterId", character.characterId);
				w.field("number", character.number);
				w.field("name", character.characterName);
				w.field("folder", character.characterFolder);
				w.key("candidates");
				w.beginArray();
				for (const GameCharacterCandidate& candidate : character.candidates)
					writeCandidateJson(w, candidate, includeHashes);
				w.endArray();
				w.endObject();
			}
			w.endArray();
			w.endObject();
			std::cout << w.str();
		}
		else
		{
			std::cout << "Game data under " << result.gameRoot << ": " << result.characters.size()
				<< " character(s), " << result.candidateCount << " folder(s)\n";
			for (const GameCharacterInfo& character : result.characters)
			{
				std::cout << "  " << character.characterId << " " << character.characterName << "\n";
				for (const GameCharacterCandidate& candidate : character.candidates)
				{
					std::cout << "    " << candidate.source << ": " << candidate.directory
						<< " [cg=" << candidate.cgSize;
					if (candidate.hasPal)
						std::cout << " pal=" << candidate.palSize;
					if (candidate.hasPat)
						std::cout << " pat=" << candidate.patSize;
					if (candidate.hasHa6)
						std::cout << " ha6=" << candidate.ha6Size;
					std::cout << "]";
					if (includeHashes)
						std::cout << " sha256=" << candidate.cgSha256;
					std::cout << "\n";
				}
			}
		}
		return 0;
	}

	if (sub == "import")
	{
		const std::string missing = requireOptions(cli, { "root", "character", "out" });
		if (!missing.empty())
			return jsonError(cli, missing);
		GameImportOptions options;
		options.gameRoot = cli.value("root");
		options.characterId = cli.value("character");
		options.source = cli.value("source");
		options.projectDir = cli.value("out");
		options.name = cli.value("name");
		options.palettePath = cli.value("palette");
		options.extract = !cli.flag("no-extract");
		GameImportResult result;
		if (!importGameCharacter(options, result, &detail))
			return jsonError(cli, detail);
		if (cli.json)
		{
			JsonWriter w;
			w.beginObject();
			w.field("ok", true);
			w.field("project", result.projectDir);
			w.field("name", result.projectName);
			w.field("characterId", result.characterId);
			w.field("characterName", result.characterName);
			w.field("characterFolder", result.characterFolder);
			w.key("source");
			writeCandidateJson(w, result.source, false);
			w.field("sprites", result.sprites);
			w.field("extracted", result.extracted);
			w.field("alreadyPresent", result.alreadyPresent);
			w.field("skippedUnsupported", result.skippedUnsupported);
			w.endObject();
			std::cout << w.str();
		}
		else
		{
			std::cout << "Imported " << result.characterName << " (" << result.characterId << ") from "
				<< result.source.source << " into " << result.projectDir << "\n"
				<< "  source folder: " << result.source.directory << "\n"
				<< "  sprites: " << result.sprites << ", extracted: " << result.extracted
				<< ", already present: " << result.alreadyPresent
				<< ", skipped unsupported: " << result.skippedUnsupported << "\n";
		}
		return 0;
	}

	return jsonError(cli, "unknown game subcommand '" + sub + "' (expected list or import)");
}

int cmdDiagnostics(const Cli& cli)
{
	if (cli.pos.size() < 2 || cli.pos[1] != "export")
		return jsonError(cli, "usage: diagnostics export (--project DIR | --package DIR) --out DIR ...");
	const bool hasProject = cli.has("project");
	const bool hasPackage = cli.has("package");
	if (hasProject == hasPackage)
		return jsonError(cli, "diagnostics export requires exactly one of --project DIR or --package DIR");
	const std::string missing = requireOptions(cli, { "out" });
	if (!missing.empty())
		return jsonError(cli, missing);

	DiagnosticsOptions options;
	options.outputDir = cli.value("out");
	options.label = cli.value("label");
	options.language = cli.value("lang", "en");
	options.paletteMode = cli.value("palette", "original");
	options.paletteFile = cli.value("palette-file");
	options.spriteSource = cli.value("source", "working");
	options.createZip = cli.flag("zip");
	options.overwrite = cli.flag("force");

	DiagnosticsResult result;
	std::string detail;
	bool ok = false;
	if (hasProject)
	{
		Project project;
		if (!loadProject(cli.value("project"), project, &detail))
			return jsonError(cli, detail);
		ok = exportProjectDiagnostics(project, options, result, &detail);
	}
	else
	{
		ok = exportPackageDiagnostics(cli.value("package"), options, result, &detail);
	}
	if (!ok)
		return jsonError(cli, detail);

	if (cli.json)
	{
		JsonWriter w;
		w.beginObject();
		w.field("ok", true);
		w.field("outputDir", result.outputDir);
		w.field("label", result.label);
		w.field("language", result.language);
		w.field("sourceKind", result.sourceKind);
		w.field("sourceName", result.sourceName);
		w.field("characterId", result.characterId);
		w.field("characterName", result.characterName);
		w.field("spriteSource", result.spriteSource);
		w.field("paletteMode", result.paletteMode);
		w.field("paletteFile", result.paletteFile);
		w.field("paletteSha256", result.paletteSha256);
		w.field("paletteRows", result.paletteRows);
		w.field("paletteUsedRow", result.paletteUsedRow);
		w.field("paletteDescription", result.paletteDescription);
		w.field("diagnosticPalette", result.diagnosticPalette);
		w.field("chart", result.chart);
		w.field("overview", result.overview);
		w.field("indexCountsCsv", result.indexCountsCsv);
		w.field("layout", result.layout);
		w.field("readme", result.readme);
		w.field("manifest", result.manifest);
		w.field("manifestSha256", result.manifestSha256);
		w.field("manifestBytes", result.manifestBytes);
		w.field("sprites", static_cast<uint64_t>(result.spriteCount));
		w.field("totalPixels", result.totalPixels);
		w.field("opaquePixels", result.opaquePixels);
		w.field("transparentPixels", result.transparentPixels);
		w.field("usedIndices", static_cast<uint64_t>(result.usedIndexList.size()));
		w.key("usedIndexList");
		w.beginArray();
		for (int idx : result.usedIndexList)
			w.value(idx);
		w.endArray();
		w.field("maskCount", static_cast<uint64_t>(result.maskCount));
		w.field("maskSheetWidth", result.maskSheetWidth);
		w.field("maskSheetHeight", result.maskSheetHeight);
		w.field("overviewWidth", result.overviewWidth);
		w.field("overviewHeight", result.overviewHeight);
		w.key("maskFiles");
		w.beginArray();
		for (const std::string& file : result.maskFiles)
			w.value(file);
		w.endArray();
		w.key("files");
		w.beginArray();
		for (const DiagnosticsFileInfo& info : result.files)
		{
			w.beginObject();
			w.field("path", info.path);
			w.field("bytes", info.bytes);
			w.field("sha256", info.sha256);
			w.endObject();
		}
		w.endArray();
		w.field("totalBytes", result.totalBytes);
		w.field("zipPath", result.zipPath);
		w.field("zipBytes", result.zipBytes);
		w.field("zipSha256", result.zipSha256);
		w.endObject();
		std::cout << w.str();
	}
	else
	{
		std::cout << "Diagnostics exported: " << result.outputDir << "\n"
			<< "  character: " << result.characterName << " (" << result.characterId << ")\n"
			<< "  source: " << result.sourceKind << " \"" << result.sourceName << "\" (" << result.spriteSource
			<< ")\n"
			<< "  palette: " << result.paletteMode << " -> " << result.paletteFile << " ("
			<< result.paletteRows << " row(s), row 0)\n"
			<< "  sprites: " << result.spriteCount << ", pixels: " << result.totalPixels << " (visible "
			<< result.opaquePixels << ", transparent " << result.transparentPixels << ")\n"
			<< "  used indices: " << result.usedIndexList.size() << ", masks: " << result.maskCount
			<< " (" << result.maskSheetWidth << "x" << result.maskSheetHeight << ")\n"
			<< "  overview: " << result.overviewWidth << "x" << result.overviewHeight << ", files: "
			<< result.files.size() + 1 << ", bytes: " << result.totalBytes << "\n";
		if (!result.zipPath.empty())
			std::cout << "  zip: " << result.zipPath << " (" << result.zipBytes << " bytes)\n";
	}
	return 0;
}

int cmdLua(const Cli& cli)
{
#ifndef UNI2_SPRITE_HAVE_LUA
	(void)cli;
	return jsonError(cli, "lua support was not compiled in (UNI2_SPRITE_ENABLE_LUA=OFF)");
#else
	if (cli.pos.size() < 2 || cli.pos[1] != "run")
		return jsonError(cli, "usage: lua run --script FILE [--project DIR] [--json]");
	if (cli.value("script").empty())
		return jsonError(cli, "missing required option --script");

	Project project;
	bool hasProject = false;
	if (cli.has("project"))
	{
		std::string detail;
		if (!loadProject(cli.value("project"), project, &detail))
			return jsonError(cli, detail);
		hasProject = true;
	}

	LuaSandboxLimits limits;
	LuaRunResult result;
	const bool executed = runLuaScriptFile(cli.value("script"), hasProject ? &project : nullptr, limits, result);

	if (cli.json)
	{
		JsonWriter w;
		w.beginObject();
		w.field("ok", executed && result.ok);
		w.field("exitCode", result.exitCode);
		w.field("memoryPeak", static_cast<uint64_t>(result.memoryPeak));
		w.field("instructions", result.instructions);
		w.field("error", result.error);
		w.key("logs");
		w.beginArray();
		for (const std::string& line : result.logs)
			w.value(line);
		w.endArray();
		w.key("failures");
		w.beginArray();
		for (const std::string& line : result.failures)
			w.value(line);
		w.endArray();
		w.endObject();
		std::cout << w.str();
	}
	else
	{
		for (const std::string& line : result.logs)
			std::cout << line << "\n";
		for (const std::string& line : result.failures)
			std::cerr << "FAIL: " << line << "\n";
		if (!result.error.empty())
			std::cerr << "error: " << result.error << "\n";
		if (executed && result.ok)
			std::cout << "Lua script passed (instructions=" << result.instructions << ")\n";
	}
	return executed && result.ok ? 0 : 1;
#endif
}

} // namespace

int main(int argc, char** argv)
{
	Cli cli;
	std::string parseError;
	if (!parseCli(argc, argv, cli, parseError))
	{
		std::cerr << "error: " << parseError << "\n\n" << usage();
		return 2;
	}
	if (cli.flag("help") || cli.pos.empty())
	{
		std::cout << usage();
		return cli.pos.empty() && !cli.flag("help") ? 2 : 0;
	}

	const std::string command = cli.pos[0];
	if (command == "version")
		return cmdVersion(cli);
	if (command == "inspect")
		return cmdInspect(cli);
	if (command == "project")
		return cmdProject(cli);
	if (command == "extract")
		return cmdExtract(cli);
	if (command == "list")
		return cmdList(cli);
	if (command == "export")
		return cmdExport(cli, false);
	if (command == "compare")
		return cmdExport(cli, true);
	if (command == "import")
		return cmdImport(cli);
	if (command == "revert")
		return cmdRevert(cli);
	if (command == "palette")
		return cmdPalette(cli);
	if (command == "validate")
		return cmdValidate(cli);
	if (command == "build")
		return cmdBuild(cli);
	if (command == "package")
		return cmdPackage(cli);
	if (command == "bundle")
		return cmdBundle(cli);
	if (command == "game")
		return cmdGame(cli);
	if (command == "diagnostics")
		return cmdDiagnostics(cli);
	if (command == "lua")
		return cmdLua(cli);

	std::cerr << "error: unknown command '" << command << "'\n\n" << usage();
	return 2;
}
