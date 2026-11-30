// SuiCommand.h -- one command of a server-driven UI ("SUI") page: add a widget, set a property, add a data item, subscribe to an event, ...
//
#ifndef SWG_SHARED_GAME_PACKAGING_SUICOMMAND_H
#define SWG_SHARED_GAME_PACKAGING_SUICOMMAND_H

#include "Archive.h"
#include "SuiWidgetProperty.h"
#include "Unicode.h"

#include <string>
#include <vector>

class SuiCommand
{
public:
    enum Type
    {
        SCT_none,
        SCT_clearDataSource,
        SCT_addChildWidget,
        SCT_setProperty,
        SCT_addDataItem,
        SCT_subscribeToEvent,
        SCT_addDataSourceContainer,
        SCT_clearDataSourceContainer,
        SCT_numTypes
    };

    typedef std::vector<Unicode::String> UnicodeStringVector;
    typedef std::vector<std::string> StringVector;
    typedef std::vector<SuiWidgetProperty> WidgetPropertyVector;

    SuiCommand();                                                                       // an all-zero object; ~SuiCommand is implicit
    SuiCommand(Type type, const std::string &targetWidget);

    void initAddChildWidget(const std::string &widgetType, const std::string &widgetName);
    void initSetProperty(const std::string &propertyName, const Unicode::String &propertyValue);
    void initAddDataItem(const std::string &dataItemName, const Unicode::String &dataItemValue);
    void initAddDataSourceContainer(const std::string &name, const Unicode::String &value);
    void initSubscribeToEvent(int eventType, const std::string &callback);
    void addPropertySubscriptionToEvent(const std::string &widgetName, const std::string &propertyName);
    void modifyEventCallback(const std::string &callback);

    void getAddChildWidget(std::string &widgetType, std::string &widgetName) const;
    void getSetProperty(std::string &propertyName, Unicode::String &propertyValue) const;
    void getAddDataItem(std::string &dataItemName, Unicode::String &dataItemValue) const;
    void getAddDataSourceContainer(std::string &name, Unicode::String &value) const;
    void getSubscribeToEventCallback(int &eventType, std::string &callback) const;
    void getPropertySubscriptionsForEvent(WidgetPropertyVector &widgetProperties) const;

    Type getType() const { return m_type; }
    const std::string &getTargetWidget() const;
    const UnicodeStringVector &getParametersWide() const { return m_parametersWide; }
    const StringVector &getParametersNarrow() const { return m_parametersNarrow; }

    bool operator==(const SuiCommand &rhs) const;
    bool operator!=(const SuiCommand &rhs) const { return !(*this == rhs); }

    void get(Archive::ReadIterator &source);
    void put(Archive::ByteStream &target) const;

private:
    Type m_type;
    UnicodeStringVector m_parametersWide;
    StringVector m_parametersNarrow;
};

#endif
