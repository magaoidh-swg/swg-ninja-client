// SwgCuiSpaceFlyOutPage.cpp -- see SwgCuiSpaceFlyOutPage.h.
#include "SpaceRadarServices.h"
#include "SwgCuiSpaceFlyOutPage.h"

#include "CachedNetworkId.h"
#include "CuiDamageManager.h"
#include "Game.h"
#include "Message.h"
#include "ProsePackage.h"
#include "ProsePackageManagerClient.h"
#include "ShipChassis.h"
#include "ShipChassisSlot.h"
#include "ShipChassisSlotType.h"
#include "ShipComponentFlags.h"
#include "ShipComponentType.h"
#include "ShipObject.h"
#include "SpaceControlMessages.h"
#include "StringId.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIWidget.h"
#include "UnicodeUtils.h"
#include "X87Precision.h"

#include <cfloat>
#include <cstdio>
#include <map>
#include <set>
#include <string>

const char *const SwgCuiSpaceFlyOutPage::MediatorName = "FlyOut";
const float SwgCuiSpaceFlyOutPage::DefaultTabLifespan = 3.5f;                          // 0x40600000
const float SwgCuiSpaceFlyOutPage::DisablePageDuration = 0.25f;                        // 0x3e800000
const float SwgCuiSpaceFlyOutPage::UpdateDuration = 0.33333334f;                       // 0x3eaaaaab
const float SwgCuiSpaceFlyOutPage::WeaponGroupTimeout = 1.0f;

namespace SwgCuiSpaceFlyOutPageNamespace
{
    namespace
    {
        // ---- the statics of the translation unit ---------------------------------------------------------------------------------------------------------------------
        UIPage *s_popOutPageSample = nullptr;
        CachedNetworkId s_playerShip;
        ComponentInfo s_componentInfo[SlotCount];
        typedef std::map<int, UIButton *> FlyOutRegisteredTabs;
        FlyOutRegisteredTabs s_registeredFlyOutPages;
        std::multiset<const UIButton *> s_buttonVisibleSet;
        typedef std::map<int, FlyOutTab *> FlyOutTabList;
        FlyOutTabList s_flyOutTabs;
        int s_selectedWeaponGroup = -1;
        float s_selectedWeaponGroupTimer = 0.0f;                           // the expire time is 1.0
        float s_updateExpire = 0.0f;                                       // the constructor stores 1/3
        float s_updateTime = 0.0f;
        const float kRepairDiffThreshold = 0.1f;                           // a repair has to change the fraction by 10% (no annoying tick up)
        const float kDamageDiffThreshold = 0.001f;                         // 0.1% for damage
        const float kHundred = 100.0f;

        const Unicode::String s_noSoundModifier = Unicode::narrowToWide(std::string("_group"));
        const Unicode::String s_spaceString = Unicode::narrowToWide(std::string(" "));

        // the StringIds of the translation unit (the table "ui_spacehud": the static initialisers)
        const StringId &selectedGroupProse() { static const StringId id("ui_spacehud", "selectedgroupprose"); return id; }
        const StringId &componentEnabled() { static const StringId id("ui_spacehud", "component_enabled"); return id; }
        const StringId &componentDisabled() { static const StringId id("ui_spacehud", "component_disabled"); return id; }
        const StringId &componentLowPower() { static const StringId id("ui_spacehud", "component_lowpower"); return id; }
        const StringId &componentFullPower() { static const StringId id("ui_spacehud", "component_fullpower"); return id; }
        const StringId &componentActive() { static const StringId id("ui_spacehud", "component_active"); return id; }
        const StringId &componentInactive() { static const StringId id("ui_spacehud", "component_inactive"); return id; }
        const StringId &componentDemolished() { static const StringId id("ui_spacehud", "component_demolished"); return id; }
        const StringId &componentRepaired() { static const StringId id("ui_spacehud", "component_repaired"); return id; }

        // UIText::Clear: the empty text, through the local text when the text is pre-localized
        void clearText(UIText &text)
        {
            if ((text.GetFlags() & UIText::F_PreLocalized) != 0)
                text.SetLocalText(UIString());
            else
                text.SetText(UIString());
        }

