// Archive.h -- Archive::put / Archive::get overloads (wire encoding of message fields).
//
#ifndef SWG_ARCHIVE_ARCHIVE_H
#define SWG_ARCHIVE_ARCHIVE_H

#include "ByteStream.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>
#include <utility>

namespace Archive
{
    template <typename T>
    inline typename std::enable_if<std::is_arithmetic<T>::value>::type put(ByteStream &target, const T &source)
    {
        target.put(&source, sizeof(T)); // x86 little-endian memory image
    }

    template <typename T>
    inline typename std::enable_if<std::is_arithmetic<T>::value>::type get(ReadIterator &source, T &target)
    {
        source.get(&target, sizeof(T));
    }

    inline void put(ByteStream &target, const std::string &source)
    {
        if (source.size() < 0xFFFF)
        {
            uint16_t len = static_cast<uint16_t>(source.size());
            put(target, len);
        }
        else
        {
            uint16_t escape = 0xFFFF;
            put(target, escape);
            uint32_t len = static_cast<uint32_t>(source.size());
            put(target, len);
        }
        target.put(source.data(), source.size());
    }

    inline void get(ReadIterator &source, std::string &target)
    {
        uint16_t len16 = 0;
        get(source, len16);
        uint32_t len = len16;
        if (len16 == 0xFFFF)
            get(source, len);
        if (len > source.getSize())
            throw ReadException("Archive::get(std::string) - length exceeds stream");
        target.assign(reinterpret_cast<const char *>(source.getBuffer()), len);
        source.advance(len);
    }

    // Unicode::String (= std::u16string, see Unicode.h)
    // Archive::put(ByteStream &, const Unicode::String &): u32 character count, then count * 2 raw bytes (UTF-16LE).
    //            callers: AutoVariable<Unicode::String>::pack.
    inline void put(ByteStream &target, const std::u16string &source)
    {
        const uint32_t count = static_cast<uint32_t>(source.size());
        put(target, count);
        if (count)
            target.put(source.data(), static_cast<size_t>(count) * sizeof(char16_t));
    }

    // Archive::get(ReadIterator &, Unicode::String &): reads the u32 count, then assigns count UTF-16 units from the stream and advances by
    // count * 2.  The original does NOT check the count against the remaining bytes (it reads from the raw buffer); this reconstruction throws
    // ReadException instead of reading out of bounds.
    inline void get(ReadIterator &source, std::u16string &target)
    {
        uint32_t count = 0;
        get(source, count);
        // The count is compared with the units left, not the byte size: count * 2 would wrap in the 32-bit size_t of x86 for count >= 2^31, pass the
        // check and end in std::length_error from assign().  Malformed input only; valid messages are not affected.
        if (count > source.getSize() / sizeof(char16_t))
            throw ReadException("Archive::get(Unicode::String) - length exceeds stream");
        const size_t bytes = static_cast<size_t>(count) * sizeof(char16_t);
        target.assign(count, 0);
        if (count)
            std::memcpy(&target[0], source.getBuffer(), bytes);
        source.advance(bytes);
    }

    template <typename A, typename B>
    inline void put(ByteStream &target, const std::pair<A, B> &source)
    {
        put(target, source.first);
        put(target, source.second);
    }

    template <typename A, typename B>
    inline void get(ReadIterator &source, std::pair<A, B> &target)
    {
        get(source, target.first);
        get(source, target.second);
    }

    inline void put(ByteStream &target, const ByteStream &source)
    {
        uint32_t len = static_cast<uint32_t>(source.getSize());
        put(target, len);
        target.put(source.getBuffer(), source.getSize());
    }

    inline void get(ReadIterator &source, ByteStream &target)
    {
        uint32_t len = 0;
        get(source, len);
        if (len > source.getSize())
            throw ReadException("Archive::get(ByteStream) - length exceeds stream");
        target = ByteStream(source.getBuffer(), len);
        source.advance(len);
    }
}

#endif
