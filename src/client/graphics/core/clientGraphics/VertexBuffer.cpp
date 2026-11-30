// VertexBuffer.cpp -- base class + VTXA reader/writer.
//
// VTXA = FORM 'VTXA' { FORM '0001'|'0002'|'0003' { CHUNK 'INFO'; CHUNK 'DATA' } }.
//   0001 (legacy): INFO = int numberOfVertices, int numberOfUVSets, uint flags(1 transformed, 2 normal, 4 diffuse); DATA per vertex
//        position(3f) [ooz] [normal(3f)] [diffuse a,r,g,b as 4f] numberOfUVSets x (u,v).  NOTE: the loader never sets the position
//        bit in the format (the exe has the same quirk), so a 0001 buffer is only meaningful with a plugin descriptor that places a position.
//   0002: INFO = uint format, int numberOfVertices; DATA per vertex position, [ooz], [normal], [color0], [color1], tex sets
//   0003: like 0002 plus [pointSize] between normal and color0 and 'INFO' unchanged.
// A last texture-coordinate set of dimension 4 is dropped (4 floats skipped per vertex) when the option tag 'DOT3' is off.
#include "clientGraphics/VertexBuffer.h"
#include "clientGraphics/GraphicsOptionTags.h"
#include "clientGraphics/VertexBufferIterator.h"
#include "Fatal.h"
#include "Iff.h"

#include <cstring>

namespace
{
    const Tag TAG_VTXA = 0x56545841;   // 'VTXA'
    const Tag TAG_0001 = 0x30303031;
    const Tag TAG_0002 = 0x30303032;
    const Tag TAG_0003 = 0x30303033;
    const Tag TAG_INFO = 0x494e464f;
    const Tag TAG_DATA = 0x44415441;
    const Tag TAG_DOT3 = 0x444f5433;   // 'DOT3' (0x444f5433 tested via GraphicsOptionTags::get)

    // the exe reads raw 4 byte values; keep the bit patterns, never go through a float register
    uint32_t readRaw(Iff &iff) { return iff.read_uint32(); }
    void putRaw(uint8_t *destination, uint32_t value) { std::memcpy(destination, &value, 4); }
    // The exe copies the float components ooz, point size and texture coordinates with fld/fstp (not with integer moves): a signaling
    // NaN comes out quiet (mantissa bit 22 set). Vectors (Iff::read_floatVector) do the same; colors are plain integer copies.
    uint32_t viaX87(uint32_t bits)
    {
        if ((bits & 0x7f800000u) == 0x7f800000u && (bits & 0x007fffffu) != 0 && (bits & 0x00400000u) == 0)
            bits |= 0x00400000u;
        return bits;
    }
    bool atEndOfChunk(Iff &iff) { return iff.getChunkLengthLeft() == 0; }

    void readVector(Iff &iff, uint8_t *destination)
    {
        for (int i = 0; i < 3; ++i)
            putRaw(destination + 4 * i, viaX87(readRaw(iff)));
    }
}

VertexBuffer::~VertexBuffer()
{
    m_descriptor = nullptr;
}

void VertexBuffer::load(Iff &iff)
{
    if (!iff.enterForm(TAG_VTXA))
        Fatal("VertexBuffer::load: expected FORM VTXA");
    const Tag version = iff.getCurrentName();
    if (version == TAG_0001)
        load_0001(iff);
    else if (version == TAG_0002)
        load_0002(iff);
    else if (version == TAG_0003)
        load_0003(iff);
    // any other version: the exe only formats the Iff location for a (compiled out) debug fatal
    iff.exitForm();
}

void VertexBuffer::load_0001(Iff &iff)
{
    iff.enterForm(TAG_0001);
    iff.enterChunk(TAG_INFO);
    const int numberOfVertices = iff.read_int32();
    const int numberOfUVSets = iff.read_int32();
    const uint32_t flags = iff.read_uint32();
    iff.exitChunk();

    uint32_t format = m_format.getFlags();
    if (flags & 1) format |= 2;     // transformed
    if (flags & 2) format |= 4;     // normal
    if (flags & 4) format |= 8;     // diffuse -> color0
    format = (format & 0xfffff0ffu) | (static_cast<uint32_t>(numberOfUVSets) << 8);
    for (int i = 0; i < numberOfUVSets; ++i)
    {
        const unsigned shift = 12 + 2u * static_cast<unsigned>(i);
        format = (format & ~(3u << shift)) | (1u << shift);          // dimension 2
    }
    m_format.setFlags(format);

    VertexBufferWriteIterator v = preLoad(numberOfVertices);
    uint8_t *data = v.rawData();
    const VertexBufferDescriptor &d = *v.getDescriptor();
    iff.enterChunk(TAG_DATA);
    while (!atEndOfChunk(iff))
    {
        readVector(iff, data + d.offsetPosition);
        if ((m_format.getFlags() >> 1) & 1)
            putRaw(data + d.offsetOoz, viaX87(readRaw(iff)));
        if ((m_format.getFlags() >> 2) & 1)
            readVector(iff, data + d.offsetNormal);
        if ((m_format.getFlags() >> 3) & 1)
        {
            float argb[4];                                            // VectorArgb a,r,g,b
            for (int i = 0; i < 4; ++i)
            {
                const uint32_t raw = readRaw(iff);
                std::memcpy(&argb[i], &raw, 4);
            }
            // PackedArgb::PackedArgb(const VectorArgb &) (VectorArgb constructed in {a,r,g,b} order)
            putRaw(data + d.offsetColor0, PackedArgb(VectorArgb(argb[0], argb[1], argb[2], argb[3])).getArgb());
        }
        const int sets = static_cast<int>((m_format.getFlags() >> 8) & 0xf);
        for (int j = 0; j < sets; ++j)
        {
            const uint32_t u = readRaw(iff);
            const uint32_t w = readRaw(iff);
            putRaw(data + d.offsetTextureCoordinateSet[j], viaX87(u));
            putRaw(data + d.offsetTextureCoordinateSet[j] + 4, viaX87(w));
        }
        data += d.vertexSize;
    }
    iff.exitChunk();
    iff.exitForm();
    postLoad();
}