        // UIPage::GetCodeDataObject for a page that is not a mediator's: the CodeData property names the path of the object, else a child of that name is taken
        UIBaseObject *findCodeDataObject(UIPage &page, UITypeID id, const char *name)
        {
            const UIBaseObject *const data = page.GetCodeData();
            if (!data || !name)
                return nullptr;
            UINarrowString path;
            if (data->GetPropertyNarrow(UILowerString(name), path))
            {
                UIBaseObject *const object = page.GetObjectFromPath(path.c_str());
                if (!object || !object->IsA(id))
                    return nullptr;
                return object;
            }
            return page.GetChild(name);
        }
    }

    // ---- ComponentInfo -------------------------------------------------------------------------------------------------------------------------------------------------
    void ComponentInfo::refresh()
    {
        m_damage = FLT_MAX;                                                // 0x7f7fffff
        m_flags = 0;
        m_refreshInfo = true;
    }

    // ---- FlyOutTab -----------------------------------------------------------------------------------------------------------------------------------------------------
    FlyOutTab::FlyOutTab(int chassisSlot, UIPage *parent, UIPage *popup, float lifespan, float disable)
    : m_flyout(popup),
      m_text(nullptr),
      m_percent(nullptr),
      m_component(nullptr),
      m_lifespan(lifespan),
      m_time(0.0f),
      m_disable(disable),
      m_chassisSlot(chassisSlot)
    {
        parent->AddChild(m_flyout);                                        // vtable +0x40
        parent->Link();                                                    // vtable +0x68
        m_flyout->SetEnabled(false);
        m_flyout->SetEnabled(true);
        m_flyout->SetVisible(true);                                        // vtable +0xb4

        m_text = static_cast<UIText *>(findCodeDataObject(*m_flyout, TUIText, "text"));
        m_percent = static_cast<UIText *>(findCodeDataObject(*m_flyout, TUIText, "percent"));
        m_component = static_cast<UIText *>(findCodeDataObject(*m_flyout, TUIText, "component"));

        if (m_text)
            clearText(*m_text);
        if (m_percent)
            clearText(*m_percent);
        if (m_component)
            clearText(*m_component);

        s_buttonVisibleSet.insert(getFlyoutButton(m_chassisSlot));        // the multiset
    }

    FlyOutTab::~FlyOutTab()
    {
        s_buttonVisibleSet.erase(getFlyoutButton(m_chassisSlot));          // erases every entry of the button
        m_flyout->RemoveFromParent();                                      // vtable +0x58
        m_flyout = nullptr;
        m_text = nullptr;
        m_percent = nullptr;
        m_disable = 0.0f;
    }

    void FlyOutTab::setPercent(const Unicode::String &componentName, const Unicode::String &slotName, float percent)
    {
        if (!m_text || !m_percent || !m_component)
            return;
        const X87::Rounder r;
        const int percent100 = UIFtol(r(static_cast<double>(percent) * kHundred));      // fld [ebp+0x10]; fmul; __ftol
        char buffer[32];
        _snprintf(buffer, sizeof(buffer) - 1, "%d%%", percent100);
        buffer[sizeof(buffer) - 1] = '\0';
        m_percent->SetText(Unicode::narrowToWide(std::string(buffer)));
        m_text->SetText(componentName);
        m_component->SetText(slotName);
        m_flyout->Pack();                                                  // vtable +0xec
    }

    void FlyOutTab::setText(const Unicode::String &componentName, const Unicode::String &slotName, const Unicode::String &damageType, const UIString &indexString)
    {
        if (!m_text || !m_percent || !m_component)
            return;
        m_percent->SetText(damageType);
        m_text->SetText(componentName);
        m_component->SetText((slotName + s_spaceString) + indexString);   // slot name, a space, the index
        m_flyout->Pack();
    }

    void FlyOutTab::setTextOnly(const Unicode::String &text)
    {
        if (!m_text || !m_percent || !m_component)
            return;
        m_text->SetText(text);
        clearText(*m_percent);
        clearText(*m_component);
        m_flyout->Pack();
    }

