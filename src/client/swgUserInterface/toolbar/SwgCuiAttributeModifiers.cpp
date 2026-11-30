// SwgCuiAttributeModifiers.cpp -- see SwgCuiAttributeModifiers.h.
#include "SwgCuiAttributeModifiers.h"

#include "CuiIconManager.h"
#include "CuiMediatorHost.h"
#include "StringId.h"
#include "SwgCuiToolbarHost.h"
#include "Transceiver.h"
#include "UIImage.h"
#include "UIImageStyle.h"
#include "UIString.h"
#include "UIUtils.h"
#include "UIWidget.h"
#include "UIPage.h"
#include "UIVolumePage.h"
#include "Callback.h"

#include <cstdio>

// the preference change receiver (vtable: performCallback forwards to the owner when it still exists)
class SwgCuiAttributeModifiers::ShowModifiersWindowCallbackReceiver : public CallbackReceiver
{
public:
    explicit ShowModifiersWindowCallbackReceiver(SwgCuiAttributeModifiers &owner) : m_owner(&owner) {}
    virtual void performCallback()
    {
        if (m_owner)
            m_owner->onShowModifiersWindowChanged();
    }
    void clearOwner() { m_owner = nullptr; }
    virtual ~ShowModifiersWindowCallbackReceiver() {}

private:
    SwgCuiAttributeModifiers *m_owner;                                           // +4
};

namespace
{
    const char *const cs_settingEverBeenOpened = "everBeenOpened";

    UIString wide(const char *s) { return UIUnicode::narrowToWide(s); }

    const UIString &colorOn()                                                    // "\#pcontrast1 "
    {
        static const UIString s = wide("\\#pcontrast1 ");
        return s;
    }
    const UIString &colorOff()
    {
        static const UIString s = wide("\\#.");
        return s;
    }

    // the label StringIds are localized once and cached for the life of the process (function-local statics)
    const UIString &labelName()
    {
        static const UIString s = StringId("ui_attrib_mod", "name").localize();
        return s;
    }
    const UIString &labelDescription()
    {
        static const UIString s = StringId("ui_attrib_mod", "description").localize();
        return s;
    }
    const UIString &labelTimeLeft()
    {
        static const UIString s = StringId("ui_attrib_mod", "timeleft").localize();
        return s;
    }

    UIString number(int v)                                                        // sprintf("%d")
    {
        char buffer[0x80];
        std::snprintf(buffer, sizeof(buffer), "%d", v);
        return wide(buffer);
    }

