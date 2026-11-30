// IffWriter.cpp -- see IffWriter.h.
#include "IffWriter.h"
#include "UtilityDiag.h"
#include <cstdio>
#include <cstring>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

IffWriter::IffWriter()
{
    m_data.reserve(1024);
}

void IffWriter::put(const void *p, size_t n)
{
    const uint8_t *b = static_cast<const uint8_t *>(p);
    m_data.insert(m_data.end(), b, b + n);
}

void IffWriter::putBe32(uint32_t v)
{
    const uint8_t b[4] = { static_cast<uint8_t>(v >> 24), static_cast<uint8_t>(v >> 16), static_cast<uint8_t>(v >> 8), static_cast<uint8_t>(v) };
    put(b, 4);
}

// "FORM", size 4 (grown as children are added), form type
void IffWriter::insertForm(Tag name)
{
    putBe32(TAG_FORM);
    Open o;
    o.sizeOffset = m_data.size();
    o.isForm = true;
    o.name = name;
    putBe32(4);
    putBe32(name);
    m_open.push_back(o);
}

// tag, size 0
void IffWriter::insertChunk(Tag name)
{
    putBe32(name);
    Open o;
    o.sizeOffset = m_data.size();
    o.isForm = false;
    o.name = name;
    putBe32(0);
    m_open.push_back(o);
}

static void patchSize(std::vector<uint8_t> &data, size_t sizeOffset, uint32_t size)
{
    data[sizeOffset + 0] = static_cast<uint8_t>(size >> 24);
    data[sizeOffset + 1] = static_cast<uint8_t>(size >> 16);
    data[sizeOffset + 2] = static_cast<uint8_t>(size >> 8);
    data[sizeOffset + 3] = static_cast<uint8_t>(size);
}

void IffWriter::exitForm()
{
    if (m_open.empty() || !m_open.back().isForm)
        UtilityDiag::fatal("IffWriter::exitForm: not inside a form");
    const Open o = m_open.back();
    m_open.pop_back();
    patchSize(m_data, o.sizeOffset, static_cast<uint32_t>(m_data.size() - (o.sizeOffset + 4)));
}

void IffWriter::exitChunk()
{
    if (m_open.empty() || m_open.back().isForm)
        UtilityDiag::fatal("IffWriter::exitChunk: not inside a chunk");
    const Open o = m_open.back();
    m_open.pop_back();
    patchSize(m_data, o.sizeOffset, static_cast<uint32_t>(m_data.size() - (o.sizeOffset + 4)));
}

void IffWriter::insertChunkData(const void *data, size_t length) { if (length) put(data, length); }
void IffWriter::insertChunkData(int32_t value) { put(&value, 4); }
void IffWriter::insertChunkData(uint32_t value) { put(&value, 4); }
void IffWriter::insertChunkData(float value) { put(&value, 4); }

void IffWriter::insertBlock(const std::vector<uint8_t> &completeIffBlock)
{
    if (!completeIffBlock.empty())
        put(completeIffBlock.data(), completeIffBlock.size());
}
void IffWriter::insertChunkData(bool value)
{
    const uint8_t b = value ? 1 : 0;
    put(&b, 1);
}

// strlen + 1 bytes
void IffWriter::insertChunkString(const char *string) { put(string, std::strlen(string) + 1); }

// character count then the UTF-16 units
void IffWriter::insertChunkString(const std::u16string &string)
{
    const int32_t count = static_cast<int32_t>(string.size());
    put(&count, 4);
    if (count)
        put(string.data(), static_cast<size_t>(count) * 2);
}

void IffWriter::insertChunkFloatVector(const Vector &v)
{
    insertChunkData(v.x);
    insertChunkData(v.y);
    insertChunkData(v.z);
}

void IffWriter::insertChunkFloatQuaternion(const Quaternion &q)
{
    insertChunkData(q.w);
    insertChunkData(q.x);
    insertChunkData(q.y);
    insertChunkData(q.z);
}

void IffWriter::insertChunkFloatTransform(const Transform &t)
{
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 4; ++col)
            insertChunkData(t.matrix[row][col]);
}

bool IffWriter::write(const char *fileName, bool makeDirectory) const
{
    if (makeDirectory)
    {
        std::string dir(fileName);
        for (size_t i = 0; i < dir.size(); ++i)
        {
            if (dir[i] == '/' || dir[i] == '\\')
            {
                const std::string part = dir.substr(0, i);
                if (!part.empty() && part.back() != ':')
                    CreateDirectoryA(part.c_str(), 0);
            }
        }
    }
    FILE *f = std::fopen(fileName, "wb");
    if (!f)
        return false;
    const size_t written = m_data.empty() ? 0 : std::fwrite(&m_data[0], 1, m_data.size(), f);
    std::fclose(f);
    return written == m_data.size();
}

// ---------------------------------------------------------------------------------------------------------------------
Vector IffRead::floatVector(Iff &iff)
{
    // reads x, y, z in file order
    const float x = iff.read_float();
    const float y = iff.read_float();
    const float z = iff.read_float();
    return Vector(x, y, z);
}

Quaternion IffRead::floatQuaternion(Iff &iff)
{
    // four floats, handed to Quaternion(w, x, y, z) in file order
    const float w = iff.read_float();
    const float x = iff.read_float();
    const float y = iff.read_float();
    const float z = iff.read_float();
    return Quaternion(w, x, y, z);
}

Transform IffRead::floatTransform(Iff &iff)
{
    // starts from the identity, then 3 rows of 4 floats
    Transform t;
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 4; ++col)
            t.matrix[row][col] = iff.read_float();
    return t;
}

std::u16string IffRead::unicodeString(Iff &iff)
{
    // int32 count, then count UTF-16 units
    const int32_t count = iff.read_int32();
    std::u16string s;
    if (count > 0)
    {
        s.resize(static_cast<size_t>(count));
        iff.read_bytes(&s[0], static_cast<size_t>(count) * 2);
    }
    return s;
}

std::string IffRead::cString(Iff &iff)
{
    // scans at most the bytes left in the chunk for the terminating NUL and consumes it
    std::string s;
    while (iff.getChunkLengthLeft() > 0)
    {
        const char c = static_cast<char>(iff.read_uint8());
        if (c == '\0')
            break;
        s += c;
    }
    return s;
}

namespace
{
    // reads a big-endian uint32 and advances; false when fewer than 4 bytes remain
    bool readBe32(const uint8_t *&p, long &remaining, uint32_t &out)
    {
        if (remaining < 4)
            return false;
        out = (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) | (static_cast<uint32_t>(p[2]) << 8) | p[3];
        p += 4;
        remaining -= 4;
        return true;
    }

    bool validate(const uint8_t *p, long remaining)
    {
        for (;;)
        {
            if (remaining < 1)
                return true;
            uint32_t tag, size;
            if (!readBe32(p, remaining, tag))
                return false;
            if (!readBe32(p, remaining, size))
                return false;
            if (static_cast<int32_t>(size) < 0 || remaining < static_cast<int32_t>(size))
                return false;
            if (tag == 0x464f524du /* FORM */ && !validate(p + 4, static_cast<long>(size) - 4))
                return false;
            remaining -= static_cast<long>(size);
            p += size;
        }
    }
}

bool IffRead::isStructureValid(const uint8_t *data, size_t length)
{
    return validate(data, static_cast<long>(length));
}
