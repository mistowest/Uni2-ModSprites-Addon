#include "McpServer.h"

#include "sprite/Fs.h"
#include "sprite/Version.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace uni2 {
namespace mcp {

std::string defaultInstructions(const std::string& domain)
{
	std::string text =
		"Uni2-ModSprites-Addon MCP server (real .cg/.pal/.pat/.ha6 tooling for UNDER NIGHT IN-BIRTH II Sys:Celes). "
		"All tools call the same headless C++ core used by the desktop editor and CLI. "
		"Read-only tools inspect projects, files, sprites, animations, palettes and knowledge facts. "
		"Write tools operate only on project folders and explicit non-game output paths: they never overwrite "
		"original game files under data/chrNNN and refuse .ha6/.pat targets. "
		"variation_install and variation_restore_backup require confirm=true and only copy validated packages "
		"into <uni2_im_root>/Packs/ModSprites/<Character>/<Name>/, backing up any replaced variation first. "
		"Workflow: character_inspect or game_list_characters/game_import_character -> project_create -> "
		"project_extract -> sprite_list/sprite_info -> sprite_edit_pixels, sprite_import_png or bundle_export/"
		"bundle_import -> animation_check -> reconstruct_verify -> variation_build -> variation_validate -> "
		"variation_install (explicit confirm). ";
	if (domain.empty() || domain == "all")
		text += "This server exposes every domain: projects, formats, sprites, animations, palettes, reconstruction, characters, variations, bundles, scripts, knowledge.";
	else
		text += "This server exposes only the '" + domain + "' domain.";
	return text;
}

namespace {

constexpr const char* kDefaultProtocolVersion = "2025-03-26";

std::string lowerCopy(std::string text)
{
	for (char& c : text)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	return text;
}

std::string rtrim(std::string text)
{
	while (!text.empty() && (text.back() == '\r' || text.back() == '\n' || text.back() == ' ' || text.back() == '\t'))
		text.pop_back();
	return text;
}

JsonValue rpcError(const JsonValue& id, int code, const std::string& message)
{
	JsonValue error = jObj();
	put(error, "code", jInt(code));
	put(error, "message", jStr(message));
	JsonValue response = jObj();
	put(response, "jsonrpc", jStr("2.0"));
	put(response, "id", id);
	put(response, "error", error);
	return response;
}

JsonValue rpcResult(const JsonValue& id, JsonValue result)
{
	JsonValue response = jObj();
	put(response, "jsonrpc", jStr("2.0"));
	put(response, "id", id);
	put(response, "result", std::move(result));
	return response;
}

JsonValue toolListEntry(const ToolSpec& tool)
{
	JsonValue entry = jObj();
	put(entry, "name", jStr(tool.name));
	put(entry, "title", jStr(tool.title));
	put(entry, "description", jStr(tool.description));
	put(entry, "inputSchema", tool.inputSchema);
	put(entry, "outputSchema", tool.outputSchema);
	JsonValue annotations = jObj();
	put(annotations, "title", jStr(tool.title));
	put(annotations, "readOnlyHint", jBool(tool.readOnly));
	put(annotations, "destructiveHint", jBool(tool.destructive));
	put(annotations, "idempotentHint", jBool(tool.idempotent));
	put(annotations, "openWorldHint", jBool(false));
	put(entry, "annotations", annotations);
	JsonValue meta = jObj();
	put(meta, "uni2/domain", jStr(tool.domain));
	put(meta, "uni2/writes", jStr(tool.writes));
	put(entry, "_meta", meta);
	return entry;
}

ToolResult errorResult(const std::string& message)
{
	ToolResult result;
	result.ok = false;
	result.error = message;
	result.text = message;
	result.structured = jObj();
	put(result.structured, "ok", jBool(false));
	put(result.structured, "error", jStr(message));
	return result;
}

JsonValue toolCallResponse(const ToolResult& result)
{
	JsonValue content = jArr();
	JsonValue textBlock = jObj();
	put(textBlock, "type", jStr("text"));
	std::string text = result.text;
	if (!result.ok && text.empty())
		text = result.error;
	if (!result.structured.isNull() && result.structured.isObject())
	{
		const std::string encoded = stringifyJson(result.structured);
		// Keep the text block self-contained for clients that ignore
		// structuredContent, but avoid duplicating huge blobs (rendered base64 PNGs).
		if (result.ok)
		{
			if (text.empty())
				text = encoded;
			else if (encoded.size() <= 60000 && result.structured.find("png_base64") == nullptr)
				text += "\n" + encoded;
		}
	}
	put(textBlock, "text", jStr(text));
	push(content, textBlock);
	if (result.ok && result.structured.isObject())
	{
		if (const JsonValue* const png = result.structured.find("png_base64"); png != nullptr && png->isString() && !png->string.empty())
		{
			JsonValue image = jObj();
			put(image, "type", jStr("image"));
			put(image, "data", jStr(png->string));
			put(image, "mimeType", jStr("image/png"));
			push(content, image);
		}
	}
	JsonValue response = jObj();
	put(response, "content", content);
	if (result.ok && result.structured.isObject())
		put(response, "structuredContent", result.structured);
	put(response, "isError", jBool(!result.ok));
	return response;
}

JsonValue handleToolsCall(const JsonValue& params, const ToolRegistry& registry,
	ToolContext& context, std::string& protocolError)
{
	if (!params.isObject())
	{
		protocolError = "tools/call params must be an object";
		return JsonValue{};
	}
	const JsonValue* const nameValue = params.find("name");
	if (nameValue == nullptr || !nameValue->isString() || nameValue->string.empty())
	{
		protocolError = "tools/call params.name must be a non-empty string";
		return JsonValue{};
	}
	const ToolSpec* const tool = registry.find(nameValue->string);
	if (tool == nullptr)
	{
		protocolError = "unknown tool: " + nameValue->string + " (call tools/list to see the tools exposed by this server)";
		return JsonValue{};
	}
	JsonValue args = jObj();
	if (const JsonValue* const arguments = params.find("arguments"); arguments != nullptr && !arguments->isNull())
	{
		if (!arguments->isObject())
		{
			protocolError = "tools/call params.arguments must be an object";
			return JsonValue{};
		}
		args = *arguments;
	}

	std::string validationError;
	if (!validateSchema(args, tool->inputSchema, "arguments", validationError))
	{
		const std::string message = "invalid arguments for " + tool->name + ": " + validationError;
		context.audit(tool->name, args, false, message);
		return toolCallResponse(errorResult(message));
	}

	ToolResult result;
	std::string summary;
	try
	{
		result = tool->handler(args, context);
		if (!result.ok)
		{
			if (result.error.empty())
				result.error = result.text.empty() ? "tool failed without a message" : result.text;
			if (result.text.empty())
				result.text = result.error;
		}
		summary = result.text;
	}
	catch (const ToolFailure& failure)
	{
		result = errorResult(failure.what());
		summary = result.error;
	}
	catch (const std::exception& exception)
	{
		result = errorResult(std::string("internal error in ") + tool->name + ": " + exception.what());
		summary = result.error;
	}
	catch (...)
	{
		result = errorResult("internal error in " + tool->name + ": unknown exception");
		summary = result.error;
	}

	if (result.ok)
	{
		std::string outputError;
		if (!validateSchema(result.structured, tool->outputSchema, "output", outputError))
		{
			result = errorResult("internal error: tool " + tool->name +
				" produced output violating its declared schema: " + outputError);
			summary = result.error;
		}
	}
	if (summary.size() > 500)
		summary = summary.substr(0, 497) + "...";
	context.audit(tool->name, args, result.ok, summary);
	return toolCallResponse(result);
}

JsonValue handleRequest(const JsonValue& request, const ToolRegistry& registry,
	ToolContext& context, bool& hasResponse, bool& isNotification)
{
	hasResponse = false;
	isNotification = false;
	if (!request.isObject())
	{
		hasResponse = true;
		return rpcError(jNull(), -32600, "Invalid Request: message must be a JSON object");
	}
	const JsonValue* const idValue = request.find("id");
	const bool hasId = idValue != nullptr;
	const JsonValue id = hasId ? *idValue : jNull();
	const JsonValue* const methodValue = request.find("method");
	if (methodValue == nullptr || !methodValue->isString())
	{
		hasResponse = true;
		return rpcError(id, -32600, "Invalid Request: method must be a string");
	}
	const std::string& method = methodValue->string;
	const JsonValue* const paramsValue = request.find("params");
	const JsonValue emptyParams = jObj();
	const JsonValue& params = (paramsValue != nullptr && !paramsValue->isNull()) ? *paramsValue : emptyParams;

	auto respond = [&](JsonValue result) {
		hasResponse = true;
		return rpcResult(id, std::move(result));
	};

	if (method == "initialize")
	{
		std::string protocolVersion = kDefaultProtocolVersion;
		if (params.isObject())
		{
			if (const JsonValue* const requested = params.find("protocolVersion"); requested != nullptr && requested->isString() && !requested->string.empty())
				protocolVersion = requested->string;
		}
		JsonValue toolsCapability = jObj();
		put(toolsCapability, "listChanged", jBool(false));
		JsonValue capabilities = jObj();
		put(capabilities, "tools", toolsCapability);
		JsonValue serverInfo = jObj();
		put(serverInfo, "name", jStr(context.serverName));
		put(serverInfo, "title", jStr(std::string(kProjectName) + " MCP"));
		put(serverInfo, "version", jStr(kVersion));
		JsonValue result = jObj();
		put(result, "protocolVersion", jStr(protocolVersion));
		put(result, "capabilities", capabilities);
		put(result, "serverInfo", serverInfo);
		put(result, "instructions", jStr(defaultInstructions(context.domain)));
		return respond(std::move(result));
	}
	if (method == "notifications/initialized" || method == "initialized" ||
		method == "notifications/cancelled" || method == "notifications/roots/list_changed")
	{
		isNotification = true;
		return JsonValue{};
	}
	if (method == "ping")
		return respond(jObj());
	if (method == "tools/list")
	{
		JsonValue tools = jArr();
		for (const ToolSpec* const tool : registry.all())
			push(tools, toolListEntry(*tool));
		JsonValue result = jObj();
		put(result, "tools", tools);
		return respond(std::move(result));
	}
	if (method == "tools/call")
	{
		std::string protocolError;
		if (paramsValue == nullptr || paramsValue->isNull())
		{
			protocolError = "tools/call requires params with name and arguments";
			hasResponse = true;
			return rpcError(id, -32602, protocolError);
		}
		JsonValue callResult = handleToolsCall(params, registry, context, protocolError);
		if (!protocolError.empty())
		{
			hasResponse = true;
			return rpcError(id, -32602, protocolError);
		}
		return respond(std::move(callResult));
	}
	if (method == "resources/list" || method == "prompts/list")
	{
		// Valid MCP capability queries for capabilities we do not advertise:
		// answer with an empty list rather than a protocol error.
		JsonValue result = jObj();
		put(result, method == "resources/list" ? "resources" : "prompts", jArr());
		return respond(std::move(result));
	}
	if (!hasId)
	{
		isNotification = true;
		return JsonValue{};
	}
	hasResponse = true;
	return rpcError(id, -32601, "Method not found: " + method);
}

enum class ReadStatus { Ok, Eof, Malformed };

// Reads one JSON-RPC message. Supports newline-delimited JSON (MCP stdio
// default) and LSP-style Content-Length framing used by some MCP clients.
ReadStatus readMessage(std::istream& in, std::string& payload, bool& framed, std::string& error)
{
	framed = false;
	error.clear();
	std::string line;
	while (true)
	{
		if (!std::getline(in, line))
			return ReadStatus::Eof;
		line = rtrim(line);
		if (!line.empty())
			break;
	}
	if (line.size() >= 15 && lowerCopy(line.substr(0, 15)) == "content-length:")
	{
		framed = true;
		long long length = -1;
		auto parseLength = [&](const std::string& header) -> bool {
			std::string value = header.substr(15);
			size_t firstNonSpace = 0;
			while (firstNonSpace < value.size() &&
				(value[firstNonSpace] == ' ' || value[firstNonSpace] == '\t'))
				++firstNonSpace;
			value = rtrim(value.substr(firstNonSpace));
			if (value.empty())
				return false;
			long long parsed = 0;
			for (char c : value)
			{
				if (c < '0' || c > '9')
					return false;
				parsed = parsed * 10 + (c - '0');
				if (parsed > 256LL * 1024LL * 1024LL)
					return false;
			}
			length = parsed;
			return true;
		};
		if (!parseLength(line))
		{
			error = "Malformed Content-Length header";
			return ReadStatus::Malformed;
		}
		bool sawBlank = false;
		while (std::getline(in, line))
		{
			line = rtrim(line);
			if (line.empty())
			{
				sawBlank = true;
				break;
			}
			if (line.size() >= 15 && lowerCopy(line.substr(0, 15)) == "content-length:")
			{
				if (!parseLength(line))
				{
					error = "Malformed Content-Length header";
					return ReadStatus::Malformed;
				}
			}
		}
		if (!sawBlank)
			return ReadStatus::Eof;
		if (length < 0)
		{
			error = "Missing Content-Length header";
			return ReadStatus::Malformed;
		}
		payload.assign(static_cast<size_t>(length), '\0');
		if (length > 0)
		{
			in.read(&payload[0], length);
			if (in.gcount() != length)
				return ReadStatus::Eof;
		}
		return ReadStatus::Ok;
	}
	payload = line;
	return ReadStatus::Ok;
}

void writeMessage(std::ostream& out, const JsonValue& message, bool framed)
{
	const std::string body = stringifyJson(message);
	if (framed)
		out << "Content-Length: " << body.size() << "\r\n\r\n" << body;
	else
		out << body << "\n";
	out.flush();
}

} // namespace

int runMcpServer(const McpServerOptions& options, const ToolRegistry& registry,
	std::istream& in, std::ostream& out, std::ostream& log)
{
	(void)log;
	ToolContext context;
	context.serverName = options.serverName;
	context.domain = options.domain.empty() ? "all" : options.domain;
	context.auditLogPath = options.auditLogPath;

	while (true)
	{
		std::string payload;
		bool framed = false;
		std::string readError;
		const ReadStatus status = readMessage(in, payload, framed, readError);
		if (status == ReadStatus::Eof)
			break;
		if (status == ReadStatus::Malformed)
		{
			writeMessage(out, rpcError(jNull(), -32700, "Parse error: " + readError), framed);
			continue;
		}

		JsonValue message;
		std::string parseError;
		if (!JsonValue::parse(payload, message, &parseError))
		{
			writeMessage(out, rpcError(jNull(), -32700, "Parse error: " + parseError), framed);
			continue;
		}

		if (message.isArray())
		{
			JsonValue responses = jArr();
			for (const JsonValue& item : message.array)
			{
				bool hasResponse = false, isNotification = false;
				JsonValue response = handleRequest(item, registry, context, hasResponse, isNotification);
				if (hasResponse)
					push(responses, std::move(response));
			}
			if (!responses.array.empty())
				writeMessage(out, responses, framed);
			continue;
		}

		bool hasResponse = false, isNotification = false;
		JsonValue response = handleRequest(message, registry, context, hasResponse, isNotification);
		if (isNotification || !hasResponse)
			continue;
		writeMessage(out, response, framed);
	}
	return 0;
}

} // namespace mcp
} // namespace uni2
