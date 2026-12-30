#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace uni2 {

inline uint16_t readU16(const uint8_t* p)
{
	return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
}

inline uint32_t readU32(const uint8_t* p)
{
	return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8)
		| (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

inline int32_t readI32(const uint8_t* p)
{
	const uint32_t raw = readU32(p);
	int32_t value = 0;
	std::memcpy(&value, &raw, sizeof(value));
	return value;
}

inline float readF32(const uint8_t* p)
{
	const uint32_t raw = readU32(p);
	float value = 0.0f;
	std::memcpy(&value, &raw, sizeof(value));
	return value;
}

inline void appendU16(std::vector<uint8_t>& out, uint16_t value)
{
	out.push_back(static_cast<uint8_t>(value & 0xff));
	out.push_back(static_cast<uint8_t>((value >> 8) & 0xff));
}

inline void appendU32(std::vector<uint8_t>& out, uint32_t value)
{
	out.push_back(static_cast<uint8_t>(value & 0xff));
	out.push_back(static_cast<uint8_t>((value >> 8) & 0xff));
	out.push_back(static_cast<uint8_t>((value >> 16) & 0xff));
	out.push_back(static_cast<uint8_t>((value >> 24) & 0xff));
}

struct Rgb
{
	uint8_t r = 0;
	uint8_t g = 0;
	uint8_t b = 0;
};

inline void setError(std::string* error, const std::string& message)
{
	if (error != nullptr)
		*error = message;
}

} // namespace uni2
