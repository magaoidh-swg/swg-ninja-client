// ControllerPayloads.cpp -- registry of the 139 ControllerMessageFactory registrations and the payload factory for the ids that
// ObjControllerMessages.cpp does not implement itself.
//
#include "ControllerPayloads.h"

#include <algorithm>

namespace
{
    const ControllerPayloadInfo s_table[] = {
#include "ControllerPayloadTable.inc"
    };

    template <class T>
    std::unique_ptr<ControllerMessageData> makePayload(int32_t id, Archive::ReadIterator &source)
    {
        std::unique_ptr<T> d(new T(id));
        d->unpack(source);
        return std::unique_ptr<ControllerMessageData>(d.release());
    }
}

const ControllerPayloadInfo *controllerPayloadTable(size_t &count)
{
    count = sizeof(s_table) / sizeof(s_table[0]);
    return s_table;
}

const ControllerPayloadInfo *findControllerPayload(int32_t id)
{
    const ControllerPayloadInfo *end = s_table + sizeof(s_table) / sizeof(s_table[0]);
    const ControllerPayloadInfo *it = std::lower_bound(s_table, end, id, [](const ControllerPayloadInfo &e, int32_t v) { return e.id < v; });
    return (it != end && it->id == id) ? it : nullptr;
}

const char *ControllerPayloadBase::getName() const
{
    const ControllerPayloadInfo *info = findControllerPayload(m_id);
    return info ? info->name : "Unknown";
}

const char *extendedControllerMessageName(int32_t id)
{
    const ControllerPayloadInfo *info = findControllerPayload(id);
    return info ? info->name : "";
}

std::unique_ptr<ControllerMessageData> unpackExtendedControllerData(int32_t id, Archive::ReadIterator &source)
{
    switch (id)
    {
#include "ControllerPayloadFactory.inc"
    default:
    {
        const size_t n = source.getSize();
        std::vector<uint8_t> bytes(source.getBuffer(), source.getBuffer() + n);
        source.advance(n);
        return std::unique_ptr<ControllerMessageData>(new UnknownControllerData(id, std::move(bytes)));
    }
    }
}
