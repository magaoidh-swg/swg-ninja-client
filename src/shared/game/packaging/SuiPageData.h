// SuiPageData.h -- the description of a server-driven UI page: id, name, its commands and the object it is tied to.
//
#ifndef SWG_SHARED_GAME_PACKAGING_SUIPAGEDATA_H
#define SWG_SHARED_GAME_PACKAGING_SUIPAGEDATA_H

#include "NetworkId.h"
#include "SuiCommand.h"

#include <string>
#include <vector>

class SuiPageData
{
public:
    typedef std::vector<SuiCommand> SuiCommandVector;

    SuiPageData();
    SuiPageData(int pageId, const std::string &pageName);

    int getPageId() const { return m_pageId; }
    const std::string &getPageName() const { return m_pageName; }
    const NetworkId &getAssociatedObjectId() const { return m_associatedObjectId; }
    float getMaxRangeFromObject() const { return m_maxRangeFromObject; }
    const SuiCommandVector &getCommands() const { return m_commands; }

    bool addCommand(const SuiCommand &command);
    void setAssociatedObjectIdWithMaxRange(const NetworkId &associatedObjectId, float maxRange);
    void subscribeToPropertyForEvent(int eventType, const std::string &eventWidgetName, const std::string &propertyWidgetName, const std::string &propertyName);
    bool subscribeToEvent(int eventType, const std::string &eventWidgetName, const std::string &callback);
    SuiCommand *findSubscribeToEventCommand(int eventType, const std::string &eventWidgetName);
    const SuiCommand *findSubscribeToEventCommand(int eventType, const std::string &eventWidgetName) const;
    SuiCommand *findSubscribeToEventCommandByIndex(int index);
    const SuiCommand *findSubscribeToEventCommandByIndex(int index) const;

    bool operator==(const SuiPageData &rhs) const;
    bool operator!=(const SuiPageData &rhs) const { return !(*this == rhs); }
    bool getPageUpdate(int commandIndex, SuiPageData &pageData) const;

    void get(Archive::ReadIterator &source);
    void put(Archive::ByteStream &target) const;

private:
    int m_pageId;
    std::string m_pageName;
    SuiCommandVector m_commands;
    NetworkId m_associatedObjectId;
    float m_maxRangeFromObject;
};

#endif
