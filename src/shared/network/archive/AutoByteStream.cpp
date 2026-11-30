// AutoByteStream.cpp -- see AutoByteStream.h (pack / unpack).
#include "AutoByteStream.h"

namespace Archive
{
    void AutoByteStream::pack(ByteStream &target) const
    {
        uint16_t count = static_cast<uint16_t>(m_members.size());
        put(target, count);
        for (const AutoVariableBase *v : m_members)
            v->pack(target);
    }

    void AutoByteStream::unpack(ReadIterator &source)
    {
        uint16_t count = 0;
        get(source, count); // like the original, the count is read but not validated
        for (AutoVariableBase *v : m_members)
            v->unpack(source);
    }
}
