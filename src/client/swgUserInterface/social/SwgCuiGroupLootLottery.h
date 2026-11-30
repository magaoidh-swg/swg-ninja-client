// SwgCuiGroupLootLottery.h -- the group loot lottery window: the objects the group may win in a container (shown by an inventory container viewer that cannot drag
// or double click them), the None / Selection / All buttons and a 30 second countdown bar; closing it sends the chosen objects to the server.
//
//
// Original layout (sizeof 0xb0): UIEventCallback (4 bytes) | CuiMediator at +4 (0x84) | +0x88 buttonNone | +0x8c buttonSelection | +0x90 buttonAll | +0x94 (unused, 0) |
//   +0x98 timerHolster (UIPage, the full scale of the countdown) | +0x9c timer (UIPage, as wide as the remaining fraction (1 - seconds / 30) of the holster's width) | +0xa0 the container viewer | +0xa4 the container
//   provider (SwgCuiContainerProviderDefault, 0x2c bytes) | +0xa8 the ContainerFilter | +0xac float seconds since the window was built.
// Process-wide state: the open windows (in activation order), the cascade offset (20, 40) a new window is placed at, relative to the
// previous one, and the guard of the one time registration of the "can be manipulated" test with the radial menu (CuiRadialMenuManager).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SOCIAL_SWGCUIGROUPLOOTLOTTERY_H
#define SWG_CLIENT_SWGUSERINTERFACE_SOCIAL_SWGCUIGROUPLOOTLOTTERY_H

#include "CuiIconManagerCallback.h"
#include "CuiMediator.h"
#include "NetworkId.h"
#include "SocialHost.h"
#include "SwgCuiInventoryContainerFilter.h"
#include "UIEventCallback.h"

#include <vector>

class ClientObject;
class Object;
class SwgCuiContainerProviderDefault;
class UIPage;
class UIWidget;

namespace SwgCuiGroupLootLotteryNamespace
{
    // shows the default tooltip (overrideTooltip changes nothing) and never takes the double click
    class IconCallback : public CuiIconManagerCallback
    {
    public:
        virtual void overrideTooltip(const ClientObject &obj, Unicode::String &str) const;
        virtual bool overrideDoubleClick(const UIWidget &viewer) const;
    };

    // the lottery items can be neither dragged nor double clicked -- the filter takes over (returns true for) the drag messages (24 .. 29) and the three
    // double click messages (11 .. 13) of their icons
    class ContainerFilter : public SwgCuiInventoryContainerFilter
    {
    public:
        ContainerFilter();                                                                   // creates the IconCallback
        virtual ~ContainerFilter();                                                          // deletes the IconCallback
        virtual bool overrideMessage(const UIWidget *widget, const UIMessage &msg) const;
    };
}

class SwgCuiGroupLootLottery : public UIEventCallback, public CuiMediator
{
public:
    // `container` is the loot container (the viewer lists its contents)
    SwgCuiGroupLootLottery(UIPage &page, ClientObject *container);

    // UIEventCallback -
    virtual void OnButtonPressed(UIWidget *context);                      // slot 11: None (0), Selection (1), All (2) -> sendSelection

    virtual void update(float deltaTimeSecs);                             // slot 4 (CuiMediator vtable at +4)

    // sends the GroupLotteryWindowCloseResults message with the chosen objects and closes the window on the next frame.  0: nothing chosen, 1: the objects
    // selected in the viewer, 2: all the objects of the container
    void sendSelection(int scheme);
    // the loot container (null when the window has no viewer)
    ClientObject *getContainerObject() const;
    // the object is one of the lottery items shown
    bool containsObject(const Object *object) const;

    // builds the window from the page "/PDA.lottery" below `rootPage` and places it relative to the previous one; null when the page does not exist
    static SwgCuiGroupLootLottery *create(UIPage &rootPage, ClientObject *container);
    // the open window of a container
    static SwgCuiGroupLootLottery *find(const ClientObject *container);
    // the server closed the lottery of this container -- sends the selection (scheme 1) and closes; false when no window shows it
    static bool closeFor(const ClientObject *container);
    // registered with the radial menu: an object listed in a lottery window cannot be manipulated
    static bool canBeManipulated(const Object *object);
    static size_t getOpenWindowCount();
    static const UIPoint &getCascadeOffset();

    float getElapsedSeconds() const { return m_elapsed; }
    UIWidget *getButtonNone() const { return m_buttonNone; }
    UIWidget *getButtonSelection() const { return m_buttonSelection; }
    UIWidget *getButtonAll() const { return m_buttonAll; }
    UIPage *getTimerHolster() const { return m_timerHolster; }
    UIPage *getTimer() const { return m_timer; }
    SwgCuiContainerProviderDefault *getProvider() const { return m_provider; }

    static const float TimeoutSeconds;                                    // 30.0f (compared in update, and the divisor of the countdown bar)

protected:
    virtual ~SwgCuiGroupLootLottery();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiGroupLootLottery();
    SwgCuiGroupLootLottery(const SwgCuiGroupLootLottery &);
    SwgCuiGroupLootLottery &operator=(const SwgCuiGroupLootLottery &);

    UIWidget *m_buttonNone;                                               // +0x88 "buttonNone"
    UIWidget *m_buttonSelection;                                          // +0x8c "buttonSelection"
    UIWidget *m_buttonAll;                                                // +0x90 "buttonAll"
    UIPage *m_timerHolster;                                               // +0x98 "timerHolster"
    UIPage *m_timer;                                                      // +0x9c "timer"
    SocialHost::LotteryViewer *m_viewer;                                  // +0xa0 (SwgCuiInventoryContainer)
    SwgCuiContainerProviderDefault *m_provider;                           // +0xa4
    SwgCuiGroupLootLotteryNamespace::ContainerFilter *m_filter;           // +0xa8
    float m_elapsed;                                                      // +0xac
};

#endif
