// SuiMessages.cpp -- see SuiMessages.h.
#include "SuiMessages.h"

namespace
{
    void putU32(Archive::ByteStream &target, uint32_t v) { Archive::put(target, v); }
    uint32_t getU32(Archive::ReadIterator &source)
    {
        uint32_t v = 0;
        Archive::get(source, v);
        return v;
    }
    // u32 count + elements. Every element loop of the original compares the count SIGNED (`if (0 < (int)count)` / `jle`:
    // SuiPageData::get, SuiCommand wide / narrow, SuiCreatePage command parameters)
    // so a count with the top bit set reads ZERO elements and the stream continues with the next member. A positive count
    // above the remaining size can only end in the original's ReadIterator exception (every element is at least 1 byte on the
    // wire), which is raised up front instead of after a partial read.
    uint32_t elementCount(const Archive::ReadIterator &source, uint32_t count)
    {
        if (static_cast<int32_t>(count) <= 0)
            return 0;
        if (count > source.getSize())
            throw Archive::ReadException("SUI message - element count exceeds stream");
        return count;
    }
}

// SuiWire::Command (SuiCommand::put / get)
void SuiWire::put(Archive::ByteStream &target, const Command &v)
{
    Archive::put(target, static_cast<uint8_t>(v.type));
    putU32(target, static_cast<uint32_t>(v.wide.size()));
    for (const std::u16string &s : v.wide)
        Archive::put(target, s);
    putU32(target, static_cast<uint32_t>(v.narrow.size()));
    for (const std::string &s : v.narrow)
        Archive::put(target, s);
}

void SuiWire::get(Archive::ReadIterator &source, Command &v)
{
    uint8_t type = 0;
    Archive::get(source, type);
    v.type = type;
    uint32_t count = elementCount(source, getU32(source));
    v.wide.clear();
    v.wide.reserve(count);
    for (uint32_t i = 0; i < count; ++i)
    {
        std::u16string s;
        Archive::get(source, s);
        v.wide.push_back(s);
    }
    count = elementCount(source, getU32(source));
    v.narrow.clear();
    v.narrow.reserve(count);
    for (uint32_t i = 0; i < count; ++i)
    {
        std::string s;
        Archive::get(source, s);
        v.narrow.push_back(s);
    }
}

// SuiWire::PageData -
void SuiWire::put(Archive::ByteStream &target, const PageData &v)
{
    Archive::put(target, v.pageId);
    Archive::put(target, v.pageName);
    putU32(target, static_cast<uint32_t>(v.commands.size()));
    for (const Command &c : v.commands)
        SuiWire::put(target, c);
    Archive::put(target, v.associatedObjectId);
    Archive::put(target, v.maxRangeFromObject);
    Archive::put(target, static_cast<int64_t>(0));   // NetworkId::cms_invalid
}

void SuiWire::get(Archive::ReadIterator &source, PageData &v)
{
    Archive::get(source, v.pageId);
    Archive::get(source, v.pageName);
    const uint32_t count = elementCount(source, getU32(source));
    v.commands.clear();
    v.commands.reserve(count);
    for (uint32_t i = 0; i < count; ++i)
    {
        Command c;
        SuiWire::get(source, c);
        v.commands.push_back(c);
    }
    Archive::get(source, v.associatedObjectId);
    Archive::get(source, v.maxRangeFromObject);
    int64_t discarded = 0;   // read into a temporary NetworkId that is dropped
    Archive::get(source, discarded);
}

// SuiCreatePage::Command element
void put(Archive::ByteStream &target, const SuiCreatePageCommand &v)
{
    putU32(target, v.type);
    putU32(target, static_cast<uint32_t>(v.parameters.size()));
    for (const std::u16string &s : v.parameters)
        Archive::put(target, s);
}

void get(Archive::ReadIterator &source, SuiCreatePageCommand &v)
{
    v.type = getU32(source);
    const uint32_t count = elementCount(source, getU32(source));
    v.parameters.clear();
    v.parameters.reserve(count);
    for (uint32_t i = 0; i < count; ++i)
    {
        std::u16string s;
        Archive::get(source, s);
        v.parameters.push_back(s);
    }
}

// SuiClosedOk property element
void put(Archive::ByteStream &target, const SuiClosedOkProperty &v)
{
    Archive::put(target, v.widget);
    Archive::put(target, v.property);
    Archive::put(target, v.value);
}

void get(Archive::ReadIterator &source, SuiClosedOkProperty &v)
{
    Archive::get(source, v.widget);
    Archive::get(source, v.property);
    Archive::get(source, v.value);
}

// SuiEventNotification (build, unpack)
SuiEventNotification::SuiEventNotification(int32_t pageId, int32_t subscribedEventIndex, int32_t reservePropertyCount)
    : GameNetworkMessage(kMessageName), m_pageId(pageId), m_subscribedEventIndex(subscribedEventIndex), m_subscribedProperties()
{
    addVariable(m_pageId);
    addVariable(m_subscribedEventIndex);
    addVariable(m_subscribedProperties);
    if (reservePropertyCount > 0)
        m_subscribedProperties.reserve(static_cast<size_t>(reservePropertyCount));
}

SuiEventNotification::SuiEventNotification(Archive::ReadIterator &source)
    : GameNetworkMessage(kMessageName), m_pageId(-1), m_subscribedEventIndex(-1), m_subscribedProperties()
{
    addVariable(m_pageId);
    addVariable(m_subscribedEventIndex);
    addVariable(m_subscribedProperties);
    unpack(source);
}
