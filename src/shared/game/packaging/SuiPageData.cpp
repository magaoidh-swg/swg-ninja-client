// SuiPageData.cpp -- see SuiPageData.h.
#include "SuiPageData.h"

#include "NetworkIdArchive.h"
#include "UtilityDiag.h"

SuiPageData::SuiPageData() : m_pageId(0), m_pageName(), m_commands(), m_associatedObjectId(), m_maxRangeFromObject(0.0f) {}

SuiPageData::SuiPageData(int pageId, const std::string &pageName)
    : m_pageId(pageId), m_pageName(pageName), m_commands(), m_associatedObjectId(), m_maxRangeFromObject(0.0f)
{
}

bool SuiPageData::addCommand(const SuiCommand &command)
{
    if (command.getType() == SuiCommand::SCT_subscribeToEvent)
    {
        int eventType = 0;
        std::string callback;
        command.getSubscribeToEventCallback(eventType, callback);
        const std::string &targetWidget = command.getTargetWidget();
        if (findSubscribeToEventCommand(eventType, targetWidget) != nullptr)
        {
            UtilityDiag::warning("SuiPageData::addCommand attempt to add duplicate SCT_subscribeToEvent command.  Type=[%d], target=[%s]", eventType, targetWidget.c_str());
            return false;
        }
    }
    m_commands.push_back(command);
    return true;
}

void SuiPageData::setAssociatedObjectIdWithMaxRange(const NetworkId &associatedObjectId, float maxRange)
{
    m_associatedObjectId = associatedObjectId;
    m_maxRangeFromObject = maxRange;
}

void SuiPageData::subscribeToPropertyForEvent(int eventType, const std::string &eventWidgetName, const std::string &propertyWidgetName, const std::string &propertyName)
{
    SuiCommand *const command = findSubscribeToEventCommand(eventType, eventWidgetName);
    if (command == nullptr)
    {
        SuiCommand newCommand(SuiCommand::SCT_subscribeToEvent, eventWidgetName);
        newCommand.initSubscribeToEvent(eventType, std::string());
        newCommand.addPropertySubscriptionToEvent(propertyWidgetName, propertyName);
        if (!addCommand(newCommand))
            UtilityDiag::warning("SuiPageData::subscribeToPropertyForEvent() failed to addCommand()");
    }
    else
        command->addPropertySubscriptionToEvent(propertyWidgetName, propertyName);
}

bool SuiPageData::subscribeToEvent(int eventType, const std::string &eventWidgetName, const std::string &callback)
{
    SuiCommand *const command = findSubscribeToEventCommand(eventType, eventWidgetName);
    if (command == nullptr)
    {
        SuiCommand newCommand(SuiCommand::SCT_subscribeToEvent, eventWidgetName);
        newCommand.initSubscribeToEvent(eventType, callback);
        if (!addCommand(newCommand))
            UtilityDiag::warning("SuiPageData::subscribeToEvent() failed to addCommand()");
        return true;
    }
    command->modifyEventCallback(callback);
    return false;
}

SuiCommand *SuiPageData::findSubscribeToEventCommand(int eventType, const std::string &eventWidgetName)
{
    for (SuiCommandVector::iterator it = m_commands.begin(); it != m_commands.end(); ++it)
    {
        SuiCommand &command = *it;
        if (command.getType() == SuiCommand::SCT_subscribeToEvent)
        {
            int existingEventType = 0;
            std::string callback;
            command.getSubscribeToEventCallback(existingEventType, callback);
            const std::string &existingTargetWidget = command.getTargetWidget();
            if (eventType == existingEventType && eventWidgetName == existingTargetWidget)
                return &command;
        }
    }
    return nullptr;
}

const SuiCommand *SuiPageData::findSubscribeToEventCommand(int eventType, const std::string &eventWidgetName) const
{
    return const_cast<SuiPageData *>(this)->findSubscribeToEventCommand(eventType, eventWidgetName);
}

SuiCommand *SuiPageData::findSubscribeToEventCommandByIndex(int index)
{
    int currentIndex = 0;
    for (SuiCommandVector::iterator it = m_commands.begin(); it != m_commands.end(); ++it)
    {
        if (it->getType() == SuiCommand::SCT_subscribeToEvent)
        {
            if (currentIndex == index)
                return &*it;
            ++currentIndex;
        }
    }
    return nullptr;
}

const SuiCommand *SuiPageData::findSubscribeToEventCommandByIndex(int index) const
{
    return const_cast<SuiPageData *>(this)->findSubscribeToEventCommandByIndex(index);
}

bool SuiPageData::operator==(const SuiPageData &rhs) const
{
    return m_pageId == rhs.m_pageId && m_pageName == rhs.m_pageName && m_commands == rhs.m_commands && m_associatedObjectId == rhs.m_associatedObjectId &&
           m_maxRangeFromObject == rhs.m_maxRangeFromObject;
}

bool SuiPageData::getPageUpdate(int commandIndex, SuiPageData &pageData) const
{
    if (commandIndex < 0 || commandIndex >= static_cast<int>(m_commands.size()))
        return false;

    pageData.m_pageId = m_pageId;
    pageData.m_pageName = m_pageName;
    pageData.m_associatedObjectId = m_associatedObjectId;
    pageData.m_maxRangeFromObject = m_maxRangeFromObject;
    pageData.m_commands.clear();
    for (SuiCommandVector::const_iterator it = m_commands.begin() + commandIndex; it != m_commands.end(); ++it)
        if (it->getType() != SuiCommand::SCT_subscribeToEvent)
            pageData.m_commands.push_back(*it);
    return true;
}

void SuiPageData::get(Archive::ReadIterator &source)
{
    Archive::get(source, m_pageId);
    Archive::get(source, m_pageName);

    m_commands.clear();
    int count = 0;
    Archive::get(source, count);
    for (int i = 0; i < count; ++i)
    {
        SuiCommand command;
        command.get(source);
        m_commands.push_back(command);
    }

    Archive::get(source, m_associatedObjectId);
    Archive::get(source, m_maxRangeFromObject);
    NetworkId discarded;
    Archive::get(source, discarded);                // the retired location field of old persisted streams
}

void SuiPageData::put(Archive::ByteStream &target) const
{
    Archive::put(target, m_pageId);
    Archive::put(target, m_pageName);
    Archive::put(target, static_cast<int>(m_commands.size()));
    for (size_t i = 0; i < m_commands.size(); ++i)
        m_commands[i].put(target);
    Archive::put(target, m_associatedObjectId);
    Archive::put(target, m_maxRangeFromObject);
    Archive::put(target, NetworkId::cms_invalid);
}