    bool FlyOutTab::update(float timeDeltaSeconds)
    {
        const X87::Rounder r;
        if (m_flyout->IsEnabled())
        {
            const double remaining = r(static_cast<double>(m_lifespan) - m_time);
            if (remaining <= static_cast<double>(m_disable))               // `(a < b) != (a == b)`: a <= b
                m_flyout->SetEnabled(false);                               // the disable effector plays shortly before the tab ends
        }
        m_time = static_cast<float>(r(static_cast<double>(timeDeltaSeconds) + m_time));
        return m_lifespan <= m_time;
    }

    // ---- the free functions --------------------------------------------------------------------------------------------------------------------------------------------
    bool hasValidFlyOutPage(int componentIndex)
    {
        return s_registeredFlyOutPages.find(componentIndex) != s_registeredFlyOutPages.end();
    }

    UIButton *getFlyoutButton(int componentIndex)
    {
        const FlyOutRegisteredTabs::const_iterator i = s_registeredFlyOutPages.find(componentIndex);
        return i != s_registeredFlyOutPages.end() ? i->second : nullptr;
    }

    void addTypeIndex(UIButton *button, int type, int index)
    {
        if (!button)
            return;
        char indexProperty[32];
        std::sprintf(indexProperty, "TypeIndex%d", type);
        char value[32];
        _itoa(index, value, 10);
        button->SetProperty(UILowerString(indexProperty), Unicode::narrowToWide(std::string(value)));
    }

    bool getTypeIndex(const UIButton *button, int type, UIString &indexString)
    {
        if (!button)
            return false;
        char indexProperty[32];
        std::sprintf(indexProperty, "TypeIndex%d", type);
        return button->GetProperty(UILowerString(indexProperty), indexString);
    }

    FlyOutTab *createTab(int slotIndex, UIPage *parentPage, bool useSound)
    {
        if (!parentPage)
            return nullptr;

        FlyOutTab *flyout = nullptr;
        const FlyOutTabList::const_iterator existing = s_flyOutTabs.find(slotIndex);
        if (existing != s_flyOutTabs.end())
        {
            flyout = existing->second;
        }
        else
        {
            UIPage *const flyOutPage = s_popOutPageSample ? dynamic_cast<UIPage *>(s_popOutPageSample->DuplicateObject()) : nullptr;       // vtable +0x6c
            if (!flyOutPage)
                return nullptr;
            if (!useSound && flyOutPage)
            {
                // the sound effector of the page is replaced by its "_group" variant
                UIString effector;
                flyOutPage->GetProperty(UIWidget::PropertyName::OnShowEffector, effector);
                flyOutPage->SetProperty(UIWidget::PropertyName::OnShowEffector, effector + s_noSoundModifier);
            }

            flyout = new FlyOutTab(slotIndex, parentPage, flyOutPage, SwgCuiSpaceFlyOutPage::DefaultTabLifespan, SwgCuiSpaceFlyOutPage::DisablePageDuration);       // 0x20 bytes
            if (UIButton *const targetButton = getFlyoutButton(slotIndex))
                flyOutPage->SetLocation(targetButton->GetLocation(), false);

            s_flyOutTabs[slotIndex] = flyout;
        }
        flyout->resetLifespan();
        return flyout;
    }

    void updateTabs(float timeDelta)
    {
        for (FlyOutTabList::iterator i = s_flyOutTabs.begin(); i != s_flyOutTabs.end();)
        {
            FlyOutTab *const flyout = i->second;
            if (flyout && flyout->update(timeDelta))
            {
                s_flyOutTabs.erase(i++);
                delete flyout;
            }
            else
                ++i;
        }
    }

    void deleteTabs()
    {
        for (FlyOutTabList::iterator i = s_flyOutTabs.begin(); i != s_flyOutTabs.end();)
        {
            FlyOutTab *const flyout = i->second;
            if (flyout)
            {
                s_flyOutTabs.erase(i++);
                delete flyout;
            }
            else
                ++i;
        }
    }

    void deleteTab(FlyOutTab *tab)
    {
        if (!tab)
            return;
        const FlyOutTabList::iterator i = s_flyOutTabs.find(tab->getChassisSlot());
        if (i != s_flyOutTabs.end() && i->second == tab)
        {
            s_flyOutTabs.erase(i);
            delete tab;
        }
    }

