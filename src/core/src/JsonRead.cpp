#include "sprite/JsonRead.h"

#include "sprite/Common.h"
#include "sprite/Fs.h"

#include <cmath>
#include <cstdlib>

namespace uni2 {

namespace {

class Parser
{
public:
	explicit Parser(const std::string& text) : m_text(text) {}

	bool run(JsonValue& out, std::string& error)
	{
		skipWhitespace();
		if (!parseValue(out, 0))
		{
			error = m_error;
			return false;
		}
		skipWhitespace();
		if (m_pos != m_text.size())
		{
			error = "unexpected trailing data at byte " + std::to_string(m_pos);
			return false;
		}
		return true;
	}

private:
	static constexpr int kMaxDepth = 32;

	bool fail(const std::string& message)
	{
		if (m_error.empty())
			m_error = message + " at byte " + std::to_string(m_pos);
		return false;
	}

	void skipWhitespace()
	{
		while (m_pos < m_text.size())
		{
			const char c = m_text[m_pos];
			if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
				++m_pos;
			else
				break;
		}
	}

	bool consumeLiteral(const char* literal)
	{
		const size_t length = std::char_traits<char>::length(literal);
		if (m_text.compare(m_pos, length, literal) != 0)
			return false;
		m_pos += length;
		return true;
	}

	bool parseValue(JsonValue& out, int depth)
	{
		if (depth > kMaxDepth)
			return fail("nesting is too deep");
		if (m_pos >= m_text.size())
			return fail("unexpected end of input");

		const char c = m_text[m_pos];
		if (c == '{')
			return parseObject(out, depth);
		if (c == '[')
			return parseArray(out, depth);
		if (c == '"')
		{
			out = JsonValue{};
			out.type = JsonValue::Type::String;
			return parseString(out.string);
		}
		if (c == 't')
		{
			if (!consumeLiteral("true"))
				return fail("invalid literal");
			out = JsonValue{};
			out.type = JsonValue::Type::Bool;
			out.boolean = true;
			return true;
		}
		if (c == 'f')
		{
			if (!consumeLiteral("false"))
				return fail("invalid literal");
			out = JsonValue{};
			out.type = JsonValue::Type::Bool;
			return true;
		}
		if (c == 'n')
		{
			if (!consumeLiteral("null"))
				return fail("invalid literal");
			out = JsonValue{};
			return true;
		}
		return parseNumber(out);
	}

	bool parseObject(JsonValue& out, int depth)
	{
		out = JsonValue{};
		out.type = JsonValue::Type::Object;
		++m_pos; // {

		skipWhitespace();
		if (m_pos < m_text.size() && m_text[m_pos] == '}')
		{
			++m_pos;
			return true;
		}

		for (;;)
		{
			skipWhitespace();
			if (m_pos >= m_text.size() || m_text[m_pos] != '"')
				return fail("expected a string key");

			std::string key;
			if (!parseString(key))
				return false;

			skipWhitespace();
			if (m_pos >= m_text.size() || m_text[m_pos] != ':')
				return fail("expected ':'");
			++m_pos;

			skipWhitespace();
			JsonValue value;
			if (!parseValue(value, depth + 1))
				return false;
			out.object[key] = std::move(value);

			skipWhitespace();
			if (m_pos >= m_text.size())
				return fail("unterminated object");
			if (m_text[m_pos] == ',')
			{
				++m_pos;
				continue;
			}
			if (m_text[m_pos] == '}')
			{
				++m_pos;
				return true;
			}
			return fail("expected ',' or '}'");
		}
	}

	bool parseArray(JsonValue& out, int depth)
	{
		out = JsonValue{};
		out.type = JsonValue::Type::Array;
		++m_pos; // [

		skipWhitespace();
		if (m_pos < m_text.size() && m_text[m_pos] == ']')
		{
			++m_pos;
			return true;
		}

		for (;;)
		{
			skipWhitespace();
			JsonValue value;
			if (!parseValue(value, depth + 1))
				return false;
			out.array.push_back(std::move(value));

			skipWhitespace();
			if (m_pos >= m_text.size())
				return fail("unterminated array");
			if (m_text[m_pos] == ',')
			{
				++m_pos;
				continue;
			}
			if (m_text[m_pos] == ']')
			{
				++m_pos;
				return true;
			}
			return fail("expected ',' or ']'");
		}
	}

