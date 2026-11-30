// CrcStringTable.cpp -- see CrcStringTable.h.
#include "CrcStringTable.h"
#include <stdexcept>

static const Tag TAG_CSTB = TAG_STR("CSTB");
static const Tag TAG_0000 = TAG_STR("0000");
static const Tag TAG_DATA = TAG_STR("DATA");
static const Tag TAG_CRCT = TAG_STR("CRCT");
static const Tag TAG_STRT = TAG_STR("STRT");
static const Tag TAG_STNG = TAG_STR("STNG");

CrcStringTable::CrcStringTable()
{
}

CrcStringTable::CrcStringTable(const char *fileName)
{
    load(fileName);
}

void CrcStringTable::load(const char *fileName)
{
    std::vector<uint8_t> bytes;
    if (!ObjectTemplateSupport::openFile(fileName, bytes))
        return;                                          // the original silently keeps the table empty
    try
    {
        Iff iff(bytes);
        load(iff);
    }
    catch (const std::exception &e)
    {
        ObjectTemplateSupport::reportLoadProblem(std::string(fileName) + ": CrcStringTable load failed: " + e.what());
    }
}

void CrcStringTable::load(Iff &iff)
{
    if (!iff.enterForm(TAG_CSTB))
        throw std::runtime_error("CrcStringTable: root form is not CSTB");
    if (!iff.atEndOfForm() && iff.getCurrentName() == TAG_0000)
        load0000(iff);
    else
        throw std::runtime_error("CrcStringTable: unknown CSTB version");   // original: diagnostic string path
    iff.exitForm();
}

void CrcStringTable::load0000(Iff &iff)
{
    if (!iff.enterForm(TAG_0000)) throw std::runtime_error("CrcStringTable: missing form 0000");

    if (!iff.enterChunk(TAG_DATA)) throw std::runtime_error("CrcStringTable: missing DATA");
    const int count = iff.read_int32();
    iff.exitChunk();
    if (count < 0 || count > (1 << 24)) throw std::runtime_error("CrcStringTable: bad entry count");

    m_storedCrcs.assign((size_t)count, 0);
    if (!iff.enterChunk(TAG_CRCT)) throw std::runtime_error("CrcStringTable: missing CRCT");
    if (count) iff.read_bytes(&m_storedCrcs[0], (size_t)count * 4);
    iff.exitChunk();

    m_stringOffsets.assign((size_t)count, 0);
    if (!iff.enterChunk(TAG_STRT)) throw std::runtime_error("CrcStringTable: missing STRT");
    if (count) iff.read_bytes(&m_stringOffsets[0], (size_t)count * 4);
    iff.exitChunk();

    if (!iff.enterChunk(TAG_STNG)) throw std::runtime_error("CrcStringTable: missing STNG");
    const size_t blockLen = iff.getChunkLengthLeft();
    m_stringBlock.assign(blockLen + 1, '\0');           // +1: guarantees a terminator for the last string
    if (blockLen) iff.read_bytes(&m_stringBlock[0], blockLen);
    iff.exitChunk();

    // the original recomputes every CRC from its string and discards the CRCT chunk contents
    m_crcs.assign((size_t)count, 0);
    for (int i = 0; i < count; ++i)
    {
        if (m_stringOffsets[(size_t)i] >= blockLen)
            throw std::runtime_error("CrcStringTable: string offset out of range");
        m_crcs[(size_t)i] = ObjectTemplateSupport::calculateCrc(&m_stringBlock[m_stringOffsets[(size_t)i]]);
    }
    iff.exitForm();
}

CrcStringTable::ConstCharCrcString CrcStringTable::lookUp(const char *string) const
{
    return lookUp(ObjectTemplateSupport::calculateCrc(string));
}

CrcStringTable::ConstCharCrcString CrcStringTable::lookUp(uint32_t crc) const
{
    int lo = 0;
    int hi = (int)m_crcs.size() - 1;
    if (hi >= 0)
    {
        do
        {
            const int mid = (hi + lo) / 2;
            const uint32_t v = m_crcs[(size_t)mid];
            if (crc == v)
            {
                ConstCharCrcString r;
                r.text = &m_stringBlock[m_stringOffsets[(size_t)mid]];
                r.crc = crc;
                return r;
            }
            if (v < crc) lo = mid + 1;
            else         hi = mid - 1;
        } while (lo <= hi);
    }
    return ConstCharCrcString();                        // ("", 0)
}

void CrcStringTable::getAllStrings(std::vector<const char *> &out) const
{
    for (size_t i = 0; i < m_stringOffsets.size(); ++i)
        out.push_back(&m_stringBlock[m_stringOffsets[i]]);
}
