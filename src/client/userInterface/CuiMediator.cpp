// CuiMediator.cpp -- see CuiMediator.h.
#include "CuiMediator.h"

#include "CachedNetworkId.h"
#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "DebugFlags.h"
#include "Fatal.h"
#include "FrameStutter.h"
#include "NetworkId.h"
#include "Object.h"
#include "UIBaseObject.h"
#include "UILowerString.h"
#include "UIPage.h"
#include "UIUnknown.h"
#include "UIWidget.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <typeinfo>

namespace
{
    typedef std::vector<CuiMediator *> MediatorVector;
    MediatorVector s_mediators;
    MediatorVector s_mediatorsToAdd;
    MediatorVector s_mediatorsToAddNext;

    bool s_debugMediatorCollection = false;    // debug flag ClientUserInterface/mediatorCollection
    bool s_debugFlagRegistered = false;        // the first constructed mediator registers the flag

    const char *const popupHelpEnabledName = "popupHelpEnabled";    // the string global

    CuiMediatorHost::Services &hostServices() { return CuiMediatorHost::services(); }
}

const char *const CuiMediator::ButtonPaths::Close = "ButtonClose";
const char *const CuiMediator::ButtonPaths::MaximizeRestore = "ButtonMaximize";
const char *const CuiMediator::ButtonPaths::Minimize = "ButtonMinimize";

int CuiMediator::ms_countPointer = 0;
int CuiMediator::ms_countKeyboard = 0;
int CuiMediator::ms_countToggle = 0;

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// MediatorEventCallback (vtable, 8 bytes: vptr + mediator).  Slots overridden: 11 OnButtonPressed, 12 OnCheckboxSet
// 13 OnCheckboxUnset, 31 deleting destructor.  Constructor.  (is the shared UIEventCallback destructor
// it also walks the registered widgets and removes this callback from them, see ~MediatorEventCallback.)
class CuiMediator::MediatorEventCallback : public UIEventCallback
{
public:
    explicit MediatorEventCallback(CuiMediator &mediator) : m_mediator(mediator) {}

    virtual void OnButtonPressed(UIWidget *context)
    {
        CuiMediator &m = m_mediator;
        if (context == m.m_buttonClose)
        {
            m.closeThroughWorkspace();
            return;
        }
        if (context == m.m_buttonMaximizeRestore)
        {
            if (m.m_containingWorkspace)
            {
                if (m.hasState(MS_maximized))
                    m.m_containingWorkspace->restore(m);
                else
                    m.m_containingWorkspace->maximize(m);
                return;
            }
            if (m.hasState(MS_maximizable))
                m.maximizeThroughWorkspace();
        }
        else if (context == m.m_buttonMinimize && m.m_containingWorkspace)
            m.m_containingWorkspace->iconify(m);
    }

    virtual void OnCheckboxSet(UIWidget *context)
    {
        if (context == m_mediator.m_checkboxPopupHelp)
            m_mediator.startPopupHelp();
    }

    virtual void OnCheckboxUnset(UIWidget *context)
    {
        if (context == m_mediator.m_checkboxPopupHelp)
            m_mediator.stopPopupHelp();
    }

private:
    CuiMediator &m_mediator;
};

