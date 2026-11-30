// CuiWorkspace.h -- the in-game window manager: owns the page the movable / resizable / minimisable CuiMediator windows live on, keeps them focused, snaps them
// to each other's edges and to the screen edge, animates the iconify transition and tracks the glow rectangle around the focused window.
//
// Original object layout (x86; this class keeps the member ORDER and records the offsets, it does not keep the binary layout because the UI classes it
// points at are native C++17 objects):
//   00 MessageDispatch::Receiver (vtable: deleting destructor, receiveMessage)
//   0c UINotification (vtable: Notify)  +10 UIEventCallback (vtable: OnMessage)
//   +14 bool enabled   +18 UIPage &page   +1c set<CuiMediator *> *mediators   +20 CuiWorkspaceGlassPane *glassPane   +24 vector<IconAnimation> *iconAnimations
//   +28 map<UIWidget *, CuiMediator *> *iconMediatorMap   +2c bool toggleMediatorsEnabled   +30 CuiMediator *raiseMediator   +34 float opacityEnabled (1)
//   +38 float opacityDisabled (1)   +3c effector (enabled)   +40 effector (disabled)   +44 bool iteratingEnabledStates   +48 UIWidget *glowFocused
//   +4c CuiMediator *mediatorFocused
// The virtual slots (OnWidgetRectChanging) and (OnWidgetRectChanged) of the +10 callback are reached through CuiWorkspace::OnWidgetRectChanging
// OnWidgetRectChanged here.
//
// UIManager::CancelEffectorsFor and UIOpacityEffector::SetTargetOpacity are called directly unless the matching Hooks
// override them; setGameWorkspace also points the mediator host's getGameWorkspace service at the global for good.
// Reached through Hooks only (a missing hook is logged once through CuiMediatorHost::reportUnimplemented): UIPage::ReleaseMouseLock, bound by
// MediatorHostBindings (cuiGame/hosts), and the CuiPopupHelp type test of updateGlow (an RTTI check), the Hooks::isPopupHelpMediator callback.
#ifndef SWG_CLIENT_HUD_CUIWORKSPACE_H
#define SWG_CLIENT_HUD_CUIWORKSPACE_H

#include "CuiMediator.h"
#include "CuiMediatorHost.h"
#include "Receiver.h"
#include "UIEventCallback.h"
#include "UINotification.h"
#include "UITypes.h"

#include <functional>
#include <map>
#include <set>
#include <typeinfo>
#include <vector>

class CuiWorkspaceGlassPane;
class CuiWorkspaceIcon;
class UIBaseObject;
class UIPage;
class UIWidget;

class CuiWorkspace : public MessageDispatch::Receiver, public UINotification, public UIEventCallback, public CuiWorkspaceHost
{
public:
    // The callbacks the workspace needs from classes this library does not link (see the header comment); a missing hook that has no fallback is logged
    // UNIMPLEMENTED the first time it would have run.
    struct Hooks
    {
        std::function<bool(const CuiMediator &)> isPopupHelpMediator;                     // updateGlow: typeid(*mediator) == typeid(CuiPopupHelp)
        std::function<void(UIPage &page)> cancelEffectorsFor;                             // UIManager::CancelEffectorsFor(page, false, 0x42)
        std::function<void(UIBaseObject &effector, float opacity)> setEffectorOpacity;
        std::function<void(UIPage &page)> releaseMouseLock;                               // UIPage::ReleaseMouseLock(zero)
    };
    static Hooks &hooks();

    struct IconAnimation                                                                  // 32 bytes: {curRect, endRect}
    {
        UIRect curRect;
        UIRect endRect;
        IconAnimation(const UIRect &start, const UIRect &end) : curRect(start), endRect(end) {}
    };

    CuiWorkspace(UIPage &page, bool toggleMediatorsEnabled);
    virtual ~CuiWorkspace();

