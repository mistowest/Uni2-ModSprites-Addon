#pragma once

#include "McpInternal.h"

#include <istream>
#include <ostream>
#include <string>

namespace uni2 {
namespace mcp {

struct McpServerOptions
{
	std::string serverName = "uni2-mcp";
	std::string domain;          // empty or "all" = every domain
	std::string auditLogPath;    // empty disables the JSONL audit log
	std::string instructions;
};

// JSON-RPC 2.0 / MCP stdio server. Reads newline-delimited JSON messages or
// Content-Length framed messages from `in` and writes responses using the
// same framing as the request. Returns the process exit code.
int runMcpServer(const McpServerOptions& options, const ToolRegistry& registry,
	std::istream& in, std::ostream& out, std::ostream& log);

// Builds the default human-readable server instructions for a domain.
std::string defaultInstructions(const std::string& domain);

} // namespace mcp
} // namespace uni2