    void deleteTab(int chassisSlot)
    {
        const FlyOutTabList::iterator i = s_flyOutTabs.find(chassisSlot);
        if (i != s_flyOutTabs.end() && i->second)
        {
            FlyOutTab *const flyout = i->second;
            s_flyOutTabs.erase(i);
            delete flyout;
        }
    }

    void resetComponentInfo()
    {
        for (int slot = 0; slot < SlotCount; ++slot)
            s_componentInfo[slot].m_isInitialized = false;
    }

    // StringId("ship_slot_n", the name of the component type the chassis slot takes).localize.  Nothing in the image
    // calls it; the slot 0x70 and anything else out of range reach the static empty name of getNameFromType.
    Unicode::String getChassisSlotLongName(int chassisSlot)
    {
        const int type = ShipChassisSlotType::getComponentTypeForSlot(static_cast<ShipChassisSlotType::Type>(chassisSlot));
        return StringId("ship_slot_n", ShipComponentType::getNameFromType(static_cast<ShipComponentType::Type>(type))).localize();
    }

    void updatePlayerShip()
    {
        ShipObject *const playerShip = SpaceRadarServices::getPlayerContainingShip();
        if (s_playerShip.getObject() != static_cast<Object *>(playerShip))
        {
            s_playerShip = playerShip ? playerShip->getNetworkId() : NetworkId::cms_invalid;
            resetComponentInfo();
            deleteTabs();
        }
    }

    bool isDesiredComponentFlag(int componentFlag)
    {
        return (componentFlag & (ShipComponentFlags::F_disabled | ShipComponentFlags::F_lowPower | ShipComponentFlags::F_active | ShipComponentFlags::F_demolished)) != 0;
    }