    // ---- Receiver ----------------------------------------------------------------------------------------------------------------------------------
    virtual void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);
    // ---- UINotification (per UI-clock frame) ----------------------------------------------------------------------------------------------------------
    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, UINotification::Code code);
    // ---- UIEventCallback ---------------------------------------------------------------------------------------------------------------------------
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnWidgetRectChanging(UIWidget *context, UIRect &targetRect);
    virtual void OnWidgetRectChanged(UIWidget *context);

    // ---- CuiWorkspaceHost (the part CuiMediator uses) ---------------------------------------------------------------------------------------------------
    virtual bool getEnabled() const { return m_enabled; }
    virtual void updateGlow();
    virtual bool hasMediator(const CuiMediator &mediator) const;
    virtual void addMediator(CuiMediator &mediator);
    virtual void focusMediator(CuiMediator &mediator, bool focus);
    virtual void close(CuiMediator &mediator);
    virtual void iconify(CuiMediator &mediator) { iconifyMediator(mediator); }        // the host interface ignores the result
    virtual void maximize(CuiMediator &mediator);
    virtual void restore(CuiMediator &mediator);
    virtual UIPage &getPage() { return m_page; }
    virtual CuiMediator *findMediatorByType(const std::type_info &type);
    virtual void autoPositionMovingRect(UIWidget &page, const UIRect &rect, bool squash);       // result applied to `page`, not returned

    // ---- the rest of the public interface --------------------------------------------------------------------------------------------------------------
    void removeMediator(CuiMediator &mediator);
    bool iconifyMediator(CuiMediator &mediator);                                      // false when the mediator is not iconifiable / has no icon
    void moveIcon(CuiWorkspaceIcon &icon, const UIPoint &pos);
    void restoreFromIcon(UIWidget *icon, CuiMediator &mediator);
    UIRect findClosestWidgetEdges(const UIWidget *context, const UIRect &targetRect) const;
    UIRect pushRectToWindowEdges(const UIRect &targetRect, const UIRect &closestEdges) const;
    // snaps `targetRect` to the neighbouring windows and the screen edge; with a context the result is also applied through context->SetRect and the
    // focus glow follows.  `squash` keeps the result inside targetRect (the user is resizing)
    UIRect autoPositionMovingRect(UIWidget *context, const UIRect &targetRect, bool squash) const;
    void setEnabled(bool b);
    void cancelFocusForMediator(const CuiMediator &mediator);
    CuiMediator *findMediatorByPage(const UIPage &page);
    CuiMediator *focusTopMediator(const CuiMediator *ignoreMediator);
    void positionMediator(CuiMediator &mediator, const UIPoint &pt, bool squash = false);
    void positionMediator(CuiMediator &mediator);                                     // at the last mouse position
    void updateOpacities(float opacityEnabled, float opacityDisabled);
    void setEffectors(UIBaseObject *enableEffector, UIBaseObject *disableEffector);
    void updateMediatorEnabledStates(bool force);
    void updateGlowRect() const;
    bool canAddOrRemoveMediator() const { return !m_iteratingEnabledStates; }
    float getOpacityEnabled() const { return m_defaultOpacityEnabled; }
    float getOpacityDisabled() const { return m_defaultOpacityDisabled; }
    CuiMediator *getFocusMediator() const { return m_mediatorFocused; }
    CuiMediator *getRaiseMediator() const { return m_raiseMediator; }

    static void setGameWorkspace(CuiWorkspace *workspace);
    static CuiWorkspace *getGameWorkspace();
    // points CuiMediatorHost::services.getGameWorkspace at getGameWorkspace (the original calls directly)
    static void installHostBridge();

    // ---- read-only views for tests / the HUD ---------------------------------------------------------------------------------------------------------------
    const std::set<CuiMediator *> &getMediators() const { return m_mediators; }
    const std::vector<IconAnimation> &getIconAnimations() const { return m_iconAnimations; }
    const std::map<UIWidget *, CuiMediator *> &getIconMediatorMap() const { return m_iconMediatorMap; }
    CuiWorkspaceGlassPane *getGlassPane() const { return m_glassPane; }
    UIWidget *getGlowFocused() const { return m_glowFocused; }
    bool getToggleMediatorsEnabled() const { return m_toggleMediatorsEnabled; }
    UIBaseObject *getEffectorEnabled() const { return m_opacityEffectorEnabled; }
    UIBaseObject *getEffectorDisabled() const { return m_opacityEffectorDisabled; }

    static const int EdgeAttractionThreshold = 16;        // edge - edge| < 16 snaps

private:
    CuiWorkspace(const CuiWorkspace &);
    CuiWorkspace &operator=(const CuiWorkspace &);

    CuiWorkspaceHost *asHost() { return static_cast<CuiWorkspaceHost *>(this); }
    static void reportMissingHook(const char *what);
    static void setOpacityEffectorTarget(UIBaseObject &effector, float opacity);

    bool m_enabled;                                       // +14
    UIPage &m_page;                                       // +18
    std::set<CuiMediator *> m_mediators;                  // +1c
    CuiWorkspaceGlassPane *m_glassPane;                   // +20
    std::vector<IconAnimation> m_iconAnimations;          // +24
    std::map<UIWidget *, CuiMediator *> m_iconMediatorMap;    // +28
    bool m_toggleMediatorsEnabled;                        // +2c
    CuiMediator *m_raiseMediator;                         // +30
    float m_defaultOpacityEnabled;                        // +34
    float m_defaultOpacityDisabled;                       // +38
    UIBaseObject *m_opacityEffectorEnabled;               // +3c
    UIBaseObject *m_opacityEffectorDisabled;              // +40
    bool m_iteratingEnabledStates;                        // +44
    UIWidget *m_glowFocused;                              // +48
    CuiMediator *m_mediatorFocused;                       // +4c

    static CuiWorkspace *ms_gameWorkspace;
};

#endif
