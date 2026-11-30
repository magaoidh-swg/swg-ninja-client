// SwgCuiHudGround.cpp -- see SwgCuiHudGround.h.
#include "SwgCuiHudGround.h"

namespace
{
    SwgCuiHudGround::Hooks s_hooks;
}

SwgCuiHudGround::Hooks &SwgCuiHudGround::hooks() { return s_hooks; }
void SwgCuiHudGround::resetHooks() { s_hooks = Hooks(); }

SwgCuiHudGround::SwgCuiHudGround(UIPage &page)
: SwgCuiHud(page), m_conversation(nullptr)
{
    if (s_hooks.createConversation)
        m_conversation = s_hooks.createConversation(page);
    else
        SwgCuiHudServices::unimplemented("SwgCuiHudGround: the ground conversation UI");
    if (s_hooks.createWindowManager)
        setWindowManager(s_hooks.createWindowManager(*this));
    else
        SwgCuiHudServices::unimplemented("SwgCuiHudGround: SwgCuiHudWindowManagerGround (createWindowManager hook not installed)");
    if (s_hooks.createActionHandler)
        setActionHandler(s_hooks.createActionHandler(*this));
    else
        SwgCuiHudServices::unimplemented("SwgCuiHudGround: SwgCuiHudActionGround (createActionHandler hook not installed)");
    // ConfigClientGame: the "ClientGame" / "hudDisabled" key (default false)
    const SwgCuiHudServices::Services &services = SwgCuiHudServices::services();
    if (!services.getHudDisabled)
        SwgCuiHudServices::unimplemented("SwgCuiHudGround: ConfigClientGame hudDisabled: getHudDisabled is not installed, the config default (false) is used");
    const bool hudDisabled = services.getHudDisabled && services.getHudDisabled();
    setInteractive(!hudDisabled);
}

SwgCuiHudGround::~SwgCuiHudGround()
{
    delete m_conversation;                                                          // vtable +0x7c (deleting destructor)
    m_conversation = nullptr;
}

void SwgCuiHudGround::update(float deltaTimeSecs)
{
    SwgCuiHud::update(deltaTimeSecs);
    if (m_conversation && m_conversation->isActive() && m_conversation->updatePosition())
    {
        if (s_hooks.resendMouseMove)
            s_hooks.resendMouseMove();                                              // UIManager
        else
            SwgCuiHudServices::unimplemented("SwgCuiHudGround::update: UIManager (the MouseMove resent after the conversation text moved)");
    }
}
