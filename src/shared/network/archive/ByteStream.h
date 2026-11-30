// ByteStream.h -- Archive::ByteStream / Archive::ReadIterator (the serialization buffer of every network message).
//
#ifndef SWG_ARCHIVE_BYTESTREAM_H
#define SWG_ARCHIVE_BYTESTREAM_H

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace Archive
{
    class ReadException : public std::runtime_error
    {
    public:
        explicit ReadException(const char *what) : std::runtime_error(what) {}
    };

    class ByteStream;

    class ReadIterator
    {
    public:
        ReadIterator() = default;
        ReadIterator(const uint8_t *data, size_t size) : m_data(data), m_size(size) {}
        explicit ReadIterator(const ByteStream &source);

        void get(void *dest, size_t size);
        void advance(size_t size);
        const uint8_t *getBuffer() const { return m_data ? m_data + m_pos : nullptr; }
        size_t getSize() const { return m_size - m_pos; } // bytes remaining
        size_t getReadPosition() const { return m_pos; }

    private:
        const uint8_t *m_data = nullptr;
        size_t m_size = 0;
        size_t m_pos = 0;
    };

    class ByteStream
    {
    public:
        ByteStream() = default;
        ByteStream(const uint8_t *data, size_t size) : m_data(data, data + size) {}

        void put(const void *source, size_t size);
        void clear() { m_data.clear(); }
        const uint8_t *getBuffer() const { return m_data.data(); }
        size_t getSize() const { return m_data.size(); }
        ReadIterator begin() const { return ReadIterator(m_data.data(), m_data.size()); }
        const std::vector<uint8_t> &data() const { return m_data; }

    private:
        std::vector<uint8_t> m_data;
    };
}

#endif
