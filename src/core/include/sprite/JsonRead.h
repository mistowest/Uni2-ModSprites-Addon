#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace uni2 {

// Minimal JSON DOM used for manifests and state files. It is intentionally
// strict (RFC 8259 subset: no comments, no trailing commas) and never throws.
class JsonValue
{
public:
	enum class Type { Null, Bool, Number, String, Array, Object };

	Type type = Type::Null;
	bool boolean = false;
	double number = 0.0;
	std::string string;
	std::vector<JsonValue> array;
	std::map<std::string, JsonValue> object;

	bool isNull() const { return type == Type::Null; }
	bool isObject() const { return type == Type::Object; }
	bool isArray() const { return type == Type::Array; }
	bool isString() const { return type == Type::String; }
	bool isNumber() const { return type == Type::Number; }
	bool isBool() const { return type == Type::Bool; }

	const JsonValue* find(const std::string& key) const
	{
		if (type != Type::Object)
			return nullptr;
		const auto it = object.find(key);
		return it == object.end() ? nullptr : &it->second;
	}

	std::string stringOr(const std::string& key, const std::string& fallback = std::string()) const
	{
		const JsonValue* const value = find(key);
		return value != nullptr && value->isString() ? value->string : fallback;
	}

	int64_t intOr(const std::string& key, int64_t fallback = 0) const
	{
		const JsonValue* const value = find(key);
		return value != nullptr && value->isNumber() ? static_cast<int64_t>(value->number) : fallback;
	}

	bool boolOr(const std::string& key, bool fallback = false) const
	{
		const JsonValue* const value = find(key);
		return value != nullptr && value->isBool() ? value->boolean : fallback;
	}

	static bool parse(const std::string& text, JsonValue& out, std::string* error = nullptr);
	static bool parseFile(const std::string& path, JsonValue& out, std::string* error = nullptr);
};

} // namespace uni2
