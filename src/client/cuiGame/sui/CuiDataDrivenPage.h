// CuiDataDrivenPage.h -- a server driven ("SUI") page: a copy of a UI page template that the server fills with widgets, properties and data items through
// SuiCommands, and whose events (button presses, selections, close) the server subscribes to.
#ifndef SWG_CLIENT_CUIGAME_SUI_CUIDATADRIVENPAGE_H
#define SWG_CLIENT_CUIGAME_SUI_CUIDATADRIVENPAGE_H

#include "CuiMediator.h"
#include "SuiPageData.h"

#include <map>
#include <string>
#include <utility>
#include <vector>

class CuiDataDrivenPageListener;
class SuiCommand;
class UIButton;

class CuiDataDrivenPage : public CuiMediator
{
public:
    // the (widget path, property name) pairs an event subscription reports back (SuiWidgetProperty)
    typedef std::pair<std::string, std::string> SubscribedProperty;

    struct EventSubscription                    // the map value at +0x20 of a node of the map at +0x94
    {
        EventSubscription() : eventSubscriptionIndex(0) {}
        int eventSubscriptionIndex;             // the index of the subscription in the stream of subscribe commands (m_nextEventSubscriptionIndex when it was added)
        std::vector<SubscribedProperty> subscribedProperties;
    };

    // (eventType, widget path relative to the page) -> subscription
    typedef std::map<std::pair<int, std::string>, EventSubscription> EventSubscriptionMap;

    CuiDataDrivenPage(const std::string &name, UIPage &page, int clientPageId);

    virtual bool close();
    virtual void update(float deltaTimeSecs);                                         // slot 4 (CuiMediator::update)
    virtual void handleMediatorPropertiesChanged();

    int getPageId() const { return m_pageId; }
    bool isClosed() const { return m_closed; }
    void setClosed(bool closed) { m_closed = closed; }

    // tells the server about `eventType` on `widget` (nullptr: the page itself) when the page subscribed to it.  Only an active page reports, except the
    // two close events (9 / 10).
    void onEvent(int eventType, const UIWidget *widget);

    // the first call builds the page, later calls update it (the subscribe commands are only taken the first time)
    void processPageData(const SuiPageData &pageData);

    // remembers a (widget path, property name) pair; the pre-CU page never consumes the list (reads it, nothing calls that)
    void addCodeDataPair(const std::string &first, const std::string &second);

    // replaces every "%name%" by the CodeData string `name` of the page.  Reconstructed bug for bug: the name is substr(pos + 1, endPos - 1)
    // (narrow) / substr(pos + 1, endPos) (wide) and the text between two tokens is append(input, endPos + 1, nextPos) with the next position as the COUNT.  An
    // unterminated token leaves the string untouched.
    void expandTokens(std::string &input) const;
    void expandTokens(Unicode::String &input) const;

    // a property value "text\0rest": the text before the NUL replaces the value; true when `rest` was not empty (the value is then not %-expanded)
    static bool splitAtNul(Unicode::String &value);

    const EventSubscriptionMap &getSubscribedEvents() const { return *m_subscribedEvents; }
    const std::vector<CuiMediator *> *getMediators() const { return m_mediators; }
    CuiDataDrivenPageListener *getListener() const { return m_listener; }
    bool isInitializedWithPageData() const { return m_initializedWithPageData; }
    bool isWindowNameFound() const { return m_windowNameFound; }
    int getNextEventSubscriptionIndex() const { return m_nextEventSubscriptionIndex; }

protected:
    virtual ~CuiDataDrivenPage();
    virtual void performActivate();
    virtual void performDeactivate();
    virtual UIEventCallback *getCallbackObject();

private:
    CuiDataDrivenPage();
    CuiDataDrivenPage(const CuiDataDrivenPage &);
    CuiDataDrivenPage &operator=(const CuiDataDrivenPage &);

    void executeCommand(const SuiCommand &command);

    std::vector<std::pair<std::string, std::string> > *m_codeDataPairs;               // +0x84
    int m_pageId;                                                                     // +0x88
    bool m_ok;                                                                        // +0x8c
    std::vector<CuiMediator *> *m_mediators;                                          // +0x90
    EventSubscriptionMap *m_subscribedEvents;                                         // +0x94
    CuiDataDrivenPageListener *m_listener;                                            // +0x98
    bool m_initializedWithPageData;                                                   // +0x9c
    bool m_windowNameFound;                                                           // +0x9d
    int m_nextEventSubscriptionIndex;                                                 // +0xa0
    bool m_closed;                                                                    // +0xa4
};

#endif