	static void appendUtf8(std::string& out, uint32_t code)
	{
		if (code <= 0x7f)
		{
			out.push_back(static_cast<char>(code));
		}
		else if (code <= 0x7ff)
		{
			out.push_back(static_cast<char>(0xc0 | (code >> 6)));
			out.push_back(static_cast<char>(0x80 | (code & 0x3f)));
		}
		else if (code <= 0xffff)
		{
			out.push_back(static_cast<char>(0xe0 | (code >> 12)));
			out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3f)));
			out.push_back(static_cast<char>(0x80 | (code & 0x3f)));
		}
		else
		{
			out.push_back(static_cast<char>(0xf0 | (code >> 18)));
			out.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3f)));
			out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3f)));
			out.push_back(static_cast<char>(0x80 | (code & 0x3f)));
		}
	}

	bool parseHex4(uint32_t& out)
	{
		if (m_pos + 4 > m_text.size())
			return fail("truncated \\u escape");
		out = 0;
		for (int i = 0; i < 4; ++i)
		{
			const char c = m_text[m_pos++];
			out <<= 4;
			if (c >= '0' && c <= '9')
				out |= static_cast<uint32_t>(c - '0');
			else if (c >= 'a' && c <= 'f')
				out |= static_cast<uint32_t>(c - 'a' + 10);
			else if (c >= 'A' && c <= 'F')
				out |= static_cast<uint32_t>(c - 'A' + 10);
			else
				return fail("invalid \\u escape");
		}
		return true;
	}

	bool parseString(std::string& out)
	{
		if (m_pos >= m_text.size() || m_text[m_pos] != '"')
			return fail("expected a string");
		++m_pos;
		out.clear();

		while (m_pos < m_text.size())
		{
			const char c = m_text[m_pos++];
			if (c == '"')
				return true;
			if (static_cast<unsigned char>(c) < 0x20)
				return fail("unescaped control character in string");
			if (c != '\\')
			{
				out.push_back(c);
				continue;
			}
			if (m_pos >= m_text.size())
				return fail("truncated escape sequence");
			const char escape = m_text[m_pos++];
			switch (escape)
			{
			case '"': out.push_back('"'); break;
			case '\\': out.push_back('\\'); break;
			case '/': out.push_back('/'); break;
			case 'b': out.push_back('\b'); break;
			case 'f': out.push_back('\f'); break;
			case 'n': out.push_back('\n'); break;
			case 'r': out.push_back('\r'); break;
			case 't': out.push_back('\t'); break;
			case 'u':
			{
				uint32_t code = 0;
				if (!parseHex4(code))
					return false;
				if (code >= 0xd800 && code <= 0xdbff)
				{
					if (m_pos + 2 <= m_text.size() && m_text[m_pos] == '\\' && m_text[m_pos + 1] == 'u')
					{
						m_pos += 2;
						uint32_t low = 0;
						if (!parseHex4(low))
							return false;
						if (low >= 0xdc00 && low <= 0xdfff)
							code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
					}
				}
				appendUtf8(out, code);
				break;
			}
			default:
				return fail("invalid escape sequence");
			}
		}
		return fail("unterminated string");
	}

	bool parseNumber(JsonValue& out)
	{
		const size_t start = m_pos;
		if (m_pos < m_text.size() && m_text[m_pos] == '-')
			++m_pos;
		if (m_pos >= m_text.size() || m_text[m_pos] < '0' || m_text[m_pos] > '9')
			return fail("invalid value");

		if (m_text[m_pos] == '0')
		{
			++m_pos;
		}
		else
		{
			while (m_pos < m_text.size() && m_text[m_pos] >= '0' && m_text[m_pos] <= '9')
				++m_pos;
		}

		if (m_pos < m_text.size() && m_text[m_pos] == '.')
		{
			++m_pos;
			if (m_pos >= m_text.size() || m_text[m_pos] < '0' || m_text[m_pos] > '9')
				return fail("invalid number fraction");
			while (m_pos < m_text.size() && m_text[m_pos] >= '0' && m_text[m_pos] <= '9')
				++m_pos;
		}

		if (m_pos < m_text.size() && (m_text[m_pos] == 'e' || m_text[m_pos] == 'E'))
		{
			++m_pos;
			if (m_pos < m_text.size() && (m_text[m_pos] == '+' || m_text[m_pos] == '-'))
				++m_pos;
			if (m_pos >= m_text.size() || m_text[m_pos] < '0' || m_text[m_pos] > '9')
				return fail("invalid number exponent");
			while (m_pos < m_text.size() && m_text[m_pos] >= '0' && m_text[m_pos] <= '9')
				++m_pos;
		}

		const std::string token = m_text.substr(start, m_pos - start);
		char* end = nullptr;
		const double value = std::strtod(token.c_str(), &end);
		if (end == nullptr || *end != '\0' || !std::isfinite(value))
			return fail("invalid number");

		out = JsonValue{};
		out.type = JsonValue::Type::Number;
		out.number = value;
		return true;
	}

	const std::string& m_text;
	size_t m_pos = 0;
	std::string m_error;
};

} // namespace

bool JsonValue::parse(const std::string& text, JsonValue& out, std::string* error)
{
	Parser parser(text);
	std::string detail;
	if (!parser.run(out, detail))
	{
		setError(error, detail);
		return false;
	}
	return true;
}

bool JsonValue::parseFile(const std::string& path, JsonValue& out, std::string* error)
{
	std::vector<uint8_t> bytes;
	if (!fs::readFile(path, bytes))
	{
		setError(error, "cannot read JSON file '" + path + "'");
		return false;
	}

	std::string detail;
	if (!parse(std::string(bytes.begin(), bytes.end()), out, &detail))
	{
		setError(error, path + ": " + detail);
		return false;
	}
	return true;
}

} // namespace uni2
