// CuiConversationMenu.h -- the NPC conversation on the ground HUD: the partner's last words in a text box left of a frame above the partner's head and the response
// buttons (a popup menu) right of it; a response that is picked is sent through CuiConversationManager, Escape ends the conversation.
#ifndef SWG_CLIENT_CUIGAME_DIALOGS_CUICONVERSATIONMENU_H
#define SWG_CLIENT_CUIGAME_DIALOGS_CUICONVERSATIONMENU_H

#include "UIEventCallback.h"
#include "UINotification.h"
#include "UITypes.h"

class UIPage;
class UIPopupMenu;
class UIText;
class UIWidget;
struct UIMessage;

namespace MessageDispatch
{
    class Callback;
}

class CuiConversationMenu : public UIEventCallback, public UINotification
{
public:
    explicit CuiConversationMenu(UIPage &page);
    virtual ~CuiConversationMenu();

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnPopupMenuSelection(UIWidget *context);
    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, UINotification::Code code);

    // puts the frame, text and buttons next to the partner's head; false when the menu is not active, the partner is gone (a Warning, the menu deactivates itself)
    // or not in the world.  `camera` is passed on to the host.
    bool updatePosition(const void *camera);
    void setPresented(bool on);
    void setActive(bool on);
    void rebuildButtons();

    bool isActive() const { return m_active; }
    bool hasPosition() const { return m_hasPosition; }
    bool canSeeTarget() const { return m_canSeeTarget; }
    UIPage *getFrame() const { return m_frame; }
    UIText *getText() const { return m_text; }
    UIPopupMenu *getButtons() const { return m_buttons; }
    const UIFloatPoint &getCurrent() const { return m_current; }
    const UIFloatPoint &getTargetPoint() const { return m_targetPoint; }
    float getLastTime() const { return m_lastTime; }

    // out = (b - a) * t + a per component, evaluated in extended precision and stored as float
    static UIFloatPoint interpolate(const UIFloatPoint &a, const UIFloatPoint &b, float t);

    void onResponsesChanged(const bool &) { m_responsesChanged = true; }
    void onTargetChanged(const bool &) { m_targetChanged = true; }

private:
    CuiConversationMenu(const CuiConversationMenu &);
    CuiConversationMenu &operator=(const CuiConversationMenu &);

    UIPage *m_frame;                          // +8
    UIText *m_text;                           // +0xc
    UIPopupMenu *m_buttons;                   // +0x10
    bool m_active;                            // +0x14
    bool m_responsesChanged;                  // +0x15
    bool m_targetChanged;                     // +0x16
    MessageDispatch::Callback *m_callback;    // +0x18
    UIFloatPoint m_current;                   // +0x1c
    UIFloatPoint m_targetPoint;               // +0x24
    bool m_hasPosition;                       // +0x2c
    float m_lastTime;                         // +0x30
    bool m_canSeeTarget;                      // +0x34
};

#endif
