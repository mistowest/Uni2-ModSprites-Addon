#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace uni2 {

// Small streaming JSON writer used for CLI reports. It emits UTF-8 as-is.
class JsonWriter
{
public:
	void beginObject() { begin('{'); }
	void endObject() { end('}'); }
	void beginArray() { begin('['); }
	void endArray() { end(']'); }

	void key(const std::string& name)
	{
		beforeItem();
		writeString(name);
		m_out += ": ";
		m_afterKey = true;
	}

	void value(const std::string& text)
	{
		beforeItem();
		writeString(text);
	}

	void value(const char* text) { value(std::string(text)); }

	void value(int value)
	{
		beforeItem();
		m_out += std::to_string(value);
	}

	void value(uint32_t value)
	{
		beforeItem();
		m_out += std::to_string(value);
	}

	void value(int64_t value)
	{
		beforeItem();
		m_out += std::to_string(value);
	}

	void value(uint64_t value)
	{
		beforeItem();
		m_out += std::to_string(value);
	}

	void value(double value, int precision = 4)
	{
		beforeItem();
		char buffer[64] = {};
		std::snprintf(buffer, sizeof(buffer), "%.*f", precision, value);
		m_out += buffer;
	}

	void value(bool value)
	{
		beforeItem();
		m_out += value ? "true" : "false";
	}

	void null()
	{
		beforeItem();
		m_out += "null";
	}

	void field(const std::string& name, const std::string& v) { key(name); value(v); }
	void field(const std::string& name, const char* v) { key(name); value(v); }
	void field(const std::string& name, int v) { key(name); value(v); }
	void field(const std::string& name, uint32_t v) { key(name); value(v); }
	void field(const std::string& name, int64_t v) { key(name); value(v); }
	void field(const std::string& name, uint64_t v) { key(name); value(v); }
	void field(const std::string& name, double v, int precision = 4) { key(name); value(v, precision); }
	void field(const std::string& name, bool v) { key(name); value(v); }

	const std::string& str() const { return m_out; }
	std::string take() { return std::move(m_out); }

	static std::string quote(const std::string& text)
	{
		JsonWriter writer;
		writer.writeString(text);
		return writer.m_out;
	}

private:
	void begin(char c)
	{
		beforeItem();
		m_out.push_back(c);
		m_scopes.push_back(true);
		m_depth += 1;
	}

	void end(char c)
	{
		const bool empty = m_scopes.back();
		m_scopes.pop_back();
		m_depth -= 1;
		if (!empty)
		{
			m_out.push_back('\n');
			m_out.append(static_cast<size_t>(m_depth) * 2, ' ');
		}
		m_out.push_back(c);
	}

	void beforeItem()
	{
		if (m_afterKey)
		{
			m_afterKey = false;
			return;
		}

		if (!m_scopes.empty())
		{
			if (!m_scopes.back())
				m_out.push_back(',');
			m_scopes.back() = false;
			m_out.push_back('\n');
			m_out.append(static_cast<size_t>(m_depth) * 2, ' ');
		}
	}

	void writeString(const std::string& text)
	{
		m_out.push_back('"');
		for (const char c : text)
		{
			const unsigned char u = static_cast<unsigned char>(c);
			switch (c)
			{
			case '"': m_out += "\\\""; break;
			case '\\': m_out += "\\\\"; break;
			case '\b': m_out += "\\b"; break;
			case '\f': m_out += "\\f"; break;
			case '\n': m_out += "\\n"; break;
			case '\r': m_out += "\\r"; break;
			case '\t': m_out += "\\t"; break;
			default:
				if (u < 0x20)
				{
					char buffer[8] = {};
					std::snprintf(buffer, sizeof(buffer), "\\u%04x", static_cast<unsigned>(u));
					m_out += buffer;
				}
				else
				{
					m_out.push_back(c);
				}
				break;
			}
		}
		m_out.push_back('"');
	}

	std::string m_out;
	std::vector<bool> m_scopes;
	int m_depth = 0;
	bool m_afterKey = false;
};

} // namespace uni2