void VertexBuffer::load_0002(Iff &iff)
{
    iff.enterForm(TAG_0002);
    iff.enterChunk(TAG_INFO);
    uint32_t flags = iff.read_uint32();
    m_format.setFlags(flags);
    int sets = static_cast<int>((flags >> 8) & 0xf);
    bool skipDot3 = false;
    if (sets != 0 && ((flags >> (sets * 2 + 10)) & 3) == 3 && !GraphicsOptionTags::get(TAG_DOT3))
    {
        const int reduced = sets - 1;
        const unsigned shift = static_cast<unsigned>(sets + 11 + reduced);
        flags = (~(3u << (shift & 0x1f)) & flags) | (0u << (shift & 0x1f));
        flags = (flags & 0xfffff0ffu) | (static_cast<uint32_t>(reduced) << 8);
        m_format.setFlags(flags);
        sets = reduced;
        skipDot3 = true;
    }
    const int numberOfVertices = iff.read_int32();
    iff.exitChunk();

    VertexBufferWriteIterator v = preLoad(numberOfVertices);
    uint8_t *data = v.rawData();
    const VertexBufferDescriptor &d = *v.getDescriptor();
    iff.enterChunk(TAG_DATA);
    while (!atEndOfChunk(iff))
    {
        const uint32_t f = m_format.getFlags();
        if (f & 1) readVector(iff, data + d.offsetPosition);
        if ((f >> 1) & 1) putRaw(data + d.offsetOoz, viaX87(readRaw(iff)));
        if ((f >> 2) & 1) readVector(iff, data + d.offsetNormal);
        if ((f >> 3) & 1) putRaw(data + d.offsetColor0, readRaw(iff));
        if ((f >> 4) & 1) putRaw(data + d.offsetColor1, readRaw(iff));
        for (int j = 0; j < sets; ++j)
        {
            const int dimension = static_cast<int>((f >> (12 + 2 * j)) & 3) + 1;
            for (int k = 0; k < dimension; ++k)
                putRaw(data + d.offsetTextureCoordinateSet[j] + 4 * k, viaX87(readRaw(iff)));
        }
        if (skipDot3)
            for (int k = 0; k < 4; ++k)
                readRaw(iff);
        data += d.vertexSize;
    }
    postLoad();
    iff.exitChunk();
    iff.exitForm();
}

void VertexBuffer::load_0003(Iff &iff)
{
    iff.enterForm(TAG_0003);
    iff.enterChunk(TAG_INFO);
    uint32_t flags = iff.read_uint32();
    m_format.setFlags(flags);
    int sets = static_cast<int>((flags >> 8) & 0xf);
    bool skipDot3 = false;
    if (sets != 0 && ((flags >> (sets * 2 + 10)) & 3) == 3 && !GraphicsOptionTags::get(TAG_DOT3))
    {
        const int reduced = sets - 1;
        const unsigned shift = static_cast<unsigned>(sets + 11 + reduced);
        flags = (~(3u << (shift & 0x1f)) & flags) | (0u << (shift & 0x1f));
        flags = (flags & 0xfffff0ffu) | (static_cast<uint32_t>(reduced) << 8);
        m_format.setFlags(flags);
        sets = reduced;
        skipDot3 = true;
    }
    const int numberOfVertices = iff.read_int32();
    iff.exitChunk();

    VertexBufferWriteIterator v = preLoad(numberOfVertices);
    uint8_t *data = v.rawData();
    const VertexBufferDescriptor &d = *v.getDescriptor();
    iff.enterChunk(TAG_DATA);
    while (!atEndOfChunk(iff))
    {
        const uint32_t f = m_format.getFlags();
        if (f & 1) readVector(iff, data + d.offsetPosition);
        if ((f >> 1) & 1) putRaw(data + d.offsetOoz, viaX87(readRaw(iff)));
        if ((f >> 2) & 1) readVector(iff, data + d.offsetNormal);
        if ((f >> 5) & 1) putRaw(data + d.offsetPointSize, viaX87(readRaw(iff)));
        if ((f >> 3) & 1) putRaw(data + d.offsetColor0, readRaw(iff));
        if ((f >> 4) & 1) putRaw(data + d.offsetColor1, readRaw(iff));
        for (int j = 0; j < sets; ++j)
        {
            const int dimension = static_cast<int>((f >> (12 + 2 * j)) & 3) + 1;
            for (int k = 0; k < dimension; ++k)
                putRaw(data + d.offsetTextureCoordinateSet[j] + 4 * k, viaX87(readRaw(iff)));
        }
        if (skipDot3)
            for (int k = 0; k < 4; ++k)
                readRaw(iff);
        data += d.vertexSize;
    }
    postLoad();
    iff.exitChunk();
    iff.exitForm();
}

