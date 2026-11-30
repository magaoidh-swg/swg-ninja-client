// SuiEventSubscription.h -- key of a SUI event subscription: an event type plus the widget it was raised on.
//
#ifndef SWG_SHARED_GAME_PACKAGING_SUIEVENTSUBSCRIPTION_H
#define SWG_SHARED_GAME_PACKAGING_SUIEVENTSUBSCRIPTION_H

#include <string>

class SuiEventSubscription
{
public:
    SuiEventSubscription() : m_suiEventType(0), m_eventWidgetName() {}
    SuiEventSubscription(int suiEventType, const std::string &eventWidgetName) : m_suiEventType(suiEventType), m_eventWidgetName(eventWidgetName) {}

    bool operator<(const SuiEventSubscription &rhs) const
    {
        if (m_suiEventType < rhs.m_suiEventType)
            return true;
        if (m_suiEventType == rhs.m_suiEventType)
            return m_eventWidgetName < rhs.m_eventWidgetName;
        return false;
    }
    int getSuiEventType() const { return m_suiEventType; }
    const std::string &getEventWidgetName() const { return m_eventWidgetName; }

private:
    int m_suiEventType;
    std::string m_eventWidgetName;
};

#endif
