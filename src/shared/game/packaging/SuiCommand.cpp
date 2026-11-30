// SuiCommand.cpp -- see SuiCommand.h.
#include "SuiCommand.h"

#include "Archive.h"
#include "Unicode.h"
#include "UtilityDiag.h"

namespace
{
    // tables at (narrow) and (wide): reserve sizes per command type
    const size_t s_narrowSizes[SuiCommand::SCT_numTypes] = { 0, 1, 3, 2, 2, 3, 2, 1 };
    const size_t s_wideSizes[SuiCommand::SCT_numTypes] = { 0, 0, 0, 1, 1, 0, 1, 0 };
}

SuiCommand::SuiCommand() : m_type(SCT_none), m_parametersWide(), m_parametersNarrow() {}

SuiCommand::SuiCommand(Type type, const std::string &targetWidget)
    : m_type(type), m_parametersWide(), m_parametersNarrow()
{
    if (static_cast<unsigned>(type) < SCT_numTypes)
    {
        if (s_narrowSizes[type] > 0)
            m_parametersNarrow.reserve(s_narrowSizes[type]);
        if (s_wideSizes[type] > 0)
            m_parametersWide.reserve(s_wideSizes[type]);
    }
    m_parametersNarrow.push_back(targetWidget);
}

void SuiCommand::initAddChildWidget(const std::string &widgetType, const std::string &widgetName)
{
    m_parametersNarrow.push_back(widgetType);
    m_parametersNarrow.push_back(widgetName);
}

void SuiCommand::initSetProperty(const std::string &propertyName, const Unicode::String &propertyValue)
{
    m_parametersNarrow.push_back(propertyName);
    m_parametersWide.push_back(propertyValue);
}

void SuiCommand::initAddDataItem(const std::string &dataItemName, const Unicode::String &dataItemValue)
{
    m_parametersNarrow.push_back(dataItemName);
    m_parametersWide.push_back(dataItemValue);
}

void SuiCommand::initAddDataSourceContainer(const std::string &name, const Unicode::String &value)
{
    m_parametersNarrow.push_back(name);
    m_parametersWide.push_back(value);
}

void SuiCommand::initSubscribeToEvent(int eventType, const std::string &callback)
{
    static std::string typeString;                                                           // a shared scratch string
    typeString.clear();
    typeString.push_back(static_cast<char>(eventType));
    m_parametersNarrow.push_back(typeString);
    m_parametersNarrow.push_back(callback);
}

void SuiCommand::modifyEventCallback(const std::string &callback)
{
    if (m_parametersNarrow.size() < 3)
    {
        UtilityDiag::warning("SuiCommand::modifyEventCallback on uninitialized callback for widget [%s]", getTargetWidget().c_str());
        return;
    }
    m_parametersNarrow[2] = callback;
}

void SuiCommand::addPropertySubscriptionToEvent(const std::string &widgetName, const std::string &propertyName)
{
    m_parametersNarrow.reserve(m_parametersNarrow.size() + 2);
    m_parametersNarrow.push_back(widgetName);
    m_parametersNarrow.push_back(propertyName);
}

void SuiCommand::getAddChildWidget(std::string &widgetType, std::string &widgetName) const
{
    if (m_parametersNarrow.size() < 3)
    {
        UtilityDiag::warning("SuiCommand::getAddChildWidget() invalid number of narrow parameters [%d] for type [%d]", static_cast<int>(m_parametersNarrow.size()), static_cast<int>(m_type));
        return;
    }
    widgetType = m_parametersNarrow[1];
    widgetName = m_parametersNarrow[2];
}

void SuiCommand::getSetProperty(std::string &propertyName, Unicode::String &propertyValue) const
{
    if (m_parametersNarrow.size() < 2)
    {
        UtilityDiag::warning("SuiCommand::getSetProperty() invalid number of narrow parameters [%d] for type [%d]", static_cast<int>(m_parametersNarrow.size()), static_cast<int>(m_type));
        return;
    }
    if (m_parametersWide.size() < 1)
    {
        UtilityDiag::warning("SuiCommand::getSetProperty() invalid number of wide parameters [%d] for type [%d]", static_cast<int>(m_parametersWide.size()), static_cast<int>(m_type));
        return;
    }
    propertyName = m_parametersNarrow[1];
    propertyValue = m_parametersWide[0];
}

void SuiCommand::getAddDataItem(std::string &dataItemName, Unicode::String &dataItemValue) const
{
    if (m_parametersNarrow.size() < 2)
    {
        UtilityDiag::warning("SuiCommand::getAddDataItem() invalid number of narrow parameters [%d] for type [%d]", static_cast<int>(m_parametersNarrow.size()), static_cast<int>(m_type));
        return;
    }
    if (m_parametersWide.size() < 1)
    {
        UtilityDiag::warning("SuiCommand::getAddDataItem() invalid number of wide parameters [%d] for type [%d]", static_cast<int>(m_parametersWide.size()), static_cast<int>(m_type));
        return;
    }
    dataItemName = m_parametersNarrow[1];
    dataItemValue = m_parametersWide[0];
}

