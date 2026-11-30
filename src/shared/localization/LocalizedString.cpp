// LocalizedString.cpp -- see LocalizedString.h.
#include "LocalizedString.h"

#include "AbstractFile.h"

#include <vector>

const LocalizedString::crc_type LocalizedString::nullCrc = 0xFFFFFFFFu;

namespace
{
    // AbstractFile::read (slot 5, +0x14) returns the byte count.  The original loaders only test it for non-zero (`test eax, eax` after each call:
    // in openLoadFile), so a short non-zero read passes there and leaves the rest of the destination
    // uninitialised.  The reconstruction requires the full count instead (deterministic; identical for every well-formed .stf).
    bool readExact(AbstractFile &file, void *destination, size_t bytes)
    {
        return file.read(destination, static_cast<int>(bytes)) == static_cast<int>(bytes);
    }
}

namespace
{
    // The MSB-first (non-reflected) table for polynomial 0x04C11DB7 stored (verified: entry [1] = 0x04C11DB7
    // [2] = 0x09823B6E, ... the same table as sharedFoundation's CRC).
    struct CrcTable
    {
        unsigned long v[256];
        CrcTable()
        {
            for (unsigned i = 0; i < 256; ++i)
            {
                unsigned long c = static_cast<unsigned long>(i) << 24;
                for (int k = 0; k < 8; ++k)
                    c = (c & 0x80000000ul) ? ((c << 1) ^ 0x04C11DB7ul) : (c << 1);
                v[i] = c & 0xFFFFFFFFul;
            }
        }
    };

    const CrcTable &crcTable()
    {
        static const CrcTable table;
        return table;
    }

    // Reads `count` UTF-16 units. The original allocates count*2+2 bytes up front and fails on a short read; reading in
    // bounded chunks gives the same result without trusting a corrupt count. The byte count is a 32-bit product in the
    // original (count * 2 wraps), so a count >= 0x80000000 behaves like count & 0x7FFFFFFF -- reproduced by the callers. The text is cut at the first embedded NUL
    // because the original builds the string from the NUL-terminated buffer (the wcslen loop).
    bool readUnits(AbstractFile &fl, unsigned long count, Unicode::String &out)
    {
        out.clear();
        unsigned long remaining = count;
        Unicode::unicode_char_t chunk[4096];
        while (remaining)
        {
            const unsigned long n = remaining < 4096ul ? remaining : 4096ul;
            if (!readExact(fl, chunk, static_cast<size_t>(n) * sizeof(Unicode::unicode_char_t)))
                return false;
            out.append(chunk, static_cast<size_t>(n));
            remaining -= n;
        }
        const size_t nul = out.find(static_cast<Unicode::unicode_char_t>(0));
        if (nul != Unicode::String::npos)
            out.resize(nul);
        return true;
    }
}

// zero length -> 0xFFFFFFFF; otherwise init 0xFFFFFFFF, table step, final complement
LocalizedString::crc_type LocalizedString::generateCrc(const void *data, size_t bytes)
{
    if (!bytes)
        return nullCrc;
    const unsigned char *p = static_cast<const unsigned char *>(data);
    const CrcTable &t = crcTable();
    unsigned long crc = 0xFFFFFFFFul;
    for (; bytes; --bytes, ++p)
        crc = (t.v[((crc >> 24) ^ static_cast<unsigned long>(*p)) & 0xFF] ^ (crc << 8)) & 0xFFFFFFFFul;
    return (crc ^ 0xFFFFFFFFul) & 0xFFFFFFFFul;
}

LocalizedString::LocalizedString(id_type id, crc_type sourceCrc, const Unicode::String &str)
    : m_str(str), m_id(id), m_crc(nullCrc), m_sourceCrc(sourceCrc), m_numLines(0), m_lineStarts(0)
{
    resetLineCounts();
    buildCrc();
}

LocalizedString::LocalizedString(id_type id, const Unicode::String &str)
    : m_str(str), m_id(id), m_crc(nullCrc), m_sourceCrc(nullCrc), m_numLines(0), m_lineStarts(0)
{
    resetLineCounts();
    buildCrc();
}

