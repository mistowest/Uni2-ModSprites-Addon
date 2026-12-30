#include "sprite/Sha256.h"

#include "sprite/Fs.h"

#include <cstring>

namespace uni2 {

namespace {

constexpr uint32_t kRound[64] = {
	0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
	0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
	0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
	0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
	0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
	0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
	0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
	0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
};

inline uint32_t rotateRight(uint32_t value, int bits)
{
	return (value >> bits) | (value << (32 - bits));
}

class Sha256
{
public:
	Sha256()
	{
		m_state[0] = 0x6a09e667u;
		m_state[1] = 0xbb67ae85u;
		m_state[2] = 0x3c6ef372u;
		m_state[3] = 0xa54ff53au;
		m_state[4] = 0x510e527fu;
		m_state[5] = 0x9b05688cu;
		m_state[6] = 0x1f83d9abu;
		m_state[7] = 0x5be0cd19u;
	}

	void update(const uint8_t* data, size_t size)
	{
		for (size_t i = 0; i < size; ++i)
		{
			m_block[m_blockSize++] = data[i];
			m_totalBytes += 1;
			if (m_blockSize == 64)
			{
				compress(m_block);
				m_blockSize = 0;
			}
		}
	}

	std::string finish()
	{
		const uint64_t bitLength = m_totalBytes * 8;
		uint8_t padding = 0x80;
		update(&padding, 1);
		padding = 0;
		while (m_blockSize != 56)
			update(&padding, 1);

		uint8_t lengthBytes[8] = {};
		for (int i = 0; i < 8; ++i)
			lengthBytes[7 - i] = static_cast<uint8_t>((bitLength >> (8 * i)) & 0xff);
		for (int i = 0; i < 8; ++i)
			m_block[m_blockSize++] = lengthBytes[i];
		compress(m_block);
		m_blockSize = 0;

		static const char* const kHex = "0123456789abcdef";
		std::string out;
		out.reserve(64);
		for (int i = 0; i < 8; ++i)
		{
			for (int shift = 28; shift >= 0; shift -= 4)
				out.push_back(kHex[(m_state[i] >> shift) & 0xf]);
		}
		return out;
	}

private:
	void compress(const uint8_t block[64])
	{
		uint32_t w[64] = {};
		for (int i = 0; i < 16; ++i)
		{
			w[i] = (static_cast<uint32_t>(block[i * 4]) << 24)
				| (static_cast<uint32_t>(block[i * 4 + 1]) << 16)
				| (static_cast<uint32_t>(block[i * 4 + 2]) << 8)
				| static_cast<uint32_t>(block[i * 4 + 3]);
		}
		for (int i = 16; i < 64; ++i)
		{
			const uint32_t s0 = rotateRight(w[i - 15], 7) ^ rotateRight(w[i - 15], 18) ^ (w[i - 15] >> 3);
			const uint32_t s1 = rotateRight(w[i - 2], 17) ^ rotateRight(w[i - 2], 19) ^ (w[i - 2] >> 10);
			w[i] = w[i - 16] + s0 + w[i - 7] + s1;
		}

		uint32_t a = m_state[0];
		uint32_t b = m_state[1];
		uint32_t c = m_state[2];
		uint32_t d = m_state[3];
		uint32_t e = m_state[4];
		uint32_t f = m_state[5];
		uint32_t g = m_state[6];
		uint32_t h = m_state[7];

		for (int i = 0; i < 64; ++i)
		{
			const uint32_t s1 = rotateRight(e, 6) ^ rotateRight(e, 11) ^ rotateRight(e, 25);
			const uint32_t ch = (e & f) ^ (~e & g);
			const uint32_t t1 = h + s1 + ch + kRound[i] + w[i];
			const uint32_t s0 = rotateRight(a, 2) ^ rotateRight(a, 13) ^ rotateRight(a, 22);
			const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
			const uint32_t t2 = s0 + maj;

			h = g;
			g = f;
			f = e;
			e = d + t1;
			d = c;
			c = b;
			b = a;
			a = t1 + t2;
		}

		m_state[0] += a;
		m_state[1] += b;
		m_state[2] += c;
		m_state[3] += d;
		m_state[4] += e;
		m_state[5] += f;
		m_state[6] += g;
		m_state[7] += h;
	}

	uint32_t m_state[8] = {};
	uint8_t m_block[64] = {};
	size_t m_blockSize = 0;
	uint64_t m_totalBytes = 0;
};

} // namespace

std::string sha256Hex(const uint8_t* data, size_t size)
{
	Sha256 hash;
	if (size > 0)
		hash.update(data, size);
	return hash.finish();
}

std::string sha256Hex(const std::vector<uint8_t>& data)
{
	return sha256Hex(data.data(), data.size());
}

std::string sha256Hex(const std::string& text)
{
	return sha256Hex(reinterpret_cast<const uint8_t*>(text.data()), text.size());
}

std::string sha256FileHex(const std::string& path, std::string* error)
{
	std::vector<uint8_t> data;
	if (!fs::readFile(path, data, error))
		return {};
	return sha256Hex(data);
}

} // namespace uni2
