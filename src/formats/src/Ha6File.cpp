#include "sprite/Ha6File.h"

#include "sprite/Common.h"
#include "sprite/Fs.h"

#include <cstring>

namespace uni2 {

namespace {

constexpr size_t kHeaderOffset = 0x20;

class Walker
{
public:
	Walker(const std::vector<uint8_t>& blob, Ha6Document& doc, std::string* error)
		: m_blob(blob), m_doc(doc), m_error(error) {}

	bool run()
	{
		if (m_blob.size() < 0x28 || std::memcmp(m_blob.data(), "Hantei6DataFile", 15) != 0)
			return fail("missing 'Hantei6DataFile' signature");
		if (!tagAt(kHeaderOffset, "_STR"))
			return fail("missing _STR table at 0x20");

		m_sectionCount = u32At(0x24);
		m_pos = 0x28;

		Ha6Sequence* sequence = nullptr;
		Ha6Frame* frame = nullptr;
		Ha6Layer* layer = nullptr;

		while (m_pos + 4 <= m_blob.size())
		{
			const size_t at = m_pos;
			const size_t after = at + 4;

			if (tagAt(at, "PSTR"))
			{
				if (after + 4 > m_blob.size())
					return fail("truncated PSTR");
				m_doc.sequences.emplace_back();
				sequence = &m_doc.sequences.back();
				sequence->id = readU32(m_blob.data() + after);
				m_pos = after + 4;
				frame = nullptr;
				layer = nullptr;
				continue;
			}
			if (tagAt(at, "PEND"))
			{
				sequence = nullptr;
				frame = nullptr;
				layer = nullptr;
				m_pos = after;
				continue;
			}
			if (tagAt(at, "_END"))
			{
				m_pos = after;
				m_doc.endOffset = m_pos;
				m_doc.complete = m_pos == m_blob.size();
				return true;
			}
			if (tagAt(at, "PTT2") || tagAt(at, "PTCN"))
			{
				if (after + 4 > m_blob.size())
					return fail("truncated PTT2/PTCN length");
				const uint32_t length = readU32(m_blob.data() + after);
				if (static_cast<uint64_t>(after) + 4 + length > m_blob.size())
					return fail("PTT2/PTCN name lies outside the file");
				if (sequence != nullptr)
				{
					std::string text(reinterpret_cast<const char*>(m_blob.data() + after + 4), length);
					const size_t zero = text.find('\0');
					if (zero != std::string::npos)
						text.resize(zero);
					if (tagAt(at, "PTT2"))
						sequence->name = std::move(text);
					else
						sequence->code = std::move(text);
				}
				m_pos = after + 4 + length;
				continue;
			}
			if (tagAt(at, "PTIT"))
			{
				if (after + 32 > m_blob.size())
					return fail("truncated PTIT");
				if (sequence != nullptr)
				{
					sequence->name.assign(reinterpret_cast<const char*>(m_blob.data() + after), 32);
					const size_t zero = sequence->name.find('\0');
					if (zero != std::string::npos)
						sequence->name.resize(zero);
				}
				m_pos = after + 32;
				continue;
			}
			if (tagAt(at, "PDS2"))
			{
				if (after + 36 > m_blob.size())
					return fail("truncated PDS2");
				m_pos = after + 36;
				continue;
			}
			if (tagAt(at, "PSTS") || tagAt(at, "PLVL") || tagAt(at, "PFLG") || tagAt(at, "PUPS") ||
				tagAt(at, "PDST") || tagAt(at, "ASSM") || tagAt(at, "FSNA") || tagAt(at, "FSNH") ||
				tagAt(at, "FSNE") || tagAt(at, "FSNI"))
			{
				m_pos = after + 4;
				continue;
			}
			if (tagAt(at, "FSTR"))
			{
				if (sequence == nullptr)
					return fail("FSTR outside a pattern");
				sequence->frames.emplace_back();
				frame = &sequence->frames.back();
				layer = nullptr;
				m_pos = after;
				continue;
			}
			if (tagAt(at, "FEND"))
			{
				frame = nullptr;
				layer = nullptr;
				m_pos = after;
				continue;
			}
			if (tagAt(at, "AFST"))
			{
				m_pos = after;
				if (!walkGfx(frame, layer))
					return false;
				continue;
			}
			if (tagAt(at, "ASST"))
			{
				m_pos = after;
				if (!walkState())
					return false;
				continue;
			}
			if (tagAt(at, "ATST"))
			{
				m_pos = after;
				if (!walkAttack())
					return false;
				continue;
			}
			if (tagAt(at, "EFST"))
			{
				if (after + 4 > m_blob.size())
					return fail("truncated EFST");
				m_pos = after + 4;
				if (!walkEffect())
					return false;
				continue;
			}
			if (tagAt(at, "IFST"))
			{
				if (after + 4 > m_blob.size())
					return fail("truncated IFST");
				m_pos = after + 4;
				if (!walkHitDef())
					return false;
				continue;
			}
			if (tagAt(at, "HRNM") || tagAt(at, "HRAT"))
			{
				if (after + 20 > m_blob.size())
					return fail("truncated hit/attack box record");
				if (frame != nullptr)
				{
					if (tagAt(at, "HRNM"))
						++frame->hitboxCount;
					else
						++frame->attackboxCount;
				}
				m_pos = after + 20;
				continue;
			}
			if (tagAt(at, "HRNS") || tagAt(at, "HRAS"))
			{
				if (after + 8 > m_blob.size())
					return fail("truncated hit/attack box header");
				if (frame != nullptr)
				{
					if (tagAt(at, "HRNS"))
						++frame->hitboxCount;
					else
						++frame->attackboxCount;
				}
				m_pos = after + 8;
				continue;
			}

			return fail("unknown frame/pattern tag '" + tagText(at) + "'");
		}

		return fail("unexpected end of file (missing _END)");
	}

