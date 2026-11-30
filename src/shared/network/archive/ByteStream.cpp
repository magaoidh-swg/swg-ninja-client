// ByteStream.cpp -- see ByteStream.h.
#include "ByteStream.h"

#include <cstring>

namespace Archive
{
    ReadIterator::ReadIterator(const ByteStream &source) : m_data(source.getBuffer()), m_size(source.getSize()) {}

    void ReadIterator::get(void *dest, size_t size)
    {
        if (!m_data && size)
            throw ReadException("Archive::ReadIterator::get - read operation on null stream object");
        if (size > m_size - m_pos)
            throw ReadException("Archive::ReadIterator::get - read past end of stream");
        if (size)
            std::memcpy(dest, m_data + m_pos, size);
        m_pos += size;
    }

    void ReadIterator::advance(size_t size)
    {
        if (size > m_size - m_pos)
            throw ReadException("Archive::ReadIterator::advance - past end of stream");
        m_pos += size;
    }

    void ByteStream::put(const void *source, size_t size)
    {
        const uint8_t *p = static_cast<const uint8_t *>(source);
        m_data.insert(m_data.end(), p, p + size);
    }
}