    void triggerDamageInformation(UIPage *parentPage, bool forceUpdateAll)
    {
        if (!parentPage)
            return;

        updatePlayerShip();

        Object *const object = s_playerShip.getObject();
        ClientObject *const clientObject = object ? object->asClientObject() : nullptr;              // vtable +0x40
        const ShipObject *const ship = clientObject ? clientObject->asShipObject() : nullptr;        // vtable +0x74
        if (!ship)
            return;
        const ShipChassis *const chassis = ShipChassis::findShipChassisByCrc(ship->getChassisType());
        if (!chassis || !ship->isInitialized())                            // vtable +4
            return;

        const X87::Rounder r;
        for (int slot = 0; slot < SlotCount; ++slot)
        {
            UIButton *const button = getFlyoutButton(slot);
            ComponentInfo &info = s_componentInfo[slot];

            // a slot flagged for a refresh loses its tab first
            if (info.m_isInitialized && info.m_refreshInfo)
                deleteTab(slot);

            if (s_buttonVisibleSet.find(button) != s_buttonVisibleSet.end() || !hasValidFlyOutPage(slot) || !ship->isSlotInstalled(slot))
                continue;

            const float hpMax = ship->getComponentHitpointsMaximum(slot);
            const float hpCurrent = ship->getComponentHitpointsCurrent(slot);
            const float hpPercent = hpMax > FLT_MIN ? static_cast<float>(r(static_cast<double>(hpCurrent) / hpMax)) : 1.0f;
            const int componentFlags = ship->getComponentFlags(slot);

            if (!info.m_isInitialized)
            {
                info.m_damage = hpPercent;
                info.m_flags = componentFlags;
                info.m_refreshInfo = false;
                info.m_isInitialized = true;
                continue;
            }
            if (!info.m_refreshInfo && !forceUpdateAll)
                continue;

            const Unicode::String componentName = ship->getComponentName(slot);
            const ShipChassisSlot *const chassisSlot = chassis->getSlot(static_cast<ShipChassisSlotType::Type>(slot));
            const Unicode::String slotName = chassisSlot ? chassisSlot->getLocalizedSlotName() : Unicode::String();
            UIString indexString;
            getTypeIndex(button, slot, indexString);

            // damage: an update is due when the fraction moved by more than the threshold (repairs have to move further)
            // fld hp; fcomp old; test ah, 5; jp: 0.001 only when the fraction went down (an unordered compare takes 0.1)
            const float threshold = hpPercent < info.m_damage ? kDamageDiffThreshold : kRepairDiffThreshold;
            const double low = r(static_cast<double>(hpPercent) - threshold);
            const double high = r(static_cast<double>(hpPercent) + threshold);
            const bool damageUpdateRequired = !(low <= static_cast<double>(info.m_damage) && static_cast<double>(info.m_damage) <= high);

            FlyOutTab *tab = nullptr;
            bool componentUpdateRequired = false;
            if (info.m_flags == componentFlags || !isDesiredComponentFlag(componentFlags))
            {
                if (damageUpdateRequired && (tab = createTab(slot, parentPage, true)) != nullptr)
                {
                    info.m_damage = hpPercent;
                    tab->setPercent(componentName, slotName, hpPercent);
                    info.m_refreshInfo = damageUpdateRequired && componentUpdateRequired;
                }
                continue;
            }

            componentUpdateRequired = true;
            if ((info.m_flags & ShipComponentFlags::F_disabled) != 0)
            {
                info.m_flags = (componentFlags & ShipComponentFlags::F_disabled) ? (info.m_flags | ShipComponentFlags::F_disabled) : (info.m_flags & ~ShipComponentFlags::F_disabled);
                const bool value = (info.m_flags & ShipComponentFlags::F_disabled) != 0;
                if ((tab = createTab(slot, parentPage, true)) != nullptr)
                    tab->setText(componentName, slotName, (value ? componentDisabled() : componentEnabled()).localize(), indexString);
            }
            else if ((info.m_flags & ShipComponentFlags::F_demolished) != 0)
            {
                info.m_flags = (componentFlags & ShipComponentFlags::F_demolished) ? (info.m_flags | ShipComponentFlags::F_demolished) : (info.m_flags & ~ShipComponentFlags::F_demolished);
                const bool value = (info.m_flags & ShipComponentFlags::F_demolished) != 0;
                if ((tab = createTab(slot, parentPage, true)) != nullptr)
                    tab->setText(componentName, slotName, (value ? componentDemolished() : componentRepaired()).localize(), indexString);
            }
            else if ((info.m_flags & ShipComponentFlags::F_active) != 0)
            {
                if ((tab = createTab(slot, parentPage, true)) != nullptr)
                {
                    info.m_flags = (componentFlags & ShipComponentFlags::F_active) ? (info.m_flags | ShipComponentFlags::F_active) : (info.m_flags & ~ShipComponentFlags::F_active);
                    const bool value = (info.m_flags & ShipComponentFlags::F_active) != 0;
                    tab->setText(componentName, slotName, (value ? componentActive() : componentInactive()).localize(), indexString);
                }
            }
            else if ((info.m_flags & ShipComponentFlags::F_lowPower) != 0)
            {
                info.m_flags = (componentFlags & ShipComponentFlags::F_lowPower) ? (info.m_flags | ShipComponentFlags::F_lowPower) : (info.m_flags & ~ShipComponentFlags::F_lowPower);
                const bool value = (info.m_flags & ShipComponentFlags::F_lowPower) != 0;
                if ((tab = createTab(slot, parentPage, true)) != nullptr)
                    tab->setText(componentName, slotName, (value ? componentLowPower() : componentFullPower()).localize(), indexString);
            }
            info.m_flags = componentFlags;
            if (tab)
                info.m_refreshInfo = damageUpdateRequired && componentUpdateRequired;
        }
    }

    // ---- test access ---------------------------------------------------------------------------------------------------------------------------------------------------
    size_t getTabCount() { return s_flyOutTabs.size(); }
    FlyOutTab *findTab(int chassisSlot)
    {
        const FlyOutTabList::const_iterator i = s_flyOutTabs.find(chassisSlot);
        return i != s_flyOutTabs.end() ? i->second : nullptr;
    }
    ComponentInfo &getComponentInfo(int chassisSlot) { return s_componentInfo[chassisSlot]; }
    size_t getVisibleButtonCount() { return s_buttonVisibleSet.size(); }
    size_t getRegisteredPageCount() { return s_registeredFlyOutPages.size(); }
    UIPage *getPopOutPageSample() { return s_popOutPageSample; }
    int getSelectedWeaponGroup() { return s_selectedWeaponGroup; }
    void setSelectedWeaponGroup(int group) { s_selectedWeaponGroup = group; }
    float getSelectedWeaponGroupTime() { return s_selectedWeaponGroupTimer; }
    float getUpdateTime() { return s_updateTime; }