// copies the three scalar fields; the CRCs are copied, not recomputed
LocalizedString::LocalizedString(const LocalizedString &rhs)
    : m_str(rhs.m_str), m_id(rhs.m_id), m_crc(rhs.m_crc), m_sourceCrc(rhs.m_sourceCrc), m_numLines(0), m_lineStarts(0)
{
    resetLineCounts();
}

LocalizedString::LocalizedString() : m_str(), m_id(0), m_crc(nullCrc), m_sourceCrc(nullCrc), m_numLines(0), m_lineStarts(0) {}

LocalizedString::~LocalizedString()
{
    delete[] m_lineStarts;
    m_lineStarts = 0;
    m_numLines = 0;
    m_crc = nullCrc;
    m_sourceCrc = nullCrc;
}

LocalizedString &LocalizedString::operator=(const LocalizedString &rhs)
{
    if (this != &rhs)
    {
        m_str = rhs.m_str;
        m_id = rhs.m_id;
        m_crc = rhs.m_crc;
        m_sourceCrc = rhs.m_sourceCrc;
        resetLineCounts();
    }
    return *this;
}

bool LocalizedString::operator==(const LocalizedString &rhs) const
{
    return m_id == rhs.m_id && m_crc == rhs.m_crc && m_sourceCrc == rhs.m_sourceCrc && m_str == rhs.m_str;
}

const Unicode::String LocalizedString::getStringLine(size_t num) const
{
    if (m_numLines < 2 || num >= m_numLines)
        return m_str;
    if (num == m_numLines - 1)
        return m_str.substr(m_lineStarts[num]);
    return m_str.substr(m_lineStarts[num], (m_lineStarts[num + 1] - m_lineStarts[num] - 1));
}

// CRC over the UTF-16 bytes of the text
void LocalizedString::buildCrc()
{
    m_crc = generateCrc(m_str.data(), m_str.length() * sizeof(Unicode::unicode_char_t));
}

// Line starts are the offsets just after each '\n' found by a search that starts at pos + 1 (so a '\n' at
// index 0 is never counted: the original's first search starts at index 1 as well).
void LocalizedString::resetLineCounts()
{
    const size_t len = m_str.length();
    std::vector<size_t> lineStarts;
    size_t pos = 0;
    for (;;)
    {
        pos = (pos + 1 < len) ? m_str.find(static_cast<Unicode::unicode_char_t>('\n'), pos + 1) : Unicode::String::npos;
        if (pos < len)
            lineStarts.push_back(pos + 1);
        else
            break;
    }

    if (m_lineStarts)
    {
        delete[] m_lineStarts;
        m_lineStarts = 0;
    }
    const size_t num = lineStarts.size();
    m_numLines = num + 1;
    if (m_numLines > 1)
    {
        m_lineStarts = new size_t[m_numLines];
        m_lineStarts[0] = 0;
        for (size_t i = 0; i < num; ++i)
            m_lineStarts[i + 1] = lineStarts[i];
    }
}

// id (u32), dummy time stamp (u32, ignored), character count (u32), count UTF-16 units. Any short read fails.
LocalizedString *LocalizedString::load_0000(AbstractFile &fl)
{
    id_type id = 0;
    unsigned long dummyTime = nullCrc;
    id_type buflen = 0;
    if (!readExact(fl, &id, sizeof(id_type)))
        return 0;
    if (!readExact(fl, &dummyTime, sizeof(unsigned long)))
        return 0;
    if (!readExact(fl, &buflen, sizeof(id_type)))
        return 0;

    Unicode::String text;
    if (!readUnits(fl, buflen & 0x7FFFFFFFul, text))
        return 0;
    return new LocalizedString(id, text);
}

// id (u32), source CRC (u32), character count (u32), UTF-16 units
LocalizedString *LocalizedString::load_0001(AbstractFile &fl)
{
    id_type id = 0;
    crc_type crcSource = nullCrc;
    id_type buflen = 0;
    if (!readExact(fl, &id, sizeof(id_type)))
        return 0;
    if (!readExact(fl, &crcSource, sizeof(crc_type)))
        return 0;
    if (!readExact(fl, &buflen, sizeof(id_type)))
        return 0;

    Unicode::String text;
    if (!readUnits(fl, buflen & 0x7FFFFFFFul, text))
        return 0;
    return new LocalizedString(id, crcSource, text);
}