// ---------------------------------------------------------------------------------------------------------------------------------
// VertexBuffer::write -- FORM VTXA { FORM 0003 { INFO(uint flags, int count) DATA(vertices) } }
namespace
{
    void putBigEndian(std::vector<uint8_t> &out, size_t at, uint32_t value)
    {
        out[at] = static_cast<uint8_t>(value >> 24);
        out[at + 1] = static_cast<uint8_t>(value >> 16);
        out[at + 2] = static_cast<uint8_t>(value >> 8);
        out[at + 3] = static_cast<uint8_t>(value);
    }
    void appendTag(std::vector<uint8_t> &out, Tag tag)
    {
        out.push_back(static_cast<uint8_t>(tag >> 24)); out.push_back(static_cast<uint8_t>(tag >> 16));
        out.push_back(static_cast<uint8_t>(tag >> 8));  out.push_back(static_cast<uint8_t>(tag));
    }
    void appendLittleEndian(std::vector<uint8_t> &out, uint32_t value)
    {
        for (int i = 0; i < 4; ++i)
            out.push_back(static_cast<uint8_t>(value >> (8 * i)));
    }
    // opens a FORM/chunk: header with a size patched by close(); returns the position of the size field
    size_t openBlock(std::vector<uint8_t> &out, Tag blockTag, bool isForm, Tag formName)
    {
        appendTag(out, blockTag);
        const size_t sizeAt = out.size();
        out.insert(out.end(), 4, 0);
        if (isForm)
            appendTag(out, formName);
        return sizeAt;
    }
    void closeBlock(std::vector<uint8_t> &out, size_t sizeAt)
    {
        putBigEndian(out, sizeAt, static_cast<uint32_t>(out.size() - (sizeAt + 4)));
    }
    void appendRaw(std::vector<uint8_t> &out, const uint8_t *source, int bytes)
    {
        out.insert(out.end(), source, source + bytes);
    }
    // float components copied with fld/fstp by the writer (see viaX87 above)
    void appendFloats(std::vector<uint8_t> &out, const uint8_t *source, int floats)
    {
        for (int i = 0; i < floats; ++i)
        {
            uint32_t bits;
            std::memcpy(&bits, source + 4 * i, 4);
            bits = viaX87(bits);
            appendLittleEndian(out, bits);
        }
    }
}

void VertexBuffer::write(std::vector<uint8_t> &out, VertexBufferReadIterator v, int numberOfVertices) const
{
    const Tag form = 0x464f524d;   // 'FORM'
    const size_t vtxa = openBlock(out, form, true, TAG_VTXA);
    const size_t v3 = openBlock(out, form, true, TAG_0003);
    const size_t info = openBlock(out, TAG_INFO, false, 0);
    appendLittleEndian(out, m_format.getFlags());
    appendLittleEndian(out, static_cast<uint32_t>(numberOfVertices));
    closeBlock(out, info);
    const size_t dataChunk = openBlock(out, TAG_DATA, false, 0);
    const uint32_t flags = m_format.getFlags();
    const VertexBufferDescriptor &descriptor = *v.getDescriptor();
    const uint8_t *data = static_cast<const uint8_t *>(v.getDataPointer());
    for (int n = numberOfVertices; n != 0; --n)
    {
        if (flags & 1) appendRaw(out, data + descriptor.offsetPosition, 12);
        if ((flags >> 1) & 1) appendFloats(out, data + descriptor.offsetOoz, 1);
        if ((flags >> 2) & 1) appendRaw(out, data + descriptor.offsetNormal, 12);
        if ((flags >> 5) & 1) appendFloats(out, data + descriptor.offsetPointSize, 1);
        if ((flags >> 3) & 1) appendRaw(out, data + descriptor.offsetColor0, 4);
        if ((flags >> 4) & 1) appendRaw(out, data + descriptor.offsetColor1, 4);
        const int sets = static_cast<int>((flags >> 8) & 0xf);
        for (int j = 0; j < sets; ++j)
        {
            const int dimension = static_cast<int>((flags >> (12 + 2 * j)) & 3) + 1;
            appendFloats(out, data + descriptor.offsetTextureCoordinateSet[j], dimension);
        }
        data += descriptor.vertexSize;
    }
    closeBlock(out, dataChunk);
    closeBlock(out, v3);
    closeBlock(out, vtxa);
}