    void clearStaticStateForTest()
    {
        deleteTabs();
        s_buttonVisibleSet.clear();
        s_registeredFlyOutPages.clear();
        for (int slot = 0; slot < SlotCount; ++slot)
            s_componentInfo[slot] = ComponentInfo();
        s_playerShip = NetworkId::cms_invalid;
        s_popOutPageSample = nullptr;
        s_selectedWeaponGroup = -1;
        s_selectedWeaponGroupTimer = 0.0f;
        s_updateExpire = 0.0f;
        s_updateTime = 0.0f;
    }
}

using namespace SwgCuiSpaceFlyOutPageNamespace;

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiSpaceFlyOutPage::SwgCuiSpaceFlyOutPage(UIPage &page)
: CuiMediator(MediatorName, page),
  UIEventCallback(),
  MessageDispatch::Receiver(),
  m_callback(new MessageDispatch::Callback)                                        // 0x10 bytes
{
    getPage().SetVisible(true);                                                    // vtable +0xb4

    // an authoring fix up: a page without a minimum size keeps the size it has
    if (getPage().GetMinimumSize() == UISize::zero)
    {
        getPage().SetMinimumSize(getPage().GetSize());
        getPage().SetMaximumSize(getPage().GetSize());
    }

    getCodeDataObject(TUIPage, s_popOutPageSample, "popOut", false);
    s_popOutPageSample->SetVisible(false);

    UIButton *button = nullptr;
    getCodeDataObject(TUIButton, button, "buttonArmor", false);
    registerMediatorObject(*button, true);
    s_registeredFlyOutPages[4] = button;                                           // SCST_armor_0
    addTypeIndex(button, 4, 1);
    s_registeredFlyOutPages[5] = button;                                           // SCST_armor_1
    addTypeIndex(button, 5, 2);

    getCodeDataObject(TUIButton, button, "buttonCapacitor", false);
    registerMediatorObject(*button, true);
    s_registeredFlyOutPages[6] = button;                                           // SCST_capacitor

    getCodeDataObject(TUIButton, button, "buttonEngine", false);
    registerMediatorObject(*button, true);
    s_registeredFlyOutPages[1] = button;                                           // SCST_engine

    getCodeDataObject(TUIButton, button, "buttonWeapon", false);
    registerMediatorObject(*button, true);
    for (int weapon = 12; weapon < SlotCount; ++weapon)                            // SCST_weapon_first .. SCST_weapon_last
    {
        s_registeredFlyOutPages[weapon] = button;
        addTypeIndex(button, weapon, weapon - 11);
    }

    getCodeDataObject(TUIButton, button, "buttonShield", false);
    registerMediatorObject(*button, true);
    s_registeredFlyOutPages[2] = button;                                           // SCST_shield_0
    addTypeIndex(button, 2, 1);
    s_registeredFlyOutPages[3] = button;                                           // SCST_shield_1
    addTypeIndex(button, 3, 2);

    getCodeDataObject(TUIButton, button, "buttonReactor", false);
    registerMediatorObject(*button, true);
    s_registeredFlyOutPages[0] = button;                                           // SCST_reactor

    s_updateExpire = UpdateDuration;                                               // 0x3eaaaaab
    resetComponentInfo();

    connectToMessage("Game::SCENE_CHANGED");
}

SwgCuiSpaceFlyOutPage *SwgCuiSpaceFlyOutPage::createForHud(UIPage &flyOutPage)
{
    flyOutPage.SetEnabled(false);
    flyOutPage.SetEnabled(true);
    SwgCuiSpaceFlyOutPage *const page = new SwgCuiSpaceFlyOutPage(flyOutPage);     // 0x98 bytes
    page->setStickyVisible(true);
    page->fetch();
    page->activate();
    return page;
}

