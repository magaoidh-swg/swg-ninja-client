// SwgCuiSplash.h -- the start-up splash: three full-screen pages shown one after the other for [ClientUserInterface] splashTimeoutSeconds each (a click or key press
// skips to the next), then the Backdrop goes away and the application's next IoWin takes over.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 UINotification (clock listener: +0x8c page0, +0x90 page1, +0x94 page2, +0x98 index, +0x9c next time).
// The version text and the pages are looked up by the typed CodeData calls; the first two pages are found by name from the page, the third by the SKU rule.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUISPLASH_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUISPLASH_H

#include "CuiMediator.h"
#include "UIEventCallback.h"
#include "UINotification.h"

class UIPage;

class SwgCuiSplash : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiSplash(UIPage &page);

    // any key, character or mouse button press (messages 0..5 and 7..9) makes the current page time out at once
    virtual bool OnMessage(UIWidget *context, const UIMessage &message);
    // the per-frame tick of the UI clock
    void tick();
    void finish();                                                     // deactivates, drops the Backdrop and opens the application's next IoWin

    int getPageIndex() const { return m_pageIndex; }
    float getNextTime() const { return m_nextTime; }
    UIPage *getSplashPage(int index) const { return m_pages[index]; }
    bool isFinished() const { return m_finished; }

protected:
    virtual ~SwgCuiSplash();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiSplash();
    SwgCuiSplash(const SwgCuiSplash &);
    SwgCuiSplash &operator=(const SwgCuiSplash &);

    class ClockListener : public UINotification
    {
    public:
        explicit ClockListener(SwgCuiSplash &owner) : m_owner(owner) {}
        virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, Code notificationCode);
    private:
        SwgCuiSplash &m_owner;
    };

    ClockListener m_clockListener;                                     // +0x88
    UIPage *m_pages[3];                                                // +0x8c .. +0x94
    int m_pageIndex;                                                   // +0x98
    float m_nextTime;                                                  // +0x9c
    bool m_finished;
};

#endif