	uint32_t sectionCount() const { return m_sectionCount; }

private:
	bool fail(const std::string& message)
	{
		if (m_error != nullptr)
			*m_error = message + " at offset 0x" + hexOffset(m_pos);
		return false;
	}

	static std::string hexOffset(size_t value)
	{
		static const char* digits = "0123456789abcdef";
		std::string out;
		do
		{
			out.insert(out.begin(), digits[value & 0xf]);
			value >>= 4;
		} while (value != 0);
		return out;
	}

	std::string tagText(size_t at) const
	{
		std::string out;
		for (size_t i = 0; i < 4 && at + i < m_blob.size(); ++i)
		{
			const unsigned char c = m_blob[at + i];
			out.push_back(c >= 0x20 && c < 0x7f ? static_cast<char>(c) : '?');
		}
		return out;
	}

	bool tagAt(size_t at, const char* name) const
	{
		return at + 4 <= m_blob.size() && std::memcmp(m_blob.data() + at, name, 4) == 0;
	}

	bool within(size_t at, size_t length) const
	{
		return at <= m_blob.size() && length <= m_blob.size() - at;
	}

	uint32_t u32At(size_t at) const
	{
		return readU32(m_blob.data() + at);
	}

	bool skip(size_t payload)
	{
		if (!within(m_pos, payload))
			return fail("truncated payload");
		m_pos += payload;
		return true;
	}

