#include "McpServer.h"

#include "sprite/Fs.h"
#include "sprite/Version.h"

#include <cstdlib>
#include <iostream>
#include <string>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#ifndef UNI2_MCP_DEFAULT_DOMAIN
#define UNI2_MCP_DEFAULT_DOMAIN "all"
#endif

namespace {

using namespace uni2;
using namespace uni2::mcp;

void printUsage(const std::string& serverName)
{
	std::cout
		<< serverName << " " << kVersion << " - MCP stdio server for Uni2-ModSprites-Addon\n\n"
		<< "Usage: " << serverName << " [options]\n\n"
		<< "Options:\n"
		<< "  --domain <name>        Expose only one domain: all, projects, formats, sprites, animations,\n"
		<< "                         palettes, reconstruction, characters, variations, bundles, scripts, knowledge\n"
		<< "                         (default: " << UNI2_MCP_DEFAULT_DOMAIN << ")\n"
		<< "  --audit-log <path>     Append JSONL audit entries to <path> (empty or --no-audit disables)\n"
		<< "  --no-audit             Disable the audit log\n"
		<< "  --server-name <name>   Override the MCP serverInfo name\n"
		<< "  --list-tools           Print the exposed tools and their schemas as JSON, then exit\n"
		<< "  --dump-schemas <dir>   Write tool metadata and schemas to <dir> as JSON files, then exit\n"
		<< "  --version              Print the version and exit\n"
		<< "  --help                 Show this help and exit\n\n"
		<< "Transport: MCP JSON-RPC 2.0 over stdin/stdout. Newline-delimited JSON is the default;\n"
		<< "Content-Length framed messages are also accepted and answered with the same framing.\n"
		<< "Audit log default: $UNI2_MCP_AUDIT_LOG, otherwise <state dir>/mcp-audit.jsonl\n"
		<< "State dir default: $UNI2_SPRITE_STATE_DIR, otherwise ~/.local/state/Uni2-ModSprites-Addon (Linux)\n"
		<< "or %LOCALAPPDATA%/Uni2-ModSprites-Addon (Windows).\n";
}

JsonValue describeToolForDump(const ToolSpec& tool, bool includeSchemas)
{
	JsonValue entry = jObj();
	put(entry, "name", jStr(tool.name));
	put(entry, "title", jStr(tool.title));
	put(entry, "domain", jStr(tool.domain));
	put(entry, "description", jStr(tool.description));
	put(entry, "read_only", jBool(tool.readOnly));
	put(entry, "destructive", jBool(tool.destructive));
	put(entry, "idempotent", jBool(tool.idempotent));
	put(entry, "writes", jStr(tool.writes));
	if (includeSchemas)
	{
		put(entry, "input_schema", tool.inputSchema);
		put(entry, "output_schema", tool.outputSchema);
	}
	return entry;
}

} // namespace

