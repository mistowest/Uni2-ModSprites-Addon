#include "McpInternal.h"

#include "sprite/Fs.h"
#include "sprite/Sha256.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iostream>

#ifdef _WIN32
#include <windows.h>
#endif

namespace uni2 {
namespace mcp {

JsonValue jNull()
{
	return JsonValue{};
}

JsonValue jBool(bool value)
{
	JsonValue v;
	v.type = JsonValue::Type::Bool;
	v.boolean = value;
	return v;
}

JsonValue jInt(int64_t value)
{
	JsonValue v;
	v.type = JsonValue::Type::Number;
	v.number = static_cast<double>(value);
	return v;
}

JsonValue jUInt(uint64_t value)
{
	return jInt(static_cast<int64_t>(value));
}

JsonValue jNum(double value)
{
	JsonValue v;
	v.type = JsonValue::Type::Number;
	v.number = value;
	return v;
}

JsonValue jStr(const std::string& value)
{
	JsonValue v;
	v.type = JsonValue::Type::String;
	v.string = value;
	return v;
}

JsonValue jArr()
{
	JsonValue v;
	v.type = JsonValue::Type::Array;
	return v;
}

JsonValue jObj()
{
	JsonValue v;
	v.type = JsonValue::Type::Object;
	return v;
}

void push(JsonValue& array, JsonValue value)
{
	if (array.type != JsonValue::Type::Array)
		array = jArr();
	array.array.push_back(std::move(value));
}

void put(JsonValue& object, const std::string& key, JsonValue value)
{
	if (object.type != JsonValue::Type::Object)
		object = jObj();
	object.object[key] = std::move(value);
}

namespace {

void appendQuoted(const std::string& text, std::string& out)
{
	out.push_back('"');
	for (const char c : text)
	{
		const unsigned char u = static_cast<unsigned char>(c);
		switch (c)
		{
		case '"': out += "\\\""; break;
		case '\\': out += "\\\\"; break;
		case '\b': out += "\\b"; break;
		case '\f': out += "\\f"; break;
		case '\n': out += "\\n"; break;
		case '\r': out += "\\r"; break;
		case '\t': out += "\\t"; break;
		default:
			if (u < 0x20)
			{
				char buffer[8] = {};
				std::snprintf(buffer, sizeof(buffer), "\\u%04x", static_cast<unsigned>(u));
				out += buffer;
			}
			else
			{
				out.push_back(c);
			}
			break;
		}
	}
	out.push_back('"');
}

void appendNumber(double number, std::string& out)
{
	if (std::isnan(number) || std::isinf(number))
	{
		out += "null";
		return;
	}
	if (number == std::floor(number) && std::fabs(number) < 9.0e15)
	{
		out += std::to_string(static_cast<int64_t>(number));
		return;
	}
	char buffer[64] = {};
	std::snprintf(buffer, sizeof(buffer), "%.17g", number);
	out += buffer;
}

void stringifyInto(const JsonValue& value, int indent, int depth, std::string& out)
{
	switch (value.type)
	{
	case JsonValue::Type::Null:
		out += "null";
		break;
	case JsonValue::Type::Bool:
		out += value.boolean ? "true" : "false";
		break;
	case JsonValue::Type::Number:
		appendNumber(value.number, out);
		break;
	case JsonValue::Type::String:
		appendQuoted(value.string, out);
		break;
	case JsonValue::Type::Array:
	{
		if (value.array.empty())
		{
			out += "[]";
			break;
		}
		out.push_back('[');
		bool first = true;
		for (const JsonValue& item : value.array)
		{
			if (!first)
				out.push_back(',');
			first = false;
			if (indent >= 0)
			{
				out.push_back('\n');
				out.append(static_cast<size_t>((depth + 1) * indent), ' ');
			}
			stringifyInto(item, indent, depth + 1, out);
		}
		if (indent >= 0)
		{
			out.push_back('\n');
			out.append(static_cast<size_t>(depth * indent), ' ');
		}
		out.push_back(']');
		break;
	}
	case JsonValue::Type::Object:
	{
		if (value.object.empty())
		{
			out += "{}";
			break;
		}
		out.push_back('{');
		bool first = true;
		for (const auto& entry : value.object)
		{
			if (!first)
				out.push_back(',');
			first = false;
			if (indent >= 0)
			{
				out.push_back('\n');
				out.append(static_cast<size_t>((depth + 1) * indent), ' ');
			}
			appendQuoted(entry.first, out);
			out.push_back(':');
			if (indent >= 0)
				out.push_back(' ');
			stringifyInto(entry.second, indent, depth + 1, out);
		}
		if (indent >= 0)
		{
			out.push_back('\n');
			out.append(static_cast<size_t>(depth * indent), ' ');
		}
		out.push_back('}');
		break;
	}
	}
}

} // namespace

std::string stringifyJson(const JsonValue& value, int indent)
{
	std::string out;
	stringifyInto(value, indent, 0, out);
	return out;
}

std::string base64Encode(const uint8_t* data, size_t size)
{
	static const char* const kAlphabet =
		"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	std::string out;
	out.reserve(((size + 2) / 3) * 4);
	size_t i = 0;
	while (i + 2 < size)
	{
		const uint32_t triple = (static_cast<uint32_t>(data[i]) << 16) |
			(static_cast<uint32_t>(data[i + 1]) << 8) | static_cast<uint32_t>(data[i + 2]);
		out.push_back(kAlphabet[(triple >> 18) & 0x3f]);
		out.push_back(kAlphabet[(triple >> 12) & 0x3f]);
		out.push_back(kAlphabet[(triple >> 6) & 0x3f]);
		out.push_back(kAlphabet[triple & 0x3f]);
		i += 3;
	}
	if (i < size)
	{
		uint32_t triple = static_cast<uint32_t>(data[i]) << 16;
		if (i + 1 < size)
			triple |= static_cast<uint32_t>(data[i + 1]) << 8;
		out.push_back(kAlphabet[(triple >> 18) & 0x3f]);
		out.push_back(kAlphabet[(triple >> 12) & 0x3f]);
		out.push_back(i + 1 < size ? kAlphabet[(triple >> 6) & 0x3f] : '=');
		out.push_back('=');
	}
	return out;
}

std::string base64Encode(const std::vector<uint8_t>& data)
{
	return base64Encode(data.data(), data.size());
}

std::string base64Encode(const std::string& data)
{
	return base64Encode(reinterpret_cast<const uint8_t*>(data.data()), data.size());
}

// ------------------------------------------------------------- args helpers
bool hasKey(const JsonValue& args, const std::string& key)
{
	return args.isObject() && args.find(key) != nullptr && !args.find(key)->isNull();
}

std::string needString(const JsonValue& args, const std::string& key)
{
	const JsonValue* const value = args.isObject() ? args.find(key) : nullptr;
	if (value == nullptr || !value->isString())
		throw ToolFailure("argument '" + key + "' is required and must be a string");
	return value->string;
}

std::string optString(const JsonValue& args, const std::string& key, const std::string& fallback)
{
	const JsonValue* const value = args.isObject() ? args.find(key) : nullptr;
	if (value == nullptr || value->isNull())
		return fallback;
	if (!value->isString())
		throw ToolFailure("argument '" + key + "' must be a string");
	return value->string;
}

bool optBool(const JsonValue& args, const std::string& key, bool fallback)
{
	const JsonValue* const value = args.isObject() ? args.find(key) : nullptr;
	if (value == nullptr || value->isNull())
		return fallback;
	if (!value->isBool())
		throw ToolFailure("argument '" + key + "' must be a boolean");
	return value->boolean;
}

int64_t optInt(const JsonValue& args, const std::string& key, int64_t fallback)
{
	const JsonValue* const value = args.isObject() ? args.find(key) : nullptr;
	if (value == nullptr || value->isNull())
		return fallback;
	if (!value->isNumber() || value->number != std::floor(value->number))
		throw ToolFailure("argument '" + key + "' must be an integer");
	return static_cast<int64_t>(value->number);
}

double optNumber(const JsonValue& args, const std::string& key, double fallback)
{
	const JsonValue* const value = args.isObject() ? args.find(key) : nullptr;
	if (value == nullptr || value->isNull())
		return fallback;
	if (!value->isNumber())
		throw ToolFailure("argument '" + key + "' must be a number");
	return value->number;
}

const JsonValue& needArray(const JsonValue& args, const char* key)
{
	const JsonValue* const value = args.isObject() ? args.find(key) : nullptr;
	if (value == nullptr || !value->isArray())
		throw ToolFailure(std::string("argument '") + key + "' is required and must be an array");
	return *value;
}

const JsonValue& needObject(const JsonValue& args, const char* key)
{
	const JsonValue* const value = args.isObject() ? args.find(key) : nullptr;
	if (value == nullptr || !value->isObject())
		throw ToolFailure(std::string("argument '") + key + "' is required and must be an object");
	return *value;
}

// --------------------------------------------------------- schema validation
namespace {

bool typeMatches(const JsonValue& value, const std::string& type)
{
	if (type == "object") return value.isObject();
	if (type == "array") return value.isArray();
	if (type == "string") return value.isString();
	if (type == "boolean") return value.isBool();
	if (type == "number") return value.isNumber();
	if (type == "integer")
		return value.isNumber() && std::floor(value.number) == value.number;
	if (type == "null") return value.isNull();
	return true;
}

std::string typeName(const JsonValue& value)
{
	switch (value.type)
	{
	case JsonValue::Type::Null: return "null";
	case JsonValue::Type::Bool: return "boolean";
	case JsonValue::Type::Number: return "number";
	case JsonValue::Type::String: return "string";
	case JsonValue::Type::Array: return "array";
	case JsonValue::Type::Object: return "object";
	}
	return "unknown";
}

} // namespace

bool validateSchema(const JsonValue& value, const JsonValue& schema, const std::string& path, std::string& error)
{
	if (!schema.isObject())
		return true;

	const JsonValue* const type = schema.find("type");
	if (type != nullptr)
	{
		if (type->isString())
		{
			if (!typeMatches(value, type->string))
			{
				error = path + ": expected " + type->string + ", got " + typeName(value);
				return false;
			}
		}
		else if (type->isArray())
		{
			bool matched = false;
			for (const JsonValue& candidate : type->array)
			{
				if (candidate.isString() && typeMatches(value, candidate.string))
				{
					matched = true;
					break;
				}
			}
			if (!matched)
			{
				error = path + ": value of type " + typeName(value) + " does not match allowed types";
				return false;
			}
		}
	}

	if (const JsonValue* const values = schema.find("enum"))
	{
		if (values->isArray())
		{
			bool matched = false;
			const std::string encoded = stringifyJson(value);
			for (const JsonValue& allowed : values->array)
			{
				if (stringifyJson(allowed) == encoded)
				{
					matched = true;
					break;
				}
			}
			if (!matched)
			{
				error = path + ": value is not one of the allowed enum values";
				return false;
			}
		}
	}

	if (value.isString())
	{
		if (const JsonValue* const minLength = schema.find("minLength"))
		{
			if (minLength->isNumber() && static_cast<int64_t>(value.string.size()) < static_cast<int64_t>(minLength->number))
			{
				error = path + ": string is shorter than minLength " + std::to_string(static_cast<int64_t>(minLength->number));
				return false;
			}
		}
		if (const JsonValue* const maxLength = schema.find("maxLength"))
		{
			if (maxLength->isNumber() && static_cast<int64_t>(value.string.size()) > static_cast<int64_t>(maxLength->number))
			{
				error = path + ": string is longer than maxLength " + std::to_string(static_cast<int64_t>(maxLength->number));
				return false;
			}
		}
	}

	if (value.isNumber())
	{
		if (const JsonValue* const minimum = schema.find("minimum"))
		{
			if (minimum->isNumber() && value.number < minimum->number)
			{
				error = path + ": value is below minimum " + stringifyJson(*minimum);
				return false;
			}
		}
		if (const JsonValue* const maximum = schema.find("maximum"))
		{
			if (maximum->isNumber() && value.number > maximum->number)
			{
				error = path + ": value is above maximum " + stringifyJson(*maximum);
				return false;
			}
		}
	}

	if (value.isArray())
	{
		if (const JsonValue* const minItems = schema.find("minItems"))
		{
			if (minItems->isNumber() && static_cast<int64_t>(value.array.size()) < static_cast<int64_t>(minItems->number))
			{
				error = path + ": array has fewer than minItems " + std::to_string(static_cast<int64_t>(minItems->number));
				return false;
			}
		}
		if (const JsonValue* const maxItems = schema.find("maxItems"))
		{
			if (maxItems->isNumber() && static_cast<int64_t>(value.array.size()) > static_cast<int64_t>(maxItems->number))
			{
				error = path + ": array has more than maxItems " + std::to_string(static_cast<int64_t>(maxItems->number));
				return false;
			}
		}
		if (const JsonValue* const items = schema.find("items"))
		{
			for (size_t i = 0; i < value.array.size(); ++i)
			{
				std::string detail;
				if (!validateSchema(value.array[i], *items, path + "[" + std::to_string(i) + "]", detail))
				{
					error = detail;
					return false;
				}
			}
		}
	}

	if (value.isObject())
	{
		if (const JsonValue* const required = schema.find("required"))
		{
			if (required->isArray())
			{
				for (const JsonValue& name : required->array)
				{
					if (!name.isString())
						continue;
					const JsonValue* const found = value.find(name.string);
					if (found == nullptr || found->isNull())
					{
						error = path + ": missing required property '" + name.string + "'";
						return false;
					}
				}
			}
		}
		const JsonValue* const properties = schema.find("properties");
		bool allowAdditional = true;
		if (const JsonValue* const additional = schema.find("additionalProperties"))
		{
			if (additional->isBool())
				allowAdditional = additional->boolean;
		}
		for (const auto& entry : value.object)
		{
			const JsonValue* propertySchema = nullptr;
			if (properties != nullptr && properties->isObject())
				propertySchema = properties->find(entry.first);
			if (propertySchema == nullptr)
			{
				if (!allowAdditional)
				{
					error = path + ": unknown property '" + entry.first + "'";
					return false;
				}
				continue;
			}
			std::string detail;
			if (!validateSchema(entry.second, *propertySchema, path + "." + entry.first, detail))
			{
				error = detail;
				return false;
			}
		}
	}
	return true;
}

// --------------------------------------------------------------- path helpers
std::string absoluteNormalized(const std::string& path)
{
	std::string resolved = fs::absolute(path);
	std::replace(resolved.begin(), resolved.end(), '\\', '/');
	while (resolved.size() > 1 && resolved.back() == '/')
		resolved.pop_back();
	return resolved;
}

static std::string lowerCopy(std::string text)
{
	for (char& c : text)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	return text;
}

bool looksLikeGameDataPath(const std::string& path)
{
	const std::string normalized = lowerCopy(absoluteNormalized(path));
	std::vector<std::string> segments;
	size_t start = 0;
	while (start <= normalized.size())
	{
		const size_t slash = normalized.find('/', start);
		const std::string segment = slash == std::string::npos ? normalized.substr(start) : normalized.substr(start, slash - start);
		if (!segment.empty())
			segments.push_back(segment);
		if (slash == std::string::npos)
			break;
		start = slash + 1;
	}
	// Fires for the data/chrNNN folder itself and for anything nested inside
	// it (e.g. data/chr007, data/chr007/chr007.cg).
	for (size_t i = 0; i + 1 < segments.size(); ++i)
	{
		if (segments[i] != "data")
			continue;
		const std::string& chr = segments[i + 1];
		if (chr.size() == 6 && chr.compare(0, 3, "chr") == 0 &&
			std::isdigit(static_cast<unsigned char>(chr[3])) &&
			std::isdigit(static_cast<unsigned char>(chr[4])) &&
			std::isdigit(static_cast<unsigned char>(chr[5])))
			return true;
	}
	return false;
}

static std::string absLowerImpl(const std::string& path);

bool forbidGameOrOriginalWrite(const std::string& path, const std::string& projectDir, const std::string& what)
{
	const std::string target = absoluteNormalized(path);
	if (looksLikeGameDataPath(target))
		throw ToolFailure(what + ": refusing to write inside a game data/chrNNN path (" + target +
			"); install through variation_install or choose a project/package output path");
	const std::string ext = lowerCopy(fs::extension(target));
	if (ext == ".ha6" || ext == ".pat")
		throw ToolFailure(what + ": refusing to write " + ext + " files; only .cg/PNG/project outputs are allowed");
	if (!projectDir.empty())
	{
		const std::string original = absLowerImpl(fs::join(fs::absolute(projectDir), "original"));
		const std::string lowered = lowerCopy(target);
		if (lowered == original || lowered.compare(0, original.size() + 1, original + "/") == 0)
			throw ToolFailure(what + ": refusing to modify the project's immutable original/ folder");
	}
	return true;
}

std::string absLower(const std::string& path)
{
	return lowerCopy(absoluteNormalized(path));
}

static std::string absLowerImpl(const std::string& path)
{
	return absLower(path);
}

std::string stateDirectory()
{
	if (const char* const overrideDir = std::getenv("UNI2_SPRITE_STATE_DIR"))
	{
		if (overrideDir[0] != '\0')
			return fs::absolute(overrideDir);
	}
#ifdef _WIN32
	if (const char* const local = std::getenv("LOCALAPPDATA"))
	{
		if (local[0] != '\0')
			return fs::join(local, "Uni2-ModSprites-Addon");
	}
	if (const char* const profile = std::getenv("USERPROFILE"))
	{
		if (profile[0] != '\0')
			return fs::join(fs::join(profile, "AppData"), "Local\\Uni2-ModSprites-Addon");
	}
#else
	if (const char* const home = std::getenv("HOME"))
	{
		if (home[0] != '\0')
			return fs::join(fs::join(home, ".local"), "state/Uni2-ModSprites-Addon");
	}
#endif
	return fs::absolute(".Uni2-ModSprites-Addon");
}

std::string timestampUtc()
{
	const std::time_t now = std::time(nullptr);
	std::tm utc = {};
#ifdef _WIN32
	gmtime_s(&utc, &now);
#else
	gmtime_r(&now, &utc);
#endif
	char buffer[32] = {};
	std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &utc);
	return buffer;
}

namespace {

std::string timestampForFile()
{
	const std::time_t now = std::time(nullptr);
	std::tm utc = {};
#ifdef _WIN32
	gmtime_s(&utc, &now);
#else
	gmtime_r(&now, &utc);
#endif
	char buffer[32] = {};
	std::strftime(buffer, sizeof(buffer), "%Y%m%d-%H%M%S", &utc);
	return buffer;
}

} // namespace

void ToolContext::audit(const std::string& tool, const JsonValue& arguments, bool success, const std::string& summary)
{
	if (auditLogPath.empty())
		return;
	JsonValue entry = jObj();
	put(entry, "timestamp", jStr(timestampUtc()));
	put(entry, "server", jStr(serverName));
	put(entry, "domain", jStr(domain));
	put(entry, "tool", jStr(tool));
	put(entry, "success", jBool(success));
	put(entry, "summary", jStr(summary));
	JsonValue safeArgs = arguments;
	if (safeArgs.isObject())
	{
		auto it = safeArgs.object.find("script_text");
		if (it != safeArgs.object.end() && it->second.isString())
		{
			const std::string body = it->second.string;
			JsonValue redacted = jObj();
			put(redacted, "redacted", jBool(true));
			put(redacted, "length", jUInt(body.size()));
			put(redacted, "sha256", jStr(sha256Hex(body)));
			it->second = redacted;
		}
	}
	put(entry, "arguments", safeArgs);
	const std::string directory = fs::parent(auditLogPath);
	if (!directory.empty() && directory != ".")
		fs::createDirectories(directory, nullptr);
	std::ofstream out(auditLogPath.c_str(), std::ios::binary | std::ios::app);
	if (!out)
	{
		std::cerr << "uni2-mcp: warning: cannot append audit log " << auditLogPath << "\n";
		return;
	}
	out << stringifyJson(entry) << "\n";
	out.flush();
}

std::string makeBackupPath(const std::string& characterFolder, const std::string& variantName)
{
	std::string safe = variantName;
	for (char& c : safe)
	{
		if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|')
			c = '_';
	}
	return fs::join(fs::join(fs::join(stateDirectory(), "backups"), timestampForFile()),
		fs::join(characterFolder, safe));
}

} // namespace mcp
} // namespace uni2