// ---------------------------------------------------------------------------------------------------------------------------------------------------
CuiMediator::CuiMediator(const char *const mediatorDebugName, UIPage &newPage)
    : m_mediatorDebugName(mediatorDebugName),
      m_thePage(newPage),
      m_codeData(nullptr),
      m_previousMediator(nullptr),
      m_states(InitialStates),
      m_icon(nullptr),
      m_iconCallback(nullptr),
      m_lockedAspectRatio(new UIFloatPoint(0.0f, 0.0f)),
      m_restoreRect(new UIRect()),
      m_containingWorkspace(nullptr),
      m_buttonClose(nullptr),
      m_buttonMaximizeRestore(nullptr),
      m_buttonMinimize(nullptr),
      m_eventCallback(nullptr),
      m_refcount(0),
      m_startSize(0, 0),
      m_popupHelp(nullptr),
      m_popupHelpData(nullptr),
      m_checkboxPopupHelp(nullptr),
      m_popupHelpIndex(-1),
      m_lastRect(0, 0, 0, 0),
      m_objectCallbackVector(new ObjectCallbackVector),
      m_widgetToFocus(nullptr),
      m_associatedObjectId(new CachedNetworkId),
      m_maxRangeFromObject(-1.0f),
      m_lastObjectCheckTime(0.0f),
      m_showFocusedGlowRect(true)
{
    if (!s_debugFlagRegistered)
    {
        s_debugFlagRegistered = true;
        DebugFlags::registerFlag(s_debugMediatorCollection, "ClientUserInterface", "mediatorCollection");
    }

    m_thePage.Attach(nullptr);
    m_codeData = m_thePage.GetObjectFromPath("CodeData", TUIData);
    m_thePage.SetVisible(false);

    if (m_codeData)
    {
        // the close / maximize / minimize buttons and the popup help check box are optional
        getCodeDataObject(TUIButton, m_buttonClose, ButtonPaths::Close, true);
        getCodeDataObject(TUIButton, m_buttonMaximizeRestore, ButtonPaths::MaximizeRestore, true);
        getCodeDataObject(TUIButton, m_buttonMinimize, ButtonPaths::Minimize, true);
        getCodeDataObject(TUICheckbox, m_checkboxPopupHelp, "checkPopupHelp", true);

        static const UILowerString prop_stickyVisible("StickyVisible");
        static const UILowerString prop_focusGlow("FocusGlow");
        static const UILowerString prop_keyboardInputActive("KeyboardInputActive");

        getCodeDataObject(TUIWidget, m_widgetToFocus, "WidgetToFocus", true);
        if (m_widgetToFocus)
            m_widgetToFocus->Attach(nullptr);

        bool b = false;
        if (m_codeData->GetPropertyBoolean(prop_stickyVisible, b))
            setOrRemoveState(MS_stickyVisible, b);
        b = false;
        if (m_codeData->GetPropertyBoolean(prop_focusGlow, b))
            m_showFocusedGlowRect = b;

        // The original reads the start size from the StickyVisible property (the UILowerString "StartSize" is initialised but the call passes the
        // StickyVisible one: uses for both).  Kept as is.
        UIPoint startSize(0, 0);
        if (m_codeData->GetPropertyPoint(prop_stickyVisible, startSize))
        {
            setOrRemoveState(MS_hasStartSize, true);
            m_startSize = startSize;
        }

        UIBaseObject *popupHelpDataSource = nullptr;
        getCodeDataObject(TUIDataSource, popupHelpDataSource, "PopupHelp", true);
        if (popupHelpDataSource)
        {
            m_popupHelpData = new PopupHelpDataVector;
            UIBaseObject::UIObjectList entries;
            popupHelpDataSource->GetChildren(entries);
            for (UIBaseObject::UIObjectList::iterator it = entries.begin(); it != entries.end(); ++it)
            {
                (*it)->Attach(nullptr);
                m_popupHelpData->push_back(*it);
            }
        }

        b = false;
        if (m_codeData->GetPropertyBoolean(prop_keyboardInputActive, b) && b && !hasState(MS_getsKeyboardInput))
            setState(MS_getsKeyboardInput);
    }

    if (m_buttonClose)
        m_buttonClose->Attach(nullptr);
    if (m_buttonMaximizeRestore)
        m_buttonMaximizeRestore->Attach(nullptr);
    if (m_buttonMinimize)
        m_buttonMinimize->Attach(nullptr);
    if (m_checkboxPopupHelp)
    {
        if (hostServices().checkboxSetChecked)
            hostServices().checkboxSetChecked(*m_checkboxPopupHelp, false, false);
        else
            CuiMediatorHost::reportUnimplemented("CuiMediator: UICheckbox::SetChecked (checkboxSetChecked hook not installed)");
        m_checkboxPopupHelp->Attach(nullptr);
    }

    m_eventCallback = new MediatorEventCallback(*this);
    s_mediatorsToAddNext.push_back(this);

    if (hasState(MS_hasStartSize))
        m_thePage.SetSize(m_startSize);
}

