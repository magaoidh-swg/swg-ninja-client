// ImageDesignerRoutes.cpp -- the two HUD actions the server's ImageDesignStart message (controller message 0x23a) performs.
//
// PlayerCreatureController::handleMessage builds the text "<id> <terminal id> <holo emote or none>" and runs the action "imageDesignerDesigner" (the player is the designer:
// the first id is the recipient's) or "imageDesignerRecipient" (the player is the recipient: the first id is the designer's) through CuiActionManager::performAction /
// PlayerMessageBindings::performUiAction -> CuiManagersHost.  SwgCuiHudAction::performAction registers both ids but the reconstructed router has no route for them (its fall-through reports
// "registered but not reconstructed"); this file supplies them.  The two branches of the HUD router (the static ids of the
// action table):
//   * Unicode::tokenize splits the parameter at white space; anything but exactly three tokens does nothing
//   * the first two tokens become NetworkIds, the third stays a narrow string
//   * "imageDesignerDesigner": CuiMediatorFactory::activateInWorkspace("WS_ImageDesignerDesigner", false, true);
//     when the window exists setTerminal(second id), setCurrentHoloemote(third) unless it equals "none",
//     setRecipient(first id)
//   * "imageDesignerRecipient": the same with "WS_ImageDesignerRecipient", setTerminal, setCurrentHoloemote,
//     setDesigner(first id)
//   * the route answers true after the token cleanup, with or without the window.
// The HUD binds its router (GroundHudBindings::install), so the route wraps it after it has run (ClientScreenHosts::installAfterGame), like the consent and commerce routes.
//
#include "ScreenHostsInternal.h"

#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "NetworkId.h"
#include "SwgCuiImageDesignerDesigner.h"
#include "SwgCuiImageDesignerRecipient.h"
#include "SwgCuiToolbarHost.h"
#include "UnicodeUtils.h"

#include <functional>
#include <string>

namespace
{
    const char *const cs_designer = "WS_ImageDesignerDesigner";
    const char *const cs_recipient = "WS_ImageDesignerRecipient";

    bool s_wrapped = false;
    std::function<bool(const std::string &, const Unicode::String &, SwgCuiHud *, SwgCuiHudWindowManager *)> s_previousRoute;

    // the two branches
    bool routeImageDesigner(const std::string &id, const Unicode::String &params)
    {
        const bool designerRoute = id == "imageDesignerDesigner";
        if (!designerRoute && id != "imageDesignerRecipient")
            return false;

        Unicode::UnicodeStringVector tokens;
        Unicode::tokenize(params, tokens, nullptr, nullptr);
        if (tokens.size() != 3)
            return true;

        const NetworkId first(Unicode::wideToNarrow(tokens[0]));
        const NetworkId terminal(Unicode::wideToNarrow(tokens[1]));
        const std::string holoEmote = Unicode::wideToNarrow(tokens[2]);
        const bool hasHoloEmote = holoEmote != "none";                                               // against

        if (designerRoute)
        {
            if (SwgCuiImageDesignerDesigner *const designer = dynamic_cast<SwgCuiImageDesignerDesigner *>(CuiMediatorFactory::activateInWorkspace(cs_designer, false, true)))
            {
                designer->setTerminal(terminal);
                if (hasHoloEmote)
                    designer->setCurrentHoloemote(holoEmote);
                designer->setRecipient(first);                                                       // runs the page setup
            }
        }
        else if (SwgCuiImageDesignerRecipient *const recipient = dynamic_cast<SwgCuiImageDesignerRecipient *>(CuiMediatorFactory::activateInWorkspace(cs_recipient, false, true)))
        {
            recipient->setTerminal(terminal);
            if (hasHoloEmote)
                recipient->setCurrentHoloemote(holoEmote);
            recipient->setDesigner(first);
        }
        return true;
    }
}

void ScreenHostsInternal::installImageDesignerRoutes()
{
    if (s_wrapped)
        return;
    SwgCuiToolbarHost::Services &services = SwgCuiToolbarHost::services();
    s_previousRoute = services.routeAction;
    s_wrapped = true;
    services.routeAction = [](const std::string &id, const Unicode::String &params, SwgCuiHud *hud, SwgCuiHudWindowManager *windowManager) -> bool
    {
        if (routeImageDesigner(id, params))
            return true;
        return s_previousRoute ? s_previousRoute(id, params, hud, windowManager) : false;
    };
}

void ScreenHostsInternal::removeImageDesignerRoutes()
{
    if (!s_wrapped)
        return;
    SwgCuiToolbarHost::services().routeAction = s_previousRoute;
    s_previousRoute = nullptr;
    s_wrapped = false;
}

bool ScreenHostsInternal::isImageDesignerRoutesInstalled() { return s_wrapped; }

bool ScreenHostsInternal::routeImageDesignerAction(const std::string &id, const Unicode::String &params) { return routeImageDesigner(id, params); }