	bool walkGfx(Ha6Frame*& frame, Ha6Layer*& layer)
	{
		for (;;)
		{
			if (!within(m_pos, 4))
				return fail("unterminated AFST block");
			const size_t at = m_pos;
			const size_t q = at + 4;

			if (tagAt(at, "AFED"))
			{
				m_pos = q;
				return true;
			}
			if (tagAt(at, "AFGX"))
			{
				if (!within(q, 12))
					return fail("truncated AFGX");
				if (frame == nullptr)
					return fail("AFGX outside a frame");
				Ha6Layer made;
				made.slot = readI32(m_blob.data() + q);
				made.kind = readI32(m_blob.data() + q + 4);
				made.sprite = readI32(m_blob.data() + q + 8);
				frame->layers.push_back(made);
				layer = &frame->layers.back();
				m_pos = q + 12;
				continue;
			}
			if (tagAt(at, "AFOF"))
			{
				if (!within(q, 8))
					return fail("truncated AFOF");
				if (layer != nullptr)
				{
					layer->offsetX = readI32(m_blob.data() + q);
					layer->offsetY = readI32(m_blob.data() + q + 4);
				}
				m_pos = q + 8;
				continue;
			}
			if (tagAt(at, "AFPL"))
			{
				if (!skipAt(q, 4))
					return false;
				m_pos = q + 4;
				continue;
			}
			if (tagAt(at, "AFAL"))
			{
				if (!skipAt(q, 8))
					return false;
				m_pos = q + 8;
				continue;
			}
			if (tagAt(at, "AFRG"))
			{
				if (!skipAt(q, 12))
					return false;
				m_pos = q + 12;
				continue;
			}
			if (tagAt(at, "AFAX") || tagAt(at, "AFAY") || tagAt(at, "AFAZ"))
			{
				if (!skipAt(q, 4))
					return false;
				m_pos = q + 4;
				continue;
			}
			if (tagAt(at, "AFZM"))
			{
				if (!skipAt(q, 8))
					return false;
				m_pos = q + 8;
				continue;
			}
			if (tagAt(at, "AFDL"))
			{
				if (!skipAt(q, 4))
					return false;
				if (frame != nullptr)
					frame->duration = static_cast<int>(readU32(m_blob.data() + q));
				m_pos = q + 4;
				continue;
			}
			if (at + 4 <= m_blob.size() && std::memcmp(m_blob.data() + at, "AFD", 3) == 0 &&
				m_blob[at + 3] >= '0' && m_blob[at + 3] <= '9')
			{
				if (frame != nullptr)
					frame->duration = m_blob[at + 3] - '0';
				m_pos = q;
				continue;
			}
			if (tagAt(at, "AFFL") || tagAt(at, "AFFE") || tagAt(at, "AFJH") || tagAt(at, "AFJP") ||
				tagAt(at, "AFHK") || tagAt(at, "AFPA") || tagAt(at, "AFPR") || tagAt(at, "AFCT") ||
				tagAt(at, "AFLP") || tagAt(at, "AFJC") || tagAt(at, "AFRT") || tagAt(at, "AFID"))
			{
				if (!skipAt(q, 4))
					return false;
				m_pos = q + 4;
				continue;
			}
			if (tagAt(at, "AFF1") || tagAt(at, "AFF2"))
			{
				m_pos = q;
				continue;
			}
			if (tagAt(at, "AFTN") || tagAt(at, "AFGP"))
			{
				if (!skipAt(q, 8))
					return false;
				m_pos = q + 8;
				continue;
			}

			return fail("unknown AF tag '" + tagText(at) + "'");
		}
	}

	bool walkState()
	{
		for (;;)
		{
			if (!within(m_pos, 4))
				return fail("unterminated ASST block");
			const size_t at = m_pos;
			const size_t q = at + 4;

			if (tagAt(at, "ASED"))
			{
				m_pos = q;
				return true;
			}

			size_t payload = static_cast<size_t>(-1);
			if (tagAt(at, "ASV0"))
				payload = 20;
			else if (tagAt(at, "ASVX") || tagAt(at, "ASS1") || tagAt(at, "ASS2"))
				payload = 0;
			else if (tagAt(at, "ASMV") || tagAt(at, "ASCN") || tagAt(at, "ASCS") || tagAt(at, "ASCT") ||
				tagAt(at, "ASCF") || tagAt(at, "ASMX") || tagAt(at, "ASAA") || tagAt(at, "ASYS") ||
				tagAt(at, "ASF0") || tagAt(at, "ASF1"))
				payload = 4;
			else if (tagAt(at, "AST0"))
				payload = 28;

			if (payload == static_cast<size_t>(-1))
				return fail("unknown AS tag '" + tagText(at) + "'");
			if (!skipAt(q, payload))
				return false;
			m_pos = q + payload;
		}
	}

	bool walkAttack()
	{
		for (;;)
		{
			if (!within(m_pos, 4))
				return fail("unterminated ATST block");
			const size_t at = m_pos;
			const size_t q = at + 4;

			if (tagAt(at, "ATED"))
			{
				m_pos = q;
				return true;
			}

			size_t payload = static_cast<size_t>(-1);
			if (tagAt(at, "ATGD") || tagAt(at, "ATHS") || tagAt(at, "ATHT") || tagAt(at, "ATHH") ||
				tagAt(at, "ATF1") || tagAt(at, "ATAT") || tagAt(at, "ATAM") || tagAt(at, "ATCA") ||
				tagAt(at, "ATKK") || tagAt(at, "ATNG") || tagAt(at, "ATUH") || tagAt(at, "ATBT") ||
				tagAt(at, "ATSN") || tagAt(at, "ATSU") || tagAt(at, "ATSP") || tagAt(at, "ATSA") ||
				tagAt(at, "ATSH") || tagAt(at, "ATGN"))
				payload = 4;
			else if (tagAt(at, "ATBC") || tagAt(at, "ATRF"))
				payload = 4;
			else if (tagAt(at, "ATS3") || tagAt(at, "ATS5") || tagAt(at, "ATS6"))
				payload = 0;
			else if (tagAt(at, "ATVV"))
				payload = 8;
			else if (tagAt(at, "ATV2"))
				payload = 56;
			else if (tagAt(at, "ATC0"))
				payload = 12;
			else if (tagAt(at, "ATHE"))
				payload = 8;
			else if (tagAt(at, "ATGV") || tagAt(at, "ATHV"))
			{
				if (!within(q, 4))
					return fail("truncated variable-length AT tag");
				const uint32_t count = readU32(m_blob.data() + q);
				if (count > 4096)
					return fail("implausible variable-length AT tag count");
				payload = 4 + static_cast<size_t>(count) * 4;
			}

			if (payload == static_cast<size_t>(-1))
				return fail("unknown AT tag '" + tagText(at) + "'");
			if (!skipAt(q, payload))
				return false;
			m_pos = q + payload;
		}
	}