CuiMediator::~CuiMediator()
{
    delete m_associatedObjectId;
    m_associatedObjectId = nullptr;

    if (m_widgetToFocus)
    {
        m_widgetToFocus->Detach(nullptr);
        m_widgetToFocus = nullptr;
    }

    // std::find over the list: the retail build does nothing with the result
    (void)std::find(s_mediators.begin(), s_mediators.end(), this);

    if (m_objectCallbackVector)
    {
        for (ObjectCallbackVector::iterator it = m_objectCallbackVector->begin(); it != m_objectCallbackVector->end(); ++it)
            it->first->Detach(nullptr);
        m_objectCallbackVector->clear();
        delete m_objectCallbackVector;
        m_objectCallbackVector = nullptr;
    }

    m_codeData = nullptr;
    setIcon(nullptr, nullptr);
    m_previousMediator = nullptr;
    m_icon = nullptr;
    m_containingWorkspace = nullptr;

    UIWidget *const *buttons[4] = { &m_buttonClose, &m_buttonMaximizeRestore, &m_buttonMinimize, &m_checkboxPopupHelp };
    for (int i = 0; i < 4; ++i)
        if (*buttons[i])
        {
            (*buttons[i])->RemoveCallback(m_eventCallback);
            (*buttons[i])->Detach(nullptr);
        }
    m_buttonClose = nullptr;
    m_buttonMaximizeRestore = nullptr;
    m_buttonMinimize = nullptr;
    m_checkboxPopupHelp = nullptr;

    delete m_eventCallback;
    m_eventCallback = nullptr;

    m_thePage.Detach(nullptr);

    delete m_lockedAspectRatio;
    m_lockedAspectRatio = nullptr;
    delete m_restoreRect;
    m_restoreRect = nullptr;

    if (m_popupHelpData)
    {
        for (PopupHelpDataVector::iterator it = m_popupHelpData->begin(); it != m_popupHelpData->end(); ++it)
            (*it)->Detach(nullptr);
        delete m_popupHelpData;
    }
    m_popupHelpData = nullptr;
    m_popupHelp = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiMediator::activate(const char *previousMediator)
{
    if (m_containingWorkspace && !m_containingWorkspace->getEnabled())
    {
        setWasVisible(true);
        return;
    }
    if (previousMediator)
        m_previousMediator = previousMediator;

    if (hasState(MS_active))
        return;

    setWasVisible(false);

    if (hasState(MS_iconified) && m_icon && m_icon->GetParent())
        m_icon->SetVisible(true);
    else
    {
        setIconified(false);
        m_thePage.SetVisible(true);
        m_thePage.SetFocus();
    }

    if (!hasState(MS_active))
        m_states |= MS_active;

    if (m_widgetToFocus)
    {
        m_widgetToFocus->SetFocus();
        // a focused text box selects its text and puts the caret at the end
        if (m_widgetToFocus->IsA(TUITextbox))
        {
            if (hostServices().textboxSelectAllAtEnd)
                hostServices().textboxSelectAllAtEnd(*m_widgetToFocus);
            else
                CuiMediatorHost::reportUnimplemented("CuiMediator::activate: UITextbox::SelectAll / MoveCaratToEndOfLine (textboxSelectAllAtEnd hook not installed)");
        }
    }

    if (hasState(MS_closeNextFrame))
        m_states &= ~static_cast<unsigned int>(MS_closeNextFrame);

    performActivate();

    // performActivate can force a deactivate
    if (!hasState(MS_active))
        return;

    if (hasState(MS_getsKeyboardInput))
        setKeyboardInputActive(true);

    if (m_associatedObjectId->isValid() && 0.0f < m_maxRangeFromObject)
        setIsUpdating(true);

    if (hasState(MS_settingsEnabled) && !hasState(MS_settingsLoaded))
    {
        loadSettings();
        if (!hasState(MS_settingsLoaded))
            m_states |= MS_settingsLoaded;
    }

    const bool showPopupHelp = hostServices().getShowPopupHelp ? hostServices().getShowPopupHelp() : false;
    if (m_popupHelpData && hasState(MS_popupHelpOk) && m_popupHelpIndex < 0 && showPopupHelp)
        startPopupHelp();
    else if (m_popupHelp)
        m_popupHelp->openNextFrame();

    if (m_buttonClose)
        m_buttonClose->AddCallback(m_eventCallback);
    if (m_buttonMaximizeRestore)
        m_buttonMaximizeRestore->AddCallback(m_eventCallback);
    if (m_buttonMinimize)
        m_buttonMinimize->AddCallback(m_eventCallback);
    if (m_checkboxPopupHelp)
        m_checkboxPopupHelp->AddCallback(m_eventCallback);

    UIEventCallback *const eventCallback = getCallbackObject();
    if (eventCallback)
    {
        for (ObjectCallbackVector::iterator it = m_objectCallbackVector->begin(); it != m_objectCallbackVector->end(); ++it)
            if (it->second && it->first->IsA(TUIWidget))
                static_cast<UIWidget *>(it->first)->AddCallback(eventCallback);
    }

    if (m_containingWorkspace)
        m_containingWorkspace->updateGlow();
}

void CuiMediator::deactivate()
{
    if (!hasState(MS_active))
        return;

    if (m_icon)
        m_icon->SetVisible(false);
    m_thePage.SetSelected(false);
    m_thePage.SetVisible(false);
    if (hasState(MS_active))
        m_states &= ~static_cast<unsigned int>(MS_active);

    // UIManager::FindAssociatedPopupMenu + PopContextWidgets
    if (hostServices().popContextWidgetsFor)
        hostServices().popContextWidgetsFor(m_thePage);
    else
        CuiMediatorHost::reportUnimplemented("CuiMediator::deactivate: UIManager popup menu release (popContextWidgetsFor hook not installed)");

    performDeactivate();

    // performDeactivate can re-activate
    if (hasState(MS_active))
        return;

    if (hasState(MS_getsKeyboardInput))
        setKeyboardInputActive(false);
    setWasVisible(false);

    if (hasState(MS_settingsEnabled))
    {
        saveSettings();
        if (m_popupHelpData || (m_states & (MS_settingsAutoSize | MS_settingsAutoLoc)) != 0)
        {
            if (hostServices().settingsSetDirty)
                hostServices().settingsSetDirty(true);
            else
                CuiMediatorHost::reportUnimplemented("CuiSettings::setDirty (settingsSetDirty hook not installed)");
        }
    }

    if (m_popupHelp)
    {
        if (hostServices().popupHelpSetForceClose)
            hostServices().popupHelpSetForceClose(*m_popupHelp, true);
        else
            CuiMediatorHost::reportUnimplemented("CuiMediator::deactivate: CuiPopupHelp::setForceClose (popupHelpSetForceClose hook not installed)");
        m_popupHelp->closeNextFrame();
    }

    UIEventCallback *const eventCallback = getCallbackObject();
    if (eventCallback)
    {
        for (ObjectCallbackVector::iterator it = m_objectCallbackVector->begin(); it != m_objectCallbackVector->end(); ++it)
            if (it->second && it->first->IsA(TUIWidget))
                static_cast<UIWidget *>(it->first)->RemoveCallback(eventCallback);
    }

    if (m_buttonClose)
        m_buttonClose->RemoveCallback(m_eventCallback);
    if (m_buttonMaximizeRestore)
        m_buttonMaximizeRestore->RemoveCallback(m_eventCallback);
    if (m_buttonMinimize)
        m_buttonMinimize->RemoveCallback(m_eventCallback);
    if (m_checkboxPopupHelp)
        m_checkboxPopupHelp->RemoveCallback(m_eventCallback);

    if (hasState(MS_toggleActive))
        setInputToggleActive(false);
    if (hasState(MS_keyboardActive))
        setKeyboardInputActive(false);
    if (hasState(MS_pointerActive))
        setPointerInputActive(false);

    if (m_containingWorkspace)
        m_containingWorkspace->updateGlow();
}

UIEventCallback *CuiMediator::getCallbackObject()
{
    return dynamic_cast<UIEventCallback *>(this);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// input claims
void CuiMediator::setInputToggleActive(bool b)
{
    if (setOrRemoveState(MS_toggleActive, b))
    {
        ms_countToggle += b ? 1 : -1;
        CuiManager::InputManager::updateInputToggleActive();
    }
}

void CuiMediator::incrementKeyboardInputActiveCount(int num)
{
    ms_countKeyboard += num;
    CuiManager::InputManager::updateKeyboardInputActive();
}

void CuiMediator::incrementPointerInputActiveCount(int num)
{
    ms_countPointer += num;
    CuiManager::InputManager::updatePointerInputActive();
}

void CuiMediator::setKeyboardInputActive(bool b)
{
    if (setOrRemoveState(MS_keyboardActive, b))
        incrementKeyboardInputActiveCount(b ? 1 : -1);
}

void CuiMediator::setPointerInputActive(bool b)
{
    if (setOrRemoveState(MS_pointerActive, b))
    {
        ms_countPointer += b ? 1 : -1;
        CuiManager::InputManager::updatePointerInputActive();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// state bits: each function returns whether the bit changed
bool CuiMediator::setOrRemoveState(MediatorStates s, bool b)
{
    return b ? setState(s) : removeState(s);
}

bool CuiMediator::setState(MediatorStates s)
{
    if (hasState(s))
        return false;
    m_states |= static_cast<unsigned int>(s);
    return true;
}

bool CuiMediator::removeState(MediatorStates s)
{
    if (!hasState(s))
        return false;
    m_states &= ~static_cast<unsigned int>(s);
    return true;
}

void CuiMediator::setIconified(bool b)          { setOrRemoveState(MS_iconified, b); }
void CuiMediator::setStickyVisible(bool b)      { setOrRemoveState(MS_stickyVisible, b); }
void CuiMediator::setWasVisible(bool b)         { setOrRemoveState(MS_wasVisible, b); }
void CuiMediator::setIsUpdating(bool b)         { setOrRemoveState(MS_updating, b); }
void CuiMediator::setSettingsEnabled(bool b)    { setOrRemoveState(MS_settingsEnabled, b); }

void CuiMediator::setEnabled(bool b)
{
    setOrRemoveState(MS_enabled, b);
    m_thePage.SetEnabled(b);
    if (m_buttonClose)
        m_buttonClose->SetEnabled(b);
    if (m_buttonMaximizeRestore)
        m_buttonMaximizeRestore->SetEnabled(b);
    if (m_buttonMinimize)
        m_buttonMinimize->SetEnabled(b);
}

void CuiMediator::setRestoreRect(const UIRect &rect)
{
    *m_restoreRect = rect;
}

bool CuiMediator::getLockedAspectRatio(UIFloatPoint &ratio) const
{
    ratio = *m_lockedAspectRatio;
    return ratio.x != 0.0f && ratio.y != 0.0f;
}

void CuiMediator::setLockedAspectRatio(const UIFloatPoint &ratio)
{
    *m_lockedAspectRatio = ratio;
}

bool CuiMediator::getIconLocation(UIPoint &loc) const
{
    if (!m_icon)
        return false;
    loc = m_icon->GetLocation();
    return true;
}

void CuiMediator::setIcon(UIWidget *icon, UIEventCallback *iconCallback)
{
    if (icon)
    {
        icon->AddCallback(iconCallback);
        icon->Attach(nullptr);
    }
    if (m_icon)
    {
        // the original removes the NEW icon's callback from the OLD icon (null when clearing)
        m_icon->RemoveCallback(iconCallback);
        m_icon->Detach(nullptr);
    }
    m_icon = icon;
    m_iconCallback = iconCallback;
}

void CuiMediator::setContainingWorkspace(CuiWorkspaceHost *workspace)
{
    m_containingWorkspace = workspace;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
bool CuiMediator::maximize()
{
    const UIRect rect(m_thePage.GetLocation(), m_thePage.GetSize());
    setRestoreRect(rect);
    if (!hasState(MS_maximized))
        m_states |= MS_maximized;
    return false;
}

bool CuiMediator::restore()
{
    if (hasState(MS_maximized))
        m_states &= ~static_cast<unsigned int>(MS_maximized);
    return false;
}

bool CuiMediator::close()
{
    if (hasState(MS_openNextFrame))
        m_states &= ~static_cast<unsigned int>(MS_openNextFrame);
    if (hasState(MS_closeDeactivates))
        deactivate();
    stopPopupHelp();
    return false;
}

bool CuiMediator::test(std::string &)
{
    return false;
}

void CuiMediator::closeNextFrame()
{
    if (hasState(MS_openNextFrame))
        m_states &= ~static_cast<unsigned int>(MS_openNextFrame);
    if (!hasState(MS_closeNextFrame))
        m_states |= MS_closeNextFrame;
    deactivate();
}

void CuiMediator::openNextFrame()
{
    if (hasState(MS_closeNextFrame))
        m_states &= ~static_cast<unsigned int>(MS_closeNextFrame);
    if (!hasState(MS_openNextFrame))
        m_states |= MS_openNextFrame;
}

void CuiMediator::open()
{
    CuiWorkspaceHost *workspace = m_containingWorkspace;
    if (!workspace && hostServices().getGameWorkspace)
        workspace = hostServices().getGameWorkspace();
    if (workspace)
    {
        if (!workspace->hasMediator(*this))
            workspace->addMediator(*this);
        workspace->focusMediator(*this, true);
    }
    activate(nullptr);
    CuiMessageBox::ensureFocus();
}

void CuiMediator::closeThroughWorkspace()
{
    if (m_containingWorkspace)
    {
        m_containingWorkspace->close(*this);
        return;
    }
    close();
    if (hasState(MS_openNextFrame))
        m_states &= ~static_cast<unsigned int>(MS_openNextFrame);
}

void CuiMediator::maximizeThroughWorkspace()
{
    if (!hasState(MS_maximized))
    {
        if (m_containingWorkspace)
        {
            m_containingWorkspace->maximize(*this);
            return;
        }
        UIPage *const parent = dynamic_cast<UIPage *>(m_thePage.GetParent());
        if (parent && !maximize())
        {
            m_thePage.SetSize(parent->GetSize());
            m_thePage.SetLocation(UIPoint::zero, false);
        }
    }
    else
    {
        if (m_containingWorkspace)
        {
            m_containingWorkspace->restore(*this);
            return;
        }
        if (!restore())
            m_thePage.SetRect(*m_restoreRect);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// reference counting and the list
void CuiMediator::fetch()
{
    ++m_refcount;
}

void CuiMediator::release()
{
    --m_refcount;
}

void CuiMediator::garbageCollect(bool force)
{
    MediatorVector::size_type i = 0;
    while (i < s_mediators.size())
    {
        CuiMediator *const mediator = s_mediators[i];
        if (mediator->m_refcount == 0 && (force || !mediator->hasState(MS_openNextFrame)))
        {
            if (s_debugMediatorCollection)
                FoundationDebug::reportf(3, " :: CuiMediator::garbageCollect () mediator on [%s] [%s]\n", mediator->m_mediatorDebugName.c_str(),
                                         mediator->m_thePage.GetFullPath().c_str());
            mediator->deactivate();
            s_mediators.erase(s_mediators.begin() + i);
            delete mediator;
        }
        else
            ++i;
    }
}

int CuiMediator::getRemainingMediatorCount()
{
    return static_cast<int>(s_mediators.size());
}

void CuiMediator::getMediatorCensus(std::vector<std::string> &result)
{
    for (MediatorVector::size_type i = 0; i < s_mediators.size(); ++i)
    {
        const CuiMediator *const mediator = s_mediators[i];
        char counts[64];
        std::snprintf(counts, sizeof(counts), " refs=%d active=%d", mediator->m_refcount, mediator->isActive() ? 1 : 0);
        std::string line = mediator->m_thePage.GetName();
        if (!mediator->m_mediatorDebugName.empty())
            line += "[" + mediator->m_mediatorDebugName + "]";
        result.push_back(line + counts);
    }
}

size_t CuiMediator::getPendingMediatorCount()
{
    return s_mediatorsToAdd.size() + s_mediatorsToAddNext.size();
}

void CuiMediator::clearListsForShutdown()
{
    s_mediators.clear();
    s_mediatorsToAdd.clear();
    s_mediatorsToAddNext.clear();
}

void CuiMediator::updateAll(float deltaTimeSecs)
{
    for (MediatorVector::size_type i = 0; i < s_mediators.size(); ++i)
    {
        CuiMediator *const mediator = s_mediators[i];
        if (mediator->m_refcount <= 0)
            continue;

        if (mediator->hasState(MS_closeNextFrame))
        {
            mediator->m_states &= ~static_cast<unsigned int>(MS_closeNextFrame);
            mediator->closeThroughWorkspace();
        }
        else if (mediator->hasState(MS_openNextFrame))
        {
            mediator->m_states &= ~static_cast<unsigned int>(MS_openNextFrame);
            FrameStutter::Scope stutterScope("uiOpen", mediator->m_mediatorDebugName.c_str());   // diagnostics (no original counterpart): a window opened in a long frame
            mediator->open();
        }
        else
        {
            if (mediator->m_popupHelp)
                mediator->updatePopupHelp(deltaTimeSecs);
            if (mediator->hasState(MS_updating))
            {
                FrameStutter::Scope stutterScope("uiUpdate", mediator->m_mediatorDebugName.c_str());   // diagnostics (no original counterpart): the windows' updates, the longest named
                mediator->update(deltaTimeSecs);
            }
        }
    }

    s_mediatorsToAdd.insert(s_mediatorsToAdd.end(), s_mediatorsToAddNext.begin(), s_mediatorsToAddNext.end());
    s_mediatorsToAddNext.clear();

    for (MediatorVector::size_type i = 0; i < s_mediatorsToAdd.size(); ++i)
    {
        CuiMediator *const mediator = s_mediatorsToAdd[i];
        s_mediators.push_back(mediator);
        if (mediator->m_refcount == 0 && mediator->hasState(MS_openNextFrame))
        {
            mediator->m_states &= ~static_cast<unsigned int>(MS_openNextFrame);
            mediator->open();
        }
    }
    s_mediatorsToAdd.clear();

    CuiMediatorFactory::clearActivatedThisFrame();
}

void CuiMediator::debugPrintMediators(std::string &str)
{
    char buf[1024];
    for (MediatorVector::const_iterator it = s_mediators.begin(); it != s_mediators.end(); ++it)
    {
        std::snprintf(buf, sizeof(buf), "          %40s ref=%2d active=%d\n", (*it)->m_mediatorDebugName.c_str(), (*it)->m_refcount, (*it)->isActive() ? 1 : 0);
        str += buf;
    }
    for (MediatorVector::const_iterator it = s_mediatorsToAdd.begin(); it != s_mediatorsToAdd.end(); ++it)
    {
        std::snprintf(buf, sizeof(buf), "(add)     %40s ref=%2d active=%d\n", (*it)->m_mediatorDebugName.c_str(), (*it)->m_refcount, (*it)->isActive() ? 1 : 0);
        str += buf;
    }
    for (MediatorVector::const_iterator it = s_mediatorsToAddNext.begin(); it != s_mediatorsToAddNext.end(); ++it)
    {
        std::snprintf(buf, sizeof(buf), "(addNext) %40s ref=%2d active=%d\n", (*it)->m_mediatorDebugName.c_str(), (*it)->m_refcount, (*it)->isActive() ? 1 : 0);
        str += buf;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// associated object
void CuiMediator::update(float)
{
    if (!m_associatedObjectId->isValid() || !m_containingWorkspace)
        return;

    const float now = hostServices().getElapsedTime ? hostServices().getElapsedTime() : 0.0f;
    // the subtraction is done in x87 extended precision (no rounding to float before the compare with 1.0).  The original's fcomp 1.0 / test ah,5 / jnp: only
    // "less than" returns; an unordered compare (a NaN time) falls through to the check
    if (static_cast<double>(now) - static_cast<double>(m_lastObjectCheckTime) < 1.0)
        return;
    m_lastObjectCheckTime = now;

    Object *const player = hostServices().getPlayer ? hostServices().getPlayer() : nullptr;
    Object *object = nullptr;
    bool lost = false;
    if (!player || (object = m_associatedObjectId->getObject()) == nullptr)
        lost = true;
    else if (std::isnan(m_maxRangeFromObject) || m_maxRangeFromObject > 0.0f)
    {
        const Object *const parent = hostServices().getFirstParentInWorld ? hostServices().getFirstParentInWorld(*object) : object;
        const Vector objPos = parent->findPosition_w();
        const Vector playerPos = player->findPosition_w();
        const double dx = static_cast<double>(objPos.x) - static_cast<double>(playerPos.x);
        const double dy = static_cast<double>(objPos.y) - static_cast<double>(playerPos.y);
        const double dz = static_cast<double>(objPos.z) - static_cast<double>(playerPos.z);
        // the squares are summed z first, then y, then x
        const float distance = static_cast<float>(std::sqrt((dz * dz + dy * dy) + dx * dx));
        const double radius = parent->getAppearanceSphereRadius();
        // fcomp maxRange / test ah,5 / jnp: only "distance - radius < maxRange" keeps the window; an unordered compare closes it
        if (!(static_cast<double>(distance) - radius < static_cast<double>(m_maxRangeFromObject)))
            lost = true;
    }
    if (!lost)
        return;

    if (hostServices().reportObjectOutOfRange)
        hostServices().reportObjectOutOfRange(object);
    else
        CuiMediatorHost::reportUnimplemented("CuiMediator::update: out-of-range message (reportObjectOutOfRange hook not installed)");
    closeThroughWorkspace();
}

void CuiMediator::setAssociatedObjectId(const NetworkId &id)
{
    *m_associatedObjectId = id;
    if (hasState(MS_active) && m_associatedObjectId->isValid() && 0.0f < m_maxRangeFromObject)
        setIsUpdating(true);
}

void CuiMediator::setMaxRangeFromObject(float maxRange)
{
    m_maxRangeFromObject = maxRange;
    if (hasState(MS_active) && m_associatedObjectId->isValid() && 0.0f < m_maxRangeFromObject)
        setIsUpdating(true);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// registered widgets
void CuiMediator::registerMediatorObject(UIBaseObject &obj, bool activeCallbacks)
{
    obj.Attach(nullptr);
    m_objectCallbackVector->push_back(ObjectCallbackData(&obj, activeCallbacks));
    if (hasState(MS_active) && obj.IsA(TUIWidget))
        if (UIEventCallback *const callback = dynamic_cast<UIEventCallback *>(this))
            static_cast<UIWidget &>(obj).AddCallback(callback);
}

bool CuiMediator::isRegisteredMediatorObject(UIBaseObject &obj)
{
    for (ObjectCallbackVector::const_iterator it = m_objectCallbackVector->begin(); it != m_objectCallbackVector->end(); ++it)
        if (it->first == &obj)
            return true;
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// settings
void CuiMediator::saveSettings() const
{
    if (hostServices().settingsClearDataForOwner)
        hostServices().settingsClearDataForOwner(m_mediatorDebugName);
    else
        CuiMediatorHost::reportUnimplemented("CuiSettings::clearDataForOwner (hook not installed)");
    if (m_popupHelpData && hostServices().settingsSaveBoolean)
        hostServices().settingsSaveBoolean(m_mediatorDebugName, popupHelpEnabledName, hasState(MS_popupHelpOk));
    if (hasState(MS_settingsAutoSize) && hostServices().settingsSaveSize)
        hostServices().settingsSaveSize(m_mediatorDebugName, m_thePage.GetSize());
    if (hasState(MS_settingsAutoLoc) && hostServices().settingsSaveLocation)
        hostServices().settingsSaveLocation(m_mediatorDebugName, m_thePage.GetLocation());
}

void CuiMediator::loadSettings()
{
    if (m_popupHelpData)
    {
        bool popupHelpOk = hasState(MS_popupHelpOk);
        if (hostServices().settingsLoadBoolean)
            hostServices().settingsLoadBoolean(m_mediatorDebugName, popupHelpEnabledName, popupHelpOk);
        setOrRemoveState(MS_popupHelpOk, popupHelpOk);
    }
    loadSizeLocation(hasState(MS_settingsAutoSize), hasState(MS_settingsAutoLoc));
}

void CuiMediator::loadSizeLocation(bool doSize, bool doLocation)
{
    if (!doSize && !doLocation)
        return;

    UISize size = m_thePage.GetSize();
    UIPoint loc = m_thePage.GetLocation();
    if (doSize && hostServices().settingsLoadSize)
        hostServices().settingsLoadSize(m_mediatorDebugName, size);
    if (doLocation && hostServices().settingsLoadLocation)
        hostServices().settingsLoadLocation(m_mediatorDebugName, loc);

    UIRect rect(loc.x, loc.y, size.x + loc.x, size.y + loc.y);
    rect.left = rect.left > 0 ? rect.left : 0;
    rect.top = rect.top > 0 ? rect.top : 0;
    if (const UIWidget *const parent = m_thePage.GetParentWidget())
    {
        rect.right = rect.right < parent->GetSize().x ? rect.right : parent->GetSize().x;
        rect.bottom = rect.bottom < parent->GetSize().y ? rect.bottom : parent->GetSize().y;
    }
    if (m_containingWorkspace)
        m_containingWorkspace->autoPositionMovingRect(m_thePage, rect, true);
    else
        m_thePage.SetRect(rect);
}

void CuiMediator::setSettingsAutoSizeLocation(bool size, bool location)
{
    setOrRemoveState(MS_settingsAutoSize, size);
    setOrRemoveState(MS_settingsAutoLoc, location);
}

bool CuiMediator::getStartSize(UISize &size)
{
    if (hasState(MS_hasStartSize))
    {
        size = m_startSize;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// popup help
void CuiMediator::onPopupHelpClose(CuiMediator &popupHelp, bool okNext)
{
    if (!hasState(MS_active) || m_popupHelp != &popupHelp)
        return;

    m_popupHelp->release();
    m_popupHelp = nullptr;
    removeState(MS_popupHelpOk);

    if (okNext)
    {
        ++m_popupHelpIndex;
        if (m_popupHelpIndex >= 0 && m_popupHelpData && m_popupHelpIndex < static_cast<int>(m_popupHelpData->size()))
        {
            setState(MS_popupHelpOk);
            m_popupHelp = CuiMediatorFactory::activateInWorkspace("PopupHelp", true, false);
            if (m_popupHelp)
            {
                m_popupHelp->fetch();
                if (hostServices().popupHelpSetData)
                    hostServices().popupHelpSetData(*m_popupHelp, *this, *(*m_popupHelpData)[m_popupHelpIndex]);
                else
                    CuiMediatorHost::reportUnimplemented("CuiMediator::onPopupHelpClose: CuiPopupHelp::setData (hook not installed)");
            }
        }
    }

    if (m_checkboxPopupHelp && hostServices().checkboxSetChecked)
        hostServices().checkboxSetChecked(*m_checkboxPopupHelp, hasState(MS_popupHelpOk), false);

    saveSettings();
}

void CuiMediator::startPopupHelp()
{
    stopPopupHelp();
    if (!m_containingWorkspace)
        return;

    m_popupHelpIndex = 0;
    if (m_popupHelpData && !m_popupHelpData->empty())
    {
        setState(MS_popupHelpOk);
        if (m_checkboxPopupHelp && hostServices().checkboxSetChecked)
            hostServices().checkboxSetChecked(*m_checkboxPopupHelp, true, false);
        m_popupHelp = CuiMediatorFactory::activateInWorkspace("PopupHelp", true, false);
        if (m_popupHelp)
        {
            m_popupHelp->fetch();
            if (hostServices().popupHelpSetData)
                hostServices().popupHelpSetData(*m_popupHelp, *this, *(*m_popupHelpData)[m_popupHelpIndex]);
            else
                CuiMediatorHost::reportUnimplemented("CuiMediator::startPopupHelp: CuiPopupHelp::setData (hook not installed)");
        }
    }
}

void CuiMediator::stopPopupHelp()
{
    removeState(MS_popupHelpOk);
    if (m_checkboxPopupHelp && hostServices().checkboxSetChecked)
        hostServices().checkboxSetChecked(*m_checkboxPopupHelp, false, false);

    if (m_popupHelp)
    {
        // closing the popup calls back into onPopupHelpClose (when active), which drops the pointer
        m_popupHelp->closeThroughWorkspace();
        if (m_popupHelp)
        {
            m_popupHelp->release();
            m_popupHelp = nullptr;
        }
        const UIRect rect = m_thePage.GetRect();
        m_lastRect = rect;
    }
    if (hasState(MS_settingsEnabled))
        saveSettings();
}

void CuiMediator::updatePopupHelp(float)
{
    if (!m_popupHelp)
        return;
    const UIRect rect = m_thePage.GetRect();
    if (rect != m_lastRect)
    {
        if (hostServices().popupHelpAutoPosition)
            hostServices().popupHelpAutoPosition(*m_popupHelp);
        m_lastRect = rect;
    }
}

void CuiMediator::raisePopupHelp()
{
    if (!m_popupHelp)
        return;
    if (UIPage *const parent = dynamic_cast<UIPage *>(m_popupHelp->getPage().GetParent()))
        parent->MoveChild(&m_popupHelp->getPage(), UIBaseObject::Top);                  // direction 2
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// CodeData
bool CuiMediator::getCodeDataString(const char *name, UIString &value) const
{
    if (!m_codeData)
        return false;
    return m_codeData->GetProperty(UILowerString(name), value);
}

namespace
{
    // A widget class the UI library has no real class for is loaded as a UIUnknown carrying the tag name.  In the real client a typed CodeData request for such a
    // class finds the real object; here the request would be FATAL for every window that contains one.  The placeholder of the requested class is accepted instead
    // (each class is reported once), and the window drives it through its host seams.  UIRunner and UIPie are real widgets now (src/client/ui): their tags load as
    // the real widget and never reach this list.
    bool isUnreconstructedClassPlaceholder(const UIBaseObject &object, UITypeID id)
    {
        static const struct { UITypeID id; const char *tag; } classes[] = {
            { TUIRunner, "Runner" }, { TUIPie, "Pie" } };
        if (!object.IsA(TUIUnknown))
            return false;
        for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); ++i)
            if (classes[i].id == id && std::strcmp(object.GetTypeName(), classes[i].tag) == 0)
            {
                char text[160];
                std::snprintf(text, sizeof(text), "CuiMediator::getCodeDataObject: the UI widget class %s is not reconstructed; its UIUnknown placeholder is used", classes[i].tag);
                CuiMediatorHost::reportUnimplemented(text);
                return true;
            }
        return false;
    }
}

UIBaseObject *CuiMediator::getCodeDataObject(const UIBaseObject *theData, UITypeID id, const char *name, bool optional) const
{
    if (!theData)
    {
        if (!optional)
            Fatal("CuiMediator no code data for [%s]", m_thePage.GetFullPath().c_str());
        return nullptr;
    }

    UIBaseObject *result = nullptr;
    UINarrowString path;
    if (theData->GetPropertyNarrow(UILowerString(name), path))
    {
        result = m_thePage.GetObjectFromPath(path.c_str());
        if (!result)
        {
            if (!optional)
                Fatal("Unable to find CodeData object '%s' [%s] from [%s] for [%s]\n", name, path.c_str(), m_thePage.GetFullPath().c_str(),
                      m_mediatorDebugName.c_str());
            else
                Warning("Unable to find CodeData object '%s' [%s] from [%s] for [%s]", name, path.c_str(), m_thePage.GetFullPath().c_str(),
                        m_mediatorDebugName.c_str());
            return nullptr;
        }
        if (!result->IsA(id) && !isUnreconstructedClassPlaceholder(*result, id))
        {
            Fatal("CodeData object request type mismatch from '%s'. Requested '%s', type %d [%s], found type %s\n", m_thePage.GetFullPath().c_str(), name,
                  static_cast<int>(id), path.c_str(), result->GetTypeName());
            result = nullptr;
        }
    }
    else
    {
        result = m_thePage.GetChild(name);
        if (!result && !optional)
            Fatal("Unable to find CodeData property '%s' from [%s] for [%s]\n", name, m_thePage.GetFullPath().c_str(), m_mediatorDebugName.c_str());
    }
    return result;
}

UIBaseObject *CuiMediator::getCodeDataObjectTyped(const UIBaseObject *theData, UITypeID id, const char *name, bool optional) const     // family
{
    UIBaseObject *const result = getCodeDataObject(theData, id, name, optional);
    if (result && (result->IsA(id) || isUnreconstructedClassPlaceholder(*result, id)))
        return result;
    if (!optional)
        Fatal("Unable to find CodeData object '%s' from '%s'", name, m_thePage.GetFullPath().c_str());
    return nullptr;
}
