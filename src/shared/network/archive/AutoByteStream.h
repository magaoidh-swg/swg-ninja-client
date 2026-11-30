// AutoByteStream.h -- Archive::AutoByteStream / AutoVariableBase / AutoVariable<T>.
//
#ifndef SWG_ARCHIVE_AUTOBYTESTREAM_H
#define SWG_ARCHIVE_AUTOBYTESTREAM_H

#include "Archive.h"

#include <vector>

namespace Archive
{
    class AutoVariableBase
    {
    public:
        virtual ~AutoVariableBase() {}
        virtual void pack(ByteStream &target) const = 0;
        virtual void unpack(ReadIterator &source) = 0;
    };

    template <typename T>
    class AutoVariable : public AutoVariableBase
    {
    public:
        AutoVariable() : m_value() {}
        explicit AutoVariable(const T &v) : m_value(v) {}
        const T &get() const { return m_value; }
        void set(const T &v) { m_value = v; }
        // unqualified calls so that put/get overloads for message element types are found by ADL
        void pack(ByteStream &target) const override
        {
            using Archive::put;
            put(target, m_value);
        }
        void unpack(ReadIterator &source) override
        {
            using Archive::get;
            get(source, m_value);
        }

    private:
        T m_value;
    };

    // AutoArray<T>: u32 element count + elements (the vtables <unsigned char>
    // in the exe). Elements use put/get overloads found by ADL (declared next to the element type).
    template <typename T>
    class AutoArray : public AutoVariableBase
    {
    public:
        AutoArray() {}
        explicit AutoArray(const std::vector<T> &v) : m_values(v) {}
        const std::vector<T> &get() const { return m_values; }
        void set(const std::vector<T> &v) { m_values = v; }
        void pack(ByteStream &target) const override
        {
            using Archive::put;
            const uint32_t count = static_cast<uint32_t>(m_values.size());
            put(target, count);
            for (const T &e : m_values)
                put(target, e);
        }
        void unpack(ReadIterator &source) override
        {
            using Archive::get;
            uint32_t count = 0;
            get(source, count);
            if (count > source.getSize()) // every element is at least 1 byte
                throw ReadException("Archive::AutoArray - element count exceeds stream");
            m_values.clear();
            m_values.reserve(count);
            for (uint32_t i = 0; i < count; ++i)
            {
                T e = T();
                get(source, e);
                m_values.push_back(e);
            }
        }

    private:
        std::vector<T> m_values;
    };

    class AutoByteStream
    {
    public:
        AutoByteStream() = default;
        virtual ~AutoByteStream() {}
        AutoByteStream(const AutoByteStream &) = delete;
        AutoByteStream &operator=(const AutoByteStream &) = delete;

        unsigned int getItemCount() const { return static_cast<unsigned int>(m_members.size()); }
        virtual void pack(ByteStream &target) const;
        virtual void unpack(ReadIterator &source);

    protected:
        void addVariable(AutoVariableBase &var) { m_members.push_back(&var); }

    private:
        std::vector<AutoVariableBase *> m_members;
    };
}

#endif
