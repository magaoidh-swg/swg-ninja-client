// ConsentBindings.cpp -- the two ways into CuiConsentManager (cuiGame/overlays) that the window manager and the HUD router reach:
//
//   * the server's ConsentRequestMessage.  SwgCuiHudWindowManager::receiveMessage (the branch of "ConsentRequestMessage", connected by its activate): the
//     message is unpacked (a ProsePackage question and the request id), the question is translated into text (ProsePackageManagerClient::appendTranslation)
//     and text and id are handed to CuiConsentManager::showConsentWindow with clientOnly false -- the window answers the server (CuiConsent::respond:
//     ConsentResponseMessage through GameNetwork::send, the player's network id and the request id).  The window manager of the image forwards the message to
//     SwgCuiToolbarHost::Services::handleHudMessage (the follow-up is a window of another part of the client); this file chains the follow-up in front of it.
//   * the HUD action "askconsent" (SwgCuiHudAction::performAction, the branch of the static string = "askconsent"): a debug action that opens a
//     consent window with an empty question and no callback (CuiConsentManager::askLocalConsent; is the empty static Unicode string
// the route answers true.
//
// The HUD binds its own router and message hook (GroundHudBindings::install), so the routes wrap them after it has run (ClientScreenHosts::installAfterGame), like the commerce
// routes.
#include "ScreenHostsInternal.h"

#include "Archive.h"
#include "CuiConsentManager.h"
#include "Message.h"
#include "ProsePackage.h"
#include "ProsePackageManagerClient.h"
#include "SurveyConsentMessages.h"
#include "SwgCuiToolbarHost.h"

#include <cstring>
#include <functional>
#include <string>

namespace
{
    bool s_wrapped = false;
    std::function<bool(const MessageDispatch::MessageBase &)> s_previousMessage;
    std::function<bool(const std::string &, const Unicode::String &, SwgCuiHud *, SwgCuiHudWindowManager *)> s_previousRoute;

    // the ProsePackage the message carries (NetProsePackage: the wire struct of the commerce messages; ProsePackage with the fields Archive::get reads: the
    // StringId is table and text only -- the transmitted index is discarded --, the three participants, the digits and the grammar flag)
    ProsePackage toProsePackage(const NetProsePackage &net)
    {
        ProsePackage prose(net.complexGrammar != 0);
        prose.stringId = StringId(net.stringId.table, net.stringId.text);
        ProsePackage::Participant *const participants[3] = { &prose.actor, &prose.target, &prose.other };
        const NetProseParticipant *const sources[3] = { &net.actor, &net.target, &net.other };
        for (int i = 0; i < 3; ++i)
        {
            participants[i]->id = NetworkId(sources[i]->id);
            participants[i]->stringId = StringId(sources[i]->stringId.table, sources[i]->stringId.text);
            participants[i]->str = sources[i]->text;
        }
        prose.digitInteger = net.digitInteger;
        std::memcpy(&prose.digitFloat, &net.digitFloatBits, sizeof(prose.digitFloat));       // the wire carries a raw dword
        return prose;
    }

    // the ConsentRequestMessage branch (= showConsentWindow(text, id, 0))
    bool handleConsentRequest(const MessageDispatch::MessageBase &message)
    {
        if (!message.isType("ConsentRequestMessage"))
            return false;
        typedef MessageDispatch::Message<Archive::ByteStream> PayloadMessage;
        const PayloadMessage *const payload = dynamic_cast<const PayloadMessage *>(&message);
        if (!payload)
            return true;
        Archive::ReadIterator ri = payload->getValue().begin();
        const ConsentRequestMessage request(ri);
        Unicode::String text;
        ProsePackageManagerClient::appendTranslation(toProsePackage(request.getQuestion()), text);        // its answer is not read
        CuiConsentManager::showConsentWindow(text, request.getId(), false);
        return true;
    }

    // the "askconsent" branch
    bool routeAskConsent(const std::string &id)
    {
        if (id != "askconsent")
            return false;
        CuiConsentManager::askLocalConsent(Unicode::String(), nullptr);
        return true;
    }
}

void ScreenHostsInternal::installConsentRoutes()
{
    if (s_wrapped)
        return;
    SwgCuiToolbarHost::Services &services = SwgCuiToolbarHost::services();
    s_previousMessage = services.handleHudMessage;
    s_previousRoute = services.routeAction;
    s_wrapped = true;
    services.handleHudMessage = [](const MessageDispatch::MessageBase &message) -> bool
    {
        if (handleConsentRequest(message))
            return true;
        return s_previousMessage ? s_previousMessage(message) : false;
    };
    services.routeAction = [](const std::string &id, const Unicode::String &params, SwgCuiHud *hud, SwgCuiHudWindowManager *windowManager) -> bool
    {
        if (routeAskConsent(id))
            return true;
        return s_previousRoute ? s_previousRoute(id, params, hud, windowManager) : false;
    };
}

void ScreenHostsInternal::removeConsentRoutes()
{
    if (!s_wrapped)
        return;
    SwgCuiToolbarHost::Services &services = SwgCuiToolbarHost::services();
    services.handleHudMessage = s_previousMessage;
    services.routeAction = s_previousRoute;
    s_previousMessage = nullptr;
    s_previousRoute = nullptr;
    s_wrapped = false;
}

bool ScreenHostsInternal::isConsentRoutesInstalled() { return s_wrapped; }

bool ScreenHostsInternal::handleConsentRequestMessage(const MessageDispatch::MessageBase &message) { return handleConsentRequest(message); }

bool ScreenHostsInternal::routeConsentAction(const std::string &id) { return routeAskConsent(id); }