int main(int argc, char** argv)
{
#ifdef _WIN32
	_setmode(_fileno(stdin), _O_BINARY);
	_setmode(_fileno(stdout), _O_BINARY);
#endif
	std::ios::sync_with_stdio(false);
	std::cin.tie(nullptr);

	const std::string defaultDomain = UNI2_MCP_DEFAULT_DOMAIN;
	std::string domain = defaultDomain;
	std::string serverName = std::string("uni2-mcp") + (defaultDomain == "all" ? std::string() : "-" + defaultDomain);
	std::string auditLog;
	bool auditLogSet = false;
	bool noAudit = false;
	bool listTools = false;
	bool showVersion = false;
	bool showHelp = false;
	std::string dumpSchemasDir;

	for (int i = 1; i < argc; ++i)
	{
		std::string arg = argv[i];
		std::string inlineValue;
		bool hasInline = false;
		const size_t eq = arg.find('=');
		if (arg.compare(0, 2, "--") == 0 && eq != std::string::npos)
		{
			inlineValue = arg.substr(eq + 1);
			arg = arg.substr(0, eq);
			hasInline = true;
		}
		auto takeValue = [&](std::string& target) -> bool {
			if (hasInline)
			{
				target = inlineValue;
				return true;
			}
			if (i + 1 >= argc)
				return false;
			target = argv[++i];
			return true;
		};
		if (arg == "--domain")
		{
			if (!takeValue(domain))
			{
				std::cerr << "uni2-mcp: --domain requires a value\n";
				return 2;
			}
		}
		else if (arg == "--server-name")
		{
			if (!takeValue(serverName))
			{
				std::cerr << "uni2-mcp: --server-name requires a value\n";
				return 2;
			}
		}
		else if (arg == "--audit-log")
		{
			if (!takeValue(auditLog))
			{
				std::cerr << "uni2-mcp: --audit-log requires a value\n";
				return 2;
			}
			auditLogSet = true;
		}
		else if (arg == "--no-audit")
		{
			noAudit = true;
		}
		else if (arg == "--list-tools")
		{
			listTools = true;
		}
		else if (arg == "--dump-schemas")
		{
			if (!takeValue(dumpSchemasDir))
			{
				std::cerr << "uni2-mcp: --dump-schemas requires a directory\n";
				return 2;
			}
		}
		else if (arg == "--version")
		{
			showVersion = true;
		}
		else if (arg == "--help" || arg == "-h")
		{
			showHelp = true;
		}
		else
		{
			std::cerr << "uni2-mcp: unknown argument: " << arg << " (try --help)\n";
			return 2;
		}
	}

	if (showHelp)
	{
		printUsage(serverName);
		return 0;
	}
	if (showVersion)
	{
		std::cout << serverName << " " << kVersion << "\n";
		return 0;
	}

	ToolRegistry registry;
	try
	{
		registry = ToolRegistry::build(domain == "all" ? std::string() : domain);
	}
	catch (const std::exception& exception)
	{
		std::cerr << "uni2-mcp: " << exception.what() << "\n";
		return 2;
	}
	if (domain.empty())
		domain = "all";

	if (listTools)
	{
		JsonValue tools = jArr();
		for (const ToolSpec* const tool : registry.all())
			push(tools, describeToolForDump(*tool, true));
		JsonValue out = jObj();
		put(out, "server", jStr(serverName));
		put(out, "version", jStr(kVersion));
		put(out, "domain", jStr(domain));
		put(out, "tool_count", jUInt(registry.all().size()));
		put(out, "tools", tools);
		std::cout << stringifyJson(out, 2) << "\n";
		return 0;
	}

	if (!dumpSchemasDir.empty())
	{
		std::string error;
		if (!fs::createDirectories(fs::join(dumpSchemasDir, "tools"), &error))
		{
			std::cerr << "uni2-mcp: " << error << "\n";
			return 1;
		}
		JsonValue indexTools = jArr();
		for (const ToolSpec* const tool : registry.all())
		{
			push(indexTools, describeToolForDump(*tool, false));
			const std::string toolPath = fs::join(fs::join(dumpSchemasDir, "tools"), tool->name + ".json");
			if (!fs::writeFile(toolPath, stringifyJson(describeToolForDump(*tool, true), 2) + "\n", &error))
			{
				std::cerr << "uni2-mcp: " << error << "\n";
				return 1;
			}
		}
		JsonValue index = jObj();
		put(index, "server", jStr(serverName));
		put(index, "version", jStr(kVersion));
		put(index, "domain", jStr(domain));
		put(index, "tool_count", jUInt(registry.all().size()));
		put(index, "tools", indexTools);
		if (!fs::writeFile(fs::join(dumpSchemasDir, "index.json"), stringifyJson(index, 2) + "\n", &error))
		{
			std::cerr << "uni2-mcp: " << error << "\n";
			return 1;
		}
		std::cout << "wrote " << registry.all().size() << " tool schema(s) to " << fs::absolute(dumpSchemasDir) << "\n";
		return 0;
	}

	if (!auditLogSet && !noAudit)
	{
		const char* const env = std::getenv("UNI2_MCP_AUDIT_LOG");
		if (env != nullptr)
		{
			auditLog = env;
			auditLogSet = true;
		}
		else
		{
			auditLog = fs::join(stateDirectory(), "mcp-audit.jsonl");
		}
	}
	if (noAudit)
		auditLog.clear();

	McpServerOptions options;
	options.serverName = serverName;
	options.domain = domain;
	options.auditLogPath = auditLog;
	return runMcpServer(options, registry, std::cin, std::cout, std::cerr);
}