	bool walkEffect()
	{
		for (;;)
		{
			if (!within(m_pos, 4))
				return fail("unterminated EFST block");
			const size_t at = m_pos;
			const size_t q = at + 4;

			if (tagAt(at, "EFED"))
			{
				m_pos = q;
				return true;
			}
			if (tagAt(at, "EFTP") || tagAt(at, "EFNO"))
			{
				if (!skipAt(q, 4))
					return false;
				m_pos = q + 4;
				continue;
			}
			if (tagAt(at, "EFPR"))
			{
				if (!within(q, 4))
					return fail("truncated EFPR");
				const uint32_t count = readU32(m_blob.data() + q);
				if (count > 4096)
					return fail("implausible EFPR count");
				const size_t payload = 4 + static_cast<size_t>(count) * 4;
				if (!skipAt(q, payload))
					return false;
				m_pos = q + payload;
				continue;
			}
			return fail("unknown EF tag '" + tagText(at) + "'");
		}
	}

	bool walkHitDef()
	{
		for (;;)
		{
			if (!within(m_pos, 4))
				return fail("unterminated IFST block");
			const size_t at = m_pos;
			const size_t q = at + 4;

			if (tagAt(at, "IFED"))
			{
				m_pos = q;
				return true;
			}
			if (tagAt(at, "IFTP"))
			{
				if (!skipAt(q, 4))
					return false;
				m_pos = q + 4;
				continue;
			}
			if (tagAt(at, "IFPR"))
			{
				if (!within(q, 4))
					return fail("truncated IFPR");
				const uint32_t count = readU32(m_blob.data() + q);
				if (count > 4096)
					return fail("implausible IFPR count");
				const size_t payload = 4 + static_cast<size_t>(count) * 4;
				if (!skipAt(q, payload))
					return false;
				m_pos = q + payload;
				continue;
			}
			return fail("unknown IF tag '" + tagText(at) + "'");
		}
	}

	bool skipAt(size_t at, size_t length)
	{
		if (!within(at, length))
			return fail("truncated tag payload");
		return true;
	}

	const std::vector<uint8_t>& m_blob;
	Ha6Document& m_doc;
	std::string* m_error = nullptr;
	size_t m_pos = 0;
	uint32_t m_sectionCount = 0;
};

} // namespace

bool parseHa6(const std::vector<uint8_t>& blob, Ha6Document& out, std::string* error)
{
	out = Ha6Document{};
	Walker walker(blob, out, error);
	std::string detail;
	if (!walker.run())
	{
		if (error != nullptr && error->empty())
			*error = "malformed .ha6 file";
		return false;
	}
	return true;
}

bool loadHa6File(const std::string& path, Ha6Document& out, std::string* error)
{
	std::vector<uint8_t> blob;
	if (!fs::readFile(path, blob))
	{
		setError(error, "cannot read HA6 file '" + path + "'");
		return false;
	}

	std::string detail;
	if (!parseHa6(blob, out, &detail))
	{
		setError(error, path + ": " + detail);
		return false;
	}
	return true;
}

std::string asciiPreview(const std::string& raw)
{
	std::string out;
	out.reserve(raw.size());
	for (const char c : raw)
	{
		const unsigned char u = static_cast<unsigned char>(c);
		out.push_back(u >= 0x20 && u < 0x7f ? c : '?');
	}
	return out;
}

} // namespace uni2