void SuiCommand::getAddDataSourceContainer(std::string &name, Unicode::String &value) const
{
    if (m_parametersNarrow.size() < 2)
    {
        UtilityDiag::warning("SuiCommand::getAddDataSourceContainer() invalid number of narrow parameters [%d] for type [%d]", static_cast<int>(m_parametersNarrow.size()), static_cast<int>(m_type));
        return;
    }
    if (m_parametersWide.size() < 1)
    {
        UtilityDiag::warning("SuiCommand::getAddDataSourceContainer() invalid number of wide parameters [%d] for type [%d]", static_cast<int>(m_parametersWide.size()), static_cast<int>(m_type));
        return;
    }
    name = m_parametersNarrow[1];
    value = m_parametersWide[0];
}

void SuiCommand::getSubscribeToEventCallback(int &eventType, std::string &callback) const
{
    if (m_parametersNarrow.size() < 3)
    {
        UtilityDiag::warning("SuiCommand::getSubscribeToEventCallback() invalid number of narrow parameters [%d] for type [%d]", static_cast<int>(m_parametersNarrow.size()), static_cast<int>(m_type));
        return;
    }
    if (m_parametersNarrow[1].empty())
        UtilityDiag::warning("SuiCommand empty event type for subscription");
    else
        eventType = static_cast<signed char>(m_parametersNarrow[1][0]);
    callback = m_parametersNarrow[2];
}

void SuiCommand::getPropertySubscriptionsForEvent(WidgetPropertyVector &widgetProperties) const
{
    const int paramCount = static_cast<int>(m_parametersNarrow.size());
    if (m_parametersNarrow.size() < 3)
    {
        UtilityDiag::warning("SuiCommand::getPropertySubscriptionsForEvent() invalid number of narrow parameters [%d] for type [%d]", paramCount, static_cast<int>(m_type));
        return;
    }
    widgetProperties.reserve(static_cast<size_t>((paramCount - 3) / 2));
    for (int i = 3; i < paramCount;)
    {
        SuiWidgetProperty prop;
        prop.widgetName = m_parametersNarrow[static_cast<size_t>(i++)];
        // an odd trailing parameter would make the original read past the list; the property name is then empty
        if (i < paramCount)
            prop.propertyName = m_parametersNarrow[static_cast<size_t>(i)];
        ++i;
        widgetProperties.push_back(prop);
    }
}

const std::string &SuiCommand::getTargetWidget() const
{
    if (m_parametersNarrow.empty())
    {
        UtilityDiag::warning("SuiCommand::getTargetWidget() invalid number of parameters [%d] for type [%d]", 0, static_cast<int>(m_type));
        static const std::string s_empty;                                                           // the original returns a dangling pointer to the empty storage
        return s_empty;
    }
    return m_parametersNarrow[0];
}

bool SuiCommand::operator==(const SuiCommand &rhs) const
{
    return m_type == rhs.m_type && m_parametersWide == rhs.m_parametersWide && m_parametersNarrow == rhs.m_parametersNarrow;
}

void SuiCommand::get(Archive::ReadIterator &source)
{
    uint8_t type = 0;
    Archive::get(source, type);
    m_type = static_cast<Type>(type);

    // wide parameters (cleared, u32 count, Unicode::String each)
    m_parametersWide.clear();
    int count = 0;
    Archive::get(source, count);
    for (int i = 0; i < count; ++i)
    {
        Unicode::String element;
        Archive::get(source, element);
        m_parametersWide.push_back(element);
    }

    // narrow parameters (cleared, u32 count, std::string each)
    m_parametersNarrow.clear();
    count = 0;
    Archive::get(source, count);
    for (int i = 0; i < count; ++i)
    {
        std::string element;
        Archive::get(source, element);
        m_parametersNarrow.push_back(element);
    }
}

void SuiCommand::put(Archive::ByteStream &target) const
{
    Archive::put(target, static_cast<uint8_t>(m_type));
    Archive::put(target, static_cast<int>(m_parametersWide.size()));
    for (size_t i = 0; i < m_parametersWide.size(); ++i)
        Archive::put(target, m_parametersWide[i]);
    Archive::put(target, static_cast<int>(m_parametersNarrow.size()));
    for (size_t i = 0; i < m_parametersNarrow.size(); ++i)
        Archive::put(target, m_parametersNarrow[i]);
}