SwgCuiSpaceFlyOutPage::~SwgCuiSpaceFlyOutPage()
{
    deleteTabs();
    s_playerShip = NetworkId::cms_invalid;
    disconnectFromMessage("Game::SCENE_CHANGED");
    delete m_callback;                                                             // vtable +0 (deleting)
    m_callback = nullptr;
}

void SwgCuiSpaceFlyOutPage::performActivate()
{
    CuiMediator::performActivate();
    m_callback->connect(*this, &SwgCuiSpaceFlyOutPage::onShipDamaged, static_cast<CuiDamageManager::Messages::ShipDamage *>(nullptr));
    m_callback->connect(*this, &SwgCuiSpaceFlyOutPage::onWeaponGroupChanged, static_cast<ShipWeaponGroupManager::Messages::WeaponGroupChanged *>(nullptr));
    setIsUpdating(true);
}

void SwgCuiSpaceFlyOutPage::performDeactivate()
{
    CuiMediator::performDeactivate();
    m_callback->disconnect(*this, &SwgCuiSpaceFlyOutPage::onWeaponGroupChanged, static_cast<ShipWeaponGroupManager::Messages::WeaponGroupChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiSpaceFlyOutPage::onShipDamaged, static_cast<CuiDamageManager::Messages::ShipDamage *>(nullptr));
    s_playerShip = NetworkId::cms_invalid;
    setIsUpdating(false);
}

void SwgCuiSpaceFlyOutPage::onShipDamaged(const ShipDamageMessage &)
{
    triggerDamageInformation(&getPage(), true);
}

void SwgCuiSpaceFlyOutPage::onWeaponGroupChanged(const std::pair<ShipWeaponGroupManager::GroupType, int> &weaponGroup)
{
    s_selectedWeaponGroup = weaponGroup.second;
    s_selectedWeaponGroupTimer = 0.0f;
}

void SwgCuiSpaceFlyOutPage::update(float deltaTimeSecs)
{
    const X87::Rounder r;
    CuiMediator::update(deltaTimeSecs);

    // the components are looked at three times a second (never after a long frame)
    if (deltaTimeSecs < 0.33333334f)
    {
        s_updateTime = static_cast<float>(r(static_cast<double>(s_updateTime) + deltaTimeSecs));
        if (s_updateExpire <= s_updateTime)
        {
            s_updateTime = 0.0f;
            triggerDamageInformation(&getPage(), true);
        }
    }

    updateTabs(deltaTimeSecs);

    // the weapon group announced after the player stops cycling through them
    s_selectedWeaponGroupTimer = static_cast<float>(r(static_cast<double>(s_selectedWeaponGroupTimer) + deltaTimeSecs));
    if (WeaponGroupTimeout <= s_selectedWeaponGroupTimer)
    {
        s_selectedWeaponGroupTimer = 0.0f;
        if (s_selectedWeaponGroup != -1)
        {
            deleteTab(12);                                                         // SCST_weapon_first
            if (FlyOutTab *const tab = createTab(12, &getPage(), false))
            {
                ProsePackage prose(false);
                prose.stringId = selectedGroupProse();
                prose.digitInteger = s_selectedWeaponGroup + 1;
                Unicode::String text;
                ProsePackageManagerClient::appendTranslation(prose, text);
                tab->setTextOnly(text);
            }
            s_selectedWeaponGroup = -1;
        }
    }
}

void SwgCuiSpaceFlyOutPage::OnButtonPressed(UIWidget *context)
{
    if (!context)
        return;
    bool found = false;
    for (FlyOutRegisteredTabs::const_iterator i = s_registeredFlyOutPages.begin(); i != s_registeredFlyOutPages.end(); ++i)
    {
        if (i->second == context)
        {
            s_componentInfo[i->first].refresh();                                   // damage FLT_MAX, flags 0, refresh
            found = true;
        }
    }
    if (found)
        triggerDamageInformation(&getPage(), false);
}

void SwgCuiSpaceFlyOutPage::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
{
    if (message.isType("Game::SCENE_CHANGED"))
        resetComponentInfo();
}
