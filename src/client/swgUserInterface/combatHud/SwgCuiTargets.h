// SwgCuiTargets.h -- the target window: the status screen (name, health / action / mind bars) of the creature the player looks at, with the collapse / expand
// buttons of the combat queue and a workspace icon ("TargetsIcon").
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_SWGCUITARGETS_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_SWGCUITARGETS_H

#include "CombatHudHost.h"
#include "CuiMediator.h"
#include "UIEventCallback.h"

class CuiWorkspaceIcon;
class UIButton;
class UIPage;

class SwgCuiTargets : public CuiMediator, public UIEventCallback
{
public:
    // SwgCuiTargets::SwgCuiTargetsAction: a CuiAction that is never registered with the action manager and handles nothing
    class SwgCuiTargetsAction : public CombatHud::Action
    {
    public:
        explicit SwgCuiTargetsAction(SwgCuiTargets &owner) : m_owner(owner) {}
        virtual bool performAction(const std::string &, const Unicode::String &) { return false; }
        SwgCuiTargets &getOwner() const { return m_owner; }

    private:
        SwgCuiTargets &m_owner;                    // +4
    };

    static const char *const ActionCollapse;       // "combatQueueCollapse"
    static const char *const ActionExpand;         // "combatQueueExpand"

    explicit SwgCuiTargets(UIPage &page);

    // UIEventCallback
    virtual void OnButtonPressed(UIWidget *context);

    UIButton *getButtonCollapse() const { return m_buttonCollapse; }
    UIButton *getButtonExpand() const { return m_buttonExpand; }
    UIPage *getPageToggle() const { return m_pageToggle; }
    CombatHud::TargetStatusPanel *getStatusPanel() const { return m_status; }
    CuiWorkspaceIcon *getWorkspaceIcon() const { return m_workspaceIcon; }
    SwgCuiTargetsAction *getAction() const { return m_action; }
    bool getIsSpace() const { return m_isSpace; }

protected:
    virtual ~SwgCuiTargets();

    virtual void performActivate();
    virtual void performDeactivate();

public:
    virtual void update(float deltaTimeSecs);

private:
    SwgCuiTargets();
    SwgCuiTargets(const SwgCuiTargets &);
    SwgCuiTargets &operator=(const SwgCuiTargets &);

    SwgCuiTargetsAction *m_action;                 // +88
    CombatHud::TargetStatusPanel *m_status;        // +8c (the original keeps the panel's CuiMediator; fetch() in the constructor, release() in the destructor)
    UIButton *m_buttonCollapse;                    // +90
    UIButton *m_buttonExpand;                      // +94
    UIPage *m_pageToggle;                          // +98
    bool m_isSpace;                                // +9c
    CuiWorkspaceIcon *m_workspaceIcon;             // the icon (owned by the workspace once added; kept for the tests)
};

#endif
