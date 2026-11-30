// SwgCuiHudGround.h -- the ground HUD: SwgCuiHud with the ground conversation UI, the ground window manager and the ground action handler, and the interactive pointer on.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_HUD_SWGCUIHUDGROUND_H
#define SWG_CLIENT_SWGUSERINTERFACE_HUD_SWGCUIHUDGROUND_H

#include "SwgCuiHud.h"

#include <functional>

class SwgCuiHudGround : public SwgCuiHud
{
public:
    // The ground conversation UI (CuiConversation ground flavour): owned, deleted with the HUD.
    class ConversationUi
    {
    public:
        virtual ~ConversationUi() {}
        virtual bool isActive() const = 0;                                          // +0x14
        // places the conversation text over the conversation partner as the camera sees it (the camera is the ground scene's
        // scene ->); true on every path except an inactive conversation, a partner that is gone (the conversation ends) or one for which
        // the partner's vtable +0x74 answers non-zero
        virtual bool updatePosition() = 0;
    };

    struct Hooks
    {
        std::function<ConversationUi *(UIPage &page)> createConversation;
        std::function<WindowManager *(SwgCuiHud &hud)> createWindowManager;         // hud, hud.getWorkspace
        std::function<ActionHandler *(SwgCuiHud &hud)> createActionHandler;
        // UIManager: sends a MouseMove (0x12) at the last mouse coordinates (UIManager +0x28 / +0x2c) through the UI, so the hover follows the
        // moved conversation text
        std::function<void()> resendMouseMove;
    };
    static Hooks &hooks();
    static void resetHooks();

    static const char *getPageName() { return "GroundHUD"; }
    static const char *getTemplateName() { return "templateGroundHUD"; }

    explicit SwgCuiHudGround(UIPage &page);

    virtual void update(float deltaTimeSecs);
    ConversationUi *getConversation() const { return m_conversation; }

protected:
    virtual ~SwgCuiHudGround();

private:
    ConversationUi *m_conversation;                                                  // +1e0
};

#endif
