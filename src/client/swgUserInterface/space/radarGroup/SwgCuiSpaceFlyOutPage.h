// SwgCuiSpaceFlyOutPage.h -- the ship system "fly out" page of the space HUD: the buttons of the ship's systems (armor, capacitor, engine, weapons, shields, reactor) with small
// pop out tabs that show the state of a component for a few seconds when it changes: its damage in percent, or that it was disabled / enabled, demolished / repaired, switched on /
// off, or is low on / back to full power.  A tab also announces the selected weapon group.  Pressing a system button shows its current state.
//
//
// Original layout (0x98): CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 MessageDispatch::Receiver (0xc) | +0x94 MessageDispatch::Callback *.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACEFLYOUTPAGE_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACEFLYOUTPAGE_H

#include "CuiMediator.h"
#include "Receiver.h"
#include "ShipWeaponGroupManager.h"
#include "UIEventCallback.h"
#include "Unicode.h"
#include "UITypes.h"

#include <cstddef>
#include <utility>

class UIButton;
class UIPage;
class UIText;
class UIWidget;
struct ShipDamageMessage;
class ShipObject;

namespace MessageDispatch
{
    class Callback;
    class Emitter;
    class MessageBase;
}

namespace SwgCuiSpaceFlyOutPageNamespace
{
    // the state of one ship slot as the page last saw it
    struct ComponentInfo
    {
        ComponentInfo() : m_isInitialized(false), m_refreshInfo(false), m_damage(0.0f), m_flags(0) {}       // the table is zero initialised (BSS)
        void refresh();                                         // inlined: the next look at the slot shows it again

        bool m_isInitialized;                                   // +0
        bool m_refreshInfo;                                     // +1
        float m_damage;                                         // +4  the last shown fraction of the hit points
        int m_flags;                                            // +8  the last shown ShipComponentFlags
    };

    // one pop out tab (0x20 bytes): a duplicate of the "popOut" page with the texts "text" (component), "percent" and "component" (slot)
    class FlyOutTab
    {
    public:
        FlyOutTab(int chassisSlot, UIPage *parent, UIPage *popup, float lifespan, float disable);
        ~FlyOutTab();
        void setPercent(const Unicode::String &componentName, const Unicode::String &slotName, float percent);       // "<percent>%"
        void setText(const Unicode::String &componentName, const Unicode::String &slotName, const Unicode::String &damageType, const UIString &indexString);
        void setTextOnly(const Unicode::String &text);
        bool update(float timeDeltaSeconds);                    // true when the tab has lived its lifespan
        void resetLifespan() { m_time = 0.0f; }
        int getChassisSlot() const { return m_chassisSlot; }

        UIPage *getFlyout() const { return m_flyout; }
        UIText *getText() const { return m_text; }
        UIText *getPercent() const { return m_percent; }
        UIText *getComponent() const { return m_component; }
        float getLifespan() const { return m_lifespan; }
        float getTime() const { return m_time; }
        float getDisable() const { return m_disable; }

    private:
        FlyOutTab();
        FlyOutTab(const FlyOutTab &);
        FlyOutTab &operator=(const FlyOutTab &);

        UIPage *m_flyout;                                       // +0
        UIText *m_text;                                         // +4
        UIText *m_percent;                                      // +8
        UIText *m_component;                                    // +0xc
        float m_lifespan;                                       // +0x10 Timer expire time
        float m_time;                                           // +0x14 Timer time
        float m_disable;                                        // +0x18 the tab is disabled this long before it is released (the disable effector plays)
        int m_chassisSlot;                                      // +0x1c
    };

    const int SlotCount = 0x70;                                 // ShipChassisSlotType::SCST_num_types

    bool hasValidFlyOutPage(int componentIndex);
    UIButton *getFlyoutButton(int componentIndex);
    void addTypeIndex(UIButton *button, int type, int index);   // the property "TypeIndex<type>" = index
    bool getTypeIndex(const UIButton *button, int type, UIString &indexString);
    FlyOutTab *createTab(int slotIndex, UIPage *parentPage, bool useSound = true);
    void updateTabs(float timeDelta);
    void deleteTabs();
    void deleteTab(FlyOutTab *tab);
    void deleteTab(int chassisSlot);
    void resetComponentInfo();
    Unicode::String getChassisSlotLongName(int chassisSlot);    // the localized "ship_slot_n" name of the component type of the slot
    void updatePlayerShip();
    bool isDesiredComponentFlag(int componentFlag);
    void triggerDamageInformation(UIPage *parentPage, bool forceUpdateAll);
    size_t getTabCount();
    FlyOutTab *findTab(int chassisSlot);
    ComponentInfo &getComponentInfo(int chassisSlot);
    size_t getVisibleButtonCount();                             // the multiset
    size_t getRegisteredPageCount();                            // the map
    UIPage *getPopOutPageSample();
    int getSelectedWeaponGroup();
    void setSelectedWeaponGroup(int group);
    float getSelectedWeaponGroupTime();
    float getUpdateTime();
    void clearStaticStateForTest();
}

class SwgCuiSpaceFlyOutPage : public CuiMediator, public UIEventCallback, public MessageDispatch::Receiver
{
public:
    static const char *const MediatorName;                      // "FlyOut"
    static const float DefaultTabLifespan;                      // 3.5f   0x40600000 (the tab constructor argument)
    static const float DisablePageDuration;                     // 0.25f  0x3e800000: the tab is disabled this long before it ends
    static const float UpdateDuration;                          // 1 / 3  0x3eaaaaab (stored by the constructor)
    static const float WeaponGroupTimeout;                      // 1.0f

    explicit SwgCuiSpaceFlyOutPage(UIPage &page);
    // For a host WITHOUT the window manager only: SwgCuiHudWindowManagerSpace (SpaceHudHost) performs these steps itself and asks SpaceHud::registerHudMediator
    // for the bare constructor; register `[](UIPage &page) { return new SwgCuiSpaceFlyOutPage(page); }` under "SwgCuiSpaceFlyOutPage", NOT this function (the steps would run twice).
    static SwgCuiSpaceFlyOutPage *createForHud(UIPage &flyOutPage);     // the steps of SwgCuiHudWindowManagerSpace around the constructor

    virtual void update(float deltaTimeSecs);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);

    void onShipDamaged(const ShipDamageMessage &message);       // shows the state of every slot again
    void onWeaponGroupChanged(const std::pair<ShipWeaponGroupManager::GroupType, int> &weaponGroup);      // remembers the selected group

protected:
    virtual ~SwgCuiSpaceFlyOutPage();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiSpaceFlyOutPage();
    SwgCuiSpaceFlyOutPage(const SwgCuiSpaceFlyOutPage &);
    SwgCuiSpaceFlyOutPage &operator=(const SwgCuiSpaceFlyOutPage &);

    MessageDispatch::Callback *m_callback;                      // +0x94
};

#endif