    void appendUnit(UIString &out, const char *token)
    {
        out += static_cast<UIChar>(' ');
        out += StringId("ui", token).localize();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiAttributeModifiers::SwgCuiAttributeModifiers(UIPage &page)
: CuiMediator("SwgCuiAttributeModifiers", page),
  m_volumePage(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_iconModifiers(),
  m_sampleIcon(nullptr),
  m_everBeenOpened(false),
  m_preferencesReceiver(new ShowModifiersWindowCallbackReceiver(*this))
{
    getCodeDataObject(TUIVolumePage, m_volumePage, "VolumePage", false);
    m_volumePage->Clear();                                                       // vtable +0xf0
    getCodeDataObject(TUIImage, m_sampleIcon, "sampleicon", false);
    m_sampleIcon->SetVisible(false);                                             // vtable +0xb4
    setSettingsAutoSizeLocation(true, true);
    setIsUpdating(true);
    setState(MS_closeable);
    setState(MS_closeDeactivates);

    // the three listeners (OwnedTransceivers, global listeners)
    m_callback->connect(*this, &SwgCuiAttributeModifiers::onModifierAdded, static_cast<CuiModifierManager::Messages::ModifierAdded *>(nullptr));
    m_callback->connect(*this, &SwgCuiAttributeModifiers::onModifierRemoved, static_cast<CuiModifierManager::Messages::ModifierRemoved *>(nullptr));
    m_callback->connect(*this, &SwgCuiAttributeModifiers::onAllModifiersRemoved, static_cast<CuiModifierManager::Messages::AllModifiersRemoved *>(nullptr));

    if (Callback *const prefs = SwgCuiToolbarHost::services().getPreferencesCallback ? SwgCuiToolbarHost::services().getPreferencesCallback() : nullptr)
        prefs->attachReceiver(*m_preferencesReceiver);
    else
        SwgCuiToolbarHost::reportUnimplemented("SwgCuiAttributeModifiers: CuiPreferences callback (hook not installed)");
}

SwgCuiAttributeModifiers::~SwgCuiAttributeModifiers()
{
    if (Callback *const prefs = SwgCuiToolbarHost::services().getPreferencesCallback ? SwgCuiToolbarHost::services().getPreferencesCallback() : nullptr)
        prefs->detachReceiver(*m_preferencesReceiver);
    m_preferencesReceiver->clearOwner();
    delete m_preferencesReceiver;
    m_preferencesReceiver = nullptr;
    delete m_callback;                                                            // removes the three listeners
    m_callback = nullptr;
    m_volumePage = nullptr;
    m_sampleIcon = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
bool SwgCuiAttributeModifiers::close()
{
    if (SwgCuiToolbarHost::services().setShowModifiersWindow)
        SwgCuiToolbarHost::services().setShowModifiersWindow(false);
    else
        SwgCuiToolbarHost::reportUnimplemented("CuiPreferences::setShowModifiersWindow (hook not installed)");
    return CuiMediator::close();
}

void SwgCuiAttributeModifiers::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    const UIPage::UIObjectList &children = m_volumePage->GetChildrenRef();
    for (UIPage::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
        if (UIImage *const image = dynamic_cast<UIImage *>(*i))
            updateTooltip(*image);
}

void SwgCuiAttributeModifiers::saveSettings() const
{
    CuiMediator::saveSettings();
    if (CuiMediatorHost::services().settingsSaveBoolean)
        CuiMediatorHost::services().settingsSaveBoolean(getMediatorDebugName(), cs_settingEverBeenOpened, m_everBeenOpened);
}

void SwgCuiAttributeModifiers::loadSettings()
{
    CuiMediator::loadSettings();
    bool value = m_everBeenOpened;
    if (CuiMediatorHost::services().settingsLoadBoolean)
        CuiMediatorHost::services().settingsLoadBoolean(getMediatorDebugName(), cs_settingEverBeenOpened, value);
    m_everBeenOpened = value;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// an icon for every modifier that is active and has none yet; the window opens itself the first time any modifier arrives
void SwgCuiAttributeModifiers::onModifierAdded(const CuiModifierManager::ModId &modId)
{
    if (!CuiModifierManager::isInstalled())                                       // returns null before the install
        return;
    if (CuiModifierManager::isActive(modId) && m_iconModifiers.find(modId) == m_iconModifiers.end())
    {
        addIcon(modId);
        m_iconModifiers.insert(modId);
    }
    if (!m_everBeenOpened)
    {
        activate(nullptr);
        m_everBeenOpened = true;
        if (SwgCuiToolbarHost::services().setShowModifiersWindow)
            SwgCuiToolbarHost::services().setShowModifiersWindow(true);
        else
            SwgCuiToolbarHost::reportUnimplemented("CuiPreferences::setShowModifiersWindow (hook not installed)");
    }
}

// removing a modifier removes every icon below it in the modifier tree
void SwgCuiAttributeModifiers::onModifierRemoved(const CuiModifierManager::ModId &modId)
{
    CuiModifierManager::ModIdList list;
    if (!CuiModifierManager::getModifierList(modId, list))
        return;
    for (size_t i = 0; i < list.size(); ++i)
    {
        std::set<CuiModifierManager::ModId>::iterator found = m_iconModifiers.find(list[i]);
        if (found != m_iconModifiers.end())
        {
            removeIcon(list[i]);
            m_iconModifiers.erase(found);
        }
    }
}

void SwgCuiAttributeModifiers::onAllModifiersRemoved(bool)
{
    m_volumePage->Clear();
    m_iconModifiers.clear();
}

void SwgCuiAttributeModifiers::onShowModifiersWindowChanged()
{
    const bool show = SwgCuiToolbarHost::services().getShowModifiersWindow ? SwgCuiToolbarHost::services().getShowModifiersWindow() : false;
    if (show)
        activate(nullptr);
    else
        deactivate();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAttributeModifiers::addIcon(CuiModifierManager::ModId modId)
{
    const CuiModifierManager::ModifierInfo *const info = CuiModifierManager::getModifierInfo(modId);
    if (!info)
        return;
    UIImage *const icon = dynamic_cast<UIImage *>(m_sampleIcon->DuplicateObject());      // vtable +0x6c, RTTI cast to UIImage
    if (!icon)
        return;
    icon->SetName(info->m_internalName);

    UIImageStyle *style = static_cast<UIImageStyle *>(m_volumePage->GetObjectFromPath(info->m_iconStyle.c_str(), TUIImageStyle));
    if (!style)
        style = CuiIconManager::getFallback();
    if (style)
        icon->SetStyle(style);

    m_volumePage->AddChild(icon);                                                 // vtable +0x40
    icon->Link();                                                                 // vtable +0x68
    icon->SetVisible(true);                                                       // vtable +0xb4
    icon->SetEnabled(false);
    icon->SetEnabled(true);
    updateTooltip(*icon);
    if (style)
    {
        UIColor color;
        if (style->GetPropertyColor(UIWidget::PropertyName::Color, color))
            icon->SetColor(color, false);
    }
}

void SwgCuiAttributeModifiers::removeIcon(CuiModifierManager::ModId modId)
{
    const CuiModifierManager::ModifierInfo *const info = CuiModifierManager::getModifierInfo(modId);
    if (!info)
        return;
    if (UIBaseObject *const child = m_volumePage->GetChild(info->m_internalName.c_str()))     // vtable +0x4c
        m_volumePage->RemoveChild(child);                                         // vtable +0x44
}

// The text is "<label colour>Name<off> <modifier name>\n<on>Description<off> <modifier description>[\n<on>Time Left<off> <duration>]".
void SwgCuiAttributeModifiers::updateTooltip(UIImage &icon)
{
    const CuiModifierManager::ModId modId = CuiModifierManager::getModId(icon.GetName());       // the icon is named after the modifier
    const CuiModifierManager::ModifierInfo *const info = CuiModifierManager::getModifierInfo(modId);
    if (!info)
        return;

    UIString text;
    text += colorOn();
    text += labelName();
    text += colorOff();
    text += info->m_name.localize();
    text += static_cast<UIChar>('\n');
    text += colorOn();
    text += labelDescription();
    text += colorOff();
    text += info->m_description.localize();

    const float timeLeft = CuiModifierManager::getRemainingDuration(modId);
    if (timeLeft >= 0.0f)
    {
        text += static_cast<UIChar>('\n');
        text += colorOn();
        text += labelTimeLeft();
        text += colorOff();
        UIString duration;
        formatDuration(duration, UIFtol(timeLeft));                               // truncated (__ftol)
        text += duration;
    }
    icon.SetLocalTooltip(text);
}

void SwgCuiAttributeModifiers::formatDuration(Unicode::String &out, int seconds)
{
    const int days = seconds / 86400;                                             // 0x15180
    const int hours = (seconds % 86400) / 3600;                                   // 0xe10
    const int rest = (seconds % 86400) % 3600;
    const int minutes = rest / 60;
    const int secs = rest % 60;
    const UIString comma = wide(", ");

    bool toMinutes = false;
    if (days != 0)
    {
        out += number(days);
        appendUnit(out, "token_days");
        if (hours != 0)
            out += comma;
        else
            toMinutes = true;
    }
    if (!toMinutes)
    {
        if (hours != 0)
        {
            out += number(hours);
            appendUnit(out, "token_hours");
            if (minutes != 0)
                out += comma;
            else
            {
                // straight to the seconds
                if (secs != 0)
                {
                    out += number(secs);
                    appendUnit(out, "token_seconds_abbrev");
                }
                return;
            }
        }
    }
    if (minutes != 0)
    {
        out += number(minutes);
        appendUnit(out, "token_minutes_abbrev");
        if (secs == 0)
            return;
        out += comma;
    }
    if (secs != 0)
    {
        out += number(secs);
        appendUnit(out, "token_seconds_abbrev");
    }
}
