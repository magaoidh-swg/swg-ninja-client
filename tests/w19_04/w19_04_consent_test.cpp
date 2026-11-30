// w19_04_consent_test -- the consent windows.
//
// CuiConsentManager (askLocalConsent, showConsentWindow, setWindowAtPlacement, handleResponse, dismissLocalConsentRequest) with the
// real CuiConsent windows copied from a "/PDA.Consent" page into the game workspace, and the two ways the client reaches it besides the group invitation (which
// has its own test, w19_04_group_consent_test): the server's ConsentRequestMessage (SwgCuiHudWindowManager, bound by ScreenHostsInternal::installConsentRoutes)
// and the HUD action "askconsent".  The expectations are derived by hand (the placement arithmetic (placement % 10 + 5) * 20, the
// lowest free placement, which maps an answer or a dismissal leaves entries in), not from the code under test.  Core3 has no packet for these messages, so the bytes of the
// request and of the response are written by W1904 in the archive layout of the message members.  No assets: the page tree is built from text.
#include "TestHarness.h"
#include "ChatTestSupport.h"
#include "W1904Support.h"
#include "../cuiOverlays/TestHostBase.h"

#include "CuiConsent.h"
#include "CuiConsentManager.h"
#include "CuiMediator.h"
#include "CuiMediatorHost.h"
#include "CuiOverlayHost.h"
#include "CuiStringVariablesData.h"
#include "CuiWorkspace.h"
#include "Emitter.h"
#include "Fatal.h"
#include "GameMessageEnvelope.h"
#include "PerThreadData.h"
#include "ProsePackage.h"
#include "ProsePackageArchive.h"
#include "ProsePackageManagerClient.h"
#include "ScreenHostsInternal.h"
#include "SurveyConsentMessages.h"
#include "SwgCuiToolbarHost.h"
#include "UIButton.h"
#include "UIText.h"

#include <cstdio>
#include <string>
#include <vector>

using W1904::FakeWorkspace;
using W1904::N;
using W1904::PlacementCall;
using W1904::W;

namespace
{
    // ---- the callback of a local request ------------------------------------------------------------------------------------------------------------------------------
    struct Answer
    {
        int id;
        bool response;
    };
    std::vector<Answer> g_answers;
    void onAnswer(int id, bool response)
    {
        Answer a = { id, response };
        g_answers.push_back(a);
    }

    // ---- the overlay host: the answers a server request sends --------------------------------------------------------------------------------------------------------
    struct SentResponse
    {
        int64_t playerId;
        int32_t id;
        bool accepted;
    };
    class RecordingOverlayHost : public CuiOverlay::TestHostBase
    {
    public:
        CuiOverlay::ObjectHandle getPlayer() override { return &player; }
        bool describe(CuiOverlay::ObjectHandle, CuiOverlay::ObjectInfo &info) override
        {
            info.id = 4242;
            return true;
        }
        void sendConsentResponse(int64_t playerId, int32_t consentId, bool accepted) override
        {
            SentResponse r = { playerId, consentId, accepted };
            sent.push_back(r);
        }
        void sendConsentResponseLocal(int32_t consentId, bool accepted) override { CuiConsentManager::handleResponse(consentId, accepted); }   // the default host's body
        std::vector<SentResponse> sent;
        int player = 0;
    };

    // ---- the prose manager's seams: %TU is the target, %SU the source, %DI the integer ---------------------------------------------------------------------------------
    class ProseHost : public ProsePackageManagerClient::Host
    {
    public:
        virtual void *getObjectById(const NetworkId &) { return nullptr; }
        virtual bool getRawMessage(const StringId &, void *, void *, Unicode::String &) { return false; }
        virtual Unicode::String process(const Unicode::String &raw, const CuiStringVariablesData &variables)
        {
            std::string text = N(raw);
            const struct { const char *token; std::string value; } repl[3] = { { "%TU", N(variables.targetName) }, { "%SU", N(variables.sourceName) }, { "%DI", std::to_string(variables.digit_i) } };
            for (int i = 0; i < 3; ++i)
                for (size_t p = text.find(repl[i].token); p != std::string::npos; p = text.find(repl[i].token, p + repl[i].value.size()))
                    text.replace(p, 3, repl[i].value);
            return W(text);
        }
    };

    UIPoint locationOf(CuiConsent *window) { return window->getPage().GetLocation(); }

    // GameNetwork's hand over of a received message: the envelope with the type crc after the operand count
    void deliver(const std::vector<uint8_t> &bytes, bool expectHandled)
    {
        Archive::ByteStream stream(bytes.data(), bytes.size());
        const uint32_t type = static_cast<uint32_t>(bytes[2]) | (static_cast<uint32_t>(bytes[3]) << 8) | (static_cast<uint32_t>(bytes[4]) << 16) | (static_cast<uint32_t>(bytes[5]) << 24);
        const GameMessageEnvelope envelope(type, stream);
        const bool handled = ScreenHostsInternal::handleConsentRequestMessage(envelope);
        CHECK_EQ(handled, expectHandled);
    }

    // =========================================================================================================================================================== 1
    void testManagerOnAFakeWorkspace(UIPage &tree)
    {
        std::printf("-- CuiConsentManager on a recording workspace: ids, placements, answers, dismissals\n");
        UIPage *const workspacePage = dynamic_cast<UIPage *>(tree.GetObjectFromPath("Workspace"));
        CHECK(workspacePage != nullptr);
        if (!workspacePage)
            return;
        FakeWorkspace workspace(*workspacePage);
        CuiMediatorHost::services().getGameWorkspace = [&workspace]() -> CuiWorkspaceHost * { return &workspace; };
        CuiConsentManager::resetForTest();
        g_answers.clear();

        // the first request: id 0, a window for the client only, placed at the placement 0 = (100, 100), the page's size
        const int first = CuiConsentManager::askLocalConsent(W("Join the group?"), &onAnswer);
        CHECK_EQ(first, 0);
        CHECK_EQ(CuiConsentManager::getNextId(), 1);
        CuiConsent *const window0 = CuiConsentManager::findWindow(0);
        CHECK(window0 != nullptr);
        if (!window0)
            return;
        CHECK_EQ(window0->getId(), 0);
        CHECK(window0->getClientOnly());
        CHECK(window0->isActive());
        CHECK(window0->isStickyVisible() && window0->isEnabled());
        CHECK(workspace.hasMediator(*window0));
        CHECK_EQ(N(window0->getQuestionText()->GetText()), std::string("Join the group?"));
        CHECK(window0->getPage().GetParent() == &workspace.getPage());              // copied into the workspace's page (CuiConsent::createInto)
        CHECK_EQ(CuiConsentManager::getConsentCount(), static_cast<size_t>(1));
        CHECK_EQ(CuiConsentManager::getWidgetCount(), static_cast<size_t>(1));
        CHECK_EQ(CuiConsentManager::getPlacementCount(), static_cast<size_t>(1));
        CHECK_EQ(workspace.placements.size(), static_cast<size_t>(1));
        if (!workspace.placements.empty())
        {
            const PlacementCall &p = workspace.placements.back();
            CHECK(p.rect == UIRect(100, 100, 400, 220));                           // (0 % 10 + 5) * 20 = 100, the page is 300 x 120
            CHECK(!p.squash);
        }

        // the second one: id 1, placement 1 = (120, 120)
        CHECK_EQ(CuiConsentManager::askLocalConsent(W("Second?"), &onAnswer), 1);
        CuiConsent *const window1 = CuiConsentManager::findWindow(1);
        CHECK(window1 != nullptr);
        if (workspace.placements.size() == 2)
            CHECK(workspace.placements[1].rect == UIRect(120, 120, 420, 240));
        CHECK_EQ(CuiConsentManager::getPlacementCount(), static_cast<size_t>(2));

        // the player presses Yes on the first: the callback gets (0, true), its entries leave all three maps, the window closes
        window0->OnButtonPressed(window0->getYesButton());
        CHECK_EQ(g_answers.size(), static_cast<size_t>(1));
        if (g_answers.size() == 1)
            CHECK(g_answers[0].id == 0 && g_answers[0].response);
        CHECK(!window0->isActive());
        CHECK(window0->getResponseSent());
        CHECK(CuiConsentManager::findWindow(0) == nullptr);
        CHECK_EQ(CuiConsentManager::getConsentCount(), static_cast<size_t>(1));
        CHECK_EQ(CuiConsentManager::getPlacementCount(), static_cast<size_t>(1));      // the placement 0 is free again
        // the window the player closes after answering sends nothing more (tests the response flag)
        window0->close();
        CHECK_EQ(g_answers.size(), static_cast<size_t>(1));

        // the third request takes the LOWEST free placement (0), id 2
        CHECK_EQ(CuiConsentManager::askLocalConsent(W("Third?"), &onAnswer), 2);
        if (workspace.placements.size() == 3)
            CHECK(workspace.placements[2].rect == UIRect(100, 100, 400, 220));
        CuiConsent *const window2 = CuiConsentManager::findWindow(2);
        CHECK(window2 != nullptr);

        // dismissLocalConsentRequest(1) (what the group manager does with a stale invitation): the window deactivates, its callback is dropped without being called, and the
        // placement map KEEPS its entry (does not touch it)
        CuiConsentManager::dismissLocalConsentRequest(1);
        CHECK(window1 && !window1->isActive());
        CHECK(CuiConsentManager::findWindow(1) == nullptr);
        CHECK_EQ(g_answers.size(), static_cast<size_t>(1));
        CHECK_EQ(CuiConsentManager::getConsentCount(), static_cast<size_t>(1));
        CHECK_EQ(CuiConsentManager::getPlacementCount(), static_cast<size_t>(2));
        // a dismissal of an unknown id does nothing; an answer for it neither
        CuiConsentManager::dismissLocalConsentRequest(77);
        CuiConsentManager::handleResponse(77, true);
        CHECK_EQ(g_answers.size(), static_cast<size_t>(1));
        // the answer of the dismissed request finds no callback
        CuiConsentManager::handleResponse(1, true);
        CHECK_EQ(g_answers.size(), static_cast<size_t>(1));

        // the fourth request: the placements 0 (window 2) and 1 (the dismissed window, never released) are taken: placement 2
        CHECK_EQ(CuiConsentManager::askLocalConsent(W("Fourth?"), &onAnswer), 3);
        if (workspace.placements.size() == 4)
            CHECK(workspace.placements[3].rect == UIRect(140, 140, 440, 260));

        // No on the third: (2, false); the window's close button (the X) on the fourth declines: (3, false)
        window2->OnButtonPressed(window2->getNoButton());
        CuiConsent *const window3 = CuiConsentManager::findWindow(3);
        CHECK(window3 != nullptr);
        if (window3)
            window3->close();                                                      // no answer yet -> respond(false)
        CHECK_EQ(g_answers.size(), static_cast<size_t>(3));
        if (g_answers.size() == 3)
            CHECK(g_answers[1].id == 2 && !g_answers[1].response && g_answers[2].id == 3 && !g_answers[2].response);

        // a request without a callback: the answer removes the entries and calls nobody
        const int silent = CuiConsentManager::askLocalConsent(Unicode::String(), nullptr);
        CHECK_EQ(silent, 4);
        CuiConsent *const windowS = CuiConsentManager::findWindow(silent);
        CHECK(windowS != nullptr);
        const size_t widgetsBefore = CuiConsentManager::getWidgetCount();
        if (windowS)
            windowS->OnButtonPressed(windowS->getYesButton());
        CHECK_EQ(CuiConsentManager::getWidgetCount(), widgetsBefore - 1);
        CHECK_EQ(g_answers.size(), static_cast<size_t>(3));

        // the placement number wraps at ten: the eleventh open window is at (100, 100) again
        workspace.placements.clear();
        CuiConsentManager::resetForTest();
        for (int i = 0; i < 11; ++i)
            CuiConsentManager::askLocalConsent(Unicode::String(), nullptr);
        CHECK_EQ(workspace.placements.size(), static_cast<size_t>(11));
        if (workspace.placements.size() == 11)
        {
            for (int i = 0; i < 10; ++i)
                CHECK(workspace.placements[static_cast<size_t>(i)].rect.Location() == UIPoint(100 + 20 * i, 100 + 20 * i));
            CHECK(workspace.placements[10].rect.Location() == UIPoint(100, 100));  // placement 10 % 10 = 0
        }

        // no game workspace (the original returns before creating anything): the id is used and the callback is registered, no window is shown
        CuiMediatorHost::services().getGameWorkspace = []() -> CuiWorkspaceHost * { return nullptr; };
        CuiConsentManager::resetForTest();
        CHECK_EQ(CuiConsentManager::askLocalConsent(W("nobody to show it"), &onAnswer), 0);
        CHECK_EQ(CuiConsentManager::getWidgetCount(), static_cast<size_t>(0));
        CHECK_EQ(CuiConsentManager::getConsentCount(), static_cast<size_t>(1));
        CuiConsentManager::resetForTest();
        CuiMediatorHost::services().getGameWorkspace = nullptr;
    }

    // =========================================================================================================================================================== 2
    void testRealWorkspaceAndTheServerRequest(UIPage &tree)
    {
        std::printf("-- the server's ConsentRequestMessage -> showConsentWindow, in the real CuiWorkspace; the answer goes to the server\n");
        UIPage *const workspacePage = dynamic_cast<UIPage *>(tree.GetObjectFromPath("Workspace"));
        CHECK(workspacePage != nullptr);
        if (!workspacePage)
            return;
        CuiWorkspace workspace(*workspacePage, false);
        CuiWorkspace::setGameWorkspace(&workspace);
        CuiWorkspace::installHostBridge();
        CuiConsentManager::resetForTest();

        RecordingOverlayHost host;
        CuiOverlay::CuiOverlayHost::set(&host);
        ProseHost prose;
        ProsePackageManagerClient::setHost(&prose);

        // a message of another type is not the consent route's
        deliver(W1904::consentResponse(1, 1, true), false);
        CHECK_EQ(CuiConsentManager::getWidgetCount(), static_cast<size_t>(0));

        // the question: "ui_consent:ask_prose" = "%TU asks you for %DI credits", the target participant carries the name
        W1904::ProseSpec spec;
        spec.table = "ui_consent";
        spec.text = "ask_prose";
        spec.targetId = 900;
        spec.targetStr = "Tester Bria";
        spec.digitInteger = 250;
        deliver(W1904::consentRequest(spec, 31), true);
        CHECK_EQ(CuiConsentManager::getWidgetCount(), static_cast<size_t>(1));
        CHECK_EQ(CuiConsentManager::getConsentCount(), static_cast<size_t>(0));        // a request of the server has no local callback
        CHECK_EQ(CuiConsentManager::getPlacementCount(), static_cast<size_t>(1));
        CHECK_EQ(CuiConsentManager::getNextId(), 0);                                    // and uses the server's id, not the manager's counter
        CuiConsent *const window = CuiConsentManager::findWindow(31);
        CHECK(window != nullptr);
        if (!window)
            return;
        CHECK_EQ(window->getId(), 31);
        CHECK(!window->getClientOnly());
        CHECK(window->isActive() && window->isStickyVisible() && window->isEnabled() && window->getPage().IsVisible());
        CHECK(workspace.getMediators().count(window) == 1);
        CHECK_EQ(N(window->getQuestionText()->GetText()), std::string("Tester Bria asks you for 250 credits"));
        // the message's question is the archive's ProsePackage: reading the same bytes with Archive::get and translating gives the same text, and its fields are the
        // ones the writer put in
        {
            const std::vector<uint8_t> bytes = W1904::consentRequest(spec, 31);
            Archive::ByteStream stream(bytes.data() + 6, bytes.size() - 6);              // after the operand count and the crc
            Archive::ReadIterator ri = stream.begin();
            ProsePackage wire;
            Archive::get(ri, wire);
            CHECK(wire.stringId == StringId("ui_consent", "ask_prose"));
            CHECK(wire.target.id.getValue() == 900 && N(wire.target.str) == "Tester Bria" && wire.digitInteger == 250 && !wire.complexGrammar);
            Unicode::String viaArchive;
            ProsePackageManagerClient::appendTranslation(wire, viaArchive);
            CHECK_EQ(N(viaArchive), N(window->getQuestionText()->GetText()));
            CHECK_EQ(ri.getSize(), static_cast<size_t>(4));                              // only the request id is left
        }
        CHECK(window->getContainingWorkspace() == &workspace);
        // the real workspace placed the page near (100, 100) (the edge attraction may move it by less than the threshold)
        CHECK(locationOf(window).x >= 100 - CuiWorkspace::EdgeAttractionThreshold && locationOf(window).x <= 100 + CuiWorkspace::EdgeAttractionThreshold);

        // Yes: ConsentResponseMessage(player id, 31, true) to the server (the host's sendConsentResponse is GameNetwork::send of the response message), nothing local
        window->OnButtonPressed(window->getYesButton());
        CHECK_EQ(host.sent.size(), static_cast<size_t>(1));
        if (host.sent.size() == 1)
            CHECK(host.sent[0].playerId == 4242 && host.sent[0].id == 31 && host.sent[0].accepted);
        CHECK(!window->isActive());
        // the server's windows stay in the manager's maps (the original removes entries only for local requests)
        CHECK_EQ(CuiConsentManager::getWidgetCount(), static_cast<size_t>(1));
        // what the default host puts on the wire for that answer (CuiOverlayHost::sendConsentResponse: ConsentResponseMessage(player, id, answer), GameNetwork::send reliable) is
        // the response layout of the original, as W1904 writes it independently
        {
            const ConsentResponseMessage message(4242, 31, true);
            const Archive::ByteStream packed = message.pack();
            const std::vector<uint8_t> packedBytes(packed.getBuffer(), packed.getBuffer() + packed.getSize());
            CHECK(packedBytes == W1904::consentResponse(4242, 31, true));
        }

        // a second request is declined by closing the window: (id, false)
        W1904::ProseSpec second;
        second.table = "ui_consent";
        second.text = "ask_prose";
        second.targetStr = "Han";
        second.digitInteger = 3;
        deliver(W1904::consentRequest(second, 32), true);
        CuiConsent *const window2 = CuiConsentManager::findWindow(32);
        CHECK(window2 != nullptr);
        if (window2)
        {
            CHECK_EQ(N(window2->getQuestionText()->GetText()), std::string("Han asks you for 3 credits"));
            CHECK(window2 != window);
            window2->close();
            CHECK_EQ(host.sent.size(), static_cast<size_t>(2));
            if (host.sent.size() == 2)
                CHECK(host.sent[1].id == 32 && !host.sent[1].accepted);
        }

        ProsePackageManagerClient::setHost(nullptr);
        CuiOverlay::CuiOverlayHost::set(nullptr);
        CuiWorkspace::setGameWorkspace(nullptr);
        CuiMediatorHost::services().getGameWorkspace = nullptr;
        CuiConsentManager::resetForTest();
    }

    // =========================================================================================================================================================== 3
    int g_previousMessages = 0;
    int g_previousRoutes = 0;

    void testHudRoutes(UIPage &tree)
    {
        std::printf("-- the HUD hooks: ConsentRequestMessage and \"askconsent\" are chained in front of whatever the HUD bound\n");
        UIPage *const workspacePage = dynamic_cast<UIPage *>(tree.GetObjectFromPath("Workspace"));
        CHECK(workspacePage != nullptr);
        if (!workspacePage)
            return;
        CuiWorkspace workspace(*workspacePage, false);
        CuiWorkspace::setGameWorkspace(&workspace);
        CuiWorkspace::installHostBridge();
        CuiConsentManager::resetForTest();
        RecordingOverlayHost host;
        CuiOverlay::CuiOverlayHost::set(&host);
        ProseHost prose;
        ProsePackageManagerClient::setHost(&prose);

        SwgCuiToolbarHost::Services &services = SwgCuiToolbarHost::services();
        const std::function<bool(const MessageDispatch::MessageBase &)> savedMessage = services.handleHudMessage;
        const std::function<bool(const std::string &, const Unicode::String &, SwgCuiHud *, SwgCuiHudWindowManager *)> savedRoute = services.routeAction;
        services.handleHudMessage = [](const MessageDispatch::MessageBase &) -> bool { ++g_previousMessages; return true; };
        services.routeAction = [](const std::string &id, const Unicode::String &, SwgCuiHud *, SwgCuiHudWindowManager *) -> bool { ++g_previousRoutes; return id == "getSample"; };

        CHECK(!ScreenHostsInternal::isConsentRoutesInstalled());
        ScreenHostsInternal::installConsentRoutes();
        CHECK(ScreenHostsInternal::isConsentRoutesInstalled());
        ScreenHostsInternal::installConsentRoutes();                              // idempotent: the hooks are not wrapped twice

        // the message hook: the consent request is ours (the previous hook is not asked), any other message goes on to it
        {
            W1904::ProseSpec spec;
            spec.table = "ui_consent";
            spec.text = "ask_prose";
            spec.targetStr = "Leia";
            spec.digitInteger = 5;
            const std::vector<uint8_t> bytes = W1904::consentRequest(spec, 7);
            Archive::ByteStream stream(bytes.data(), bytes.size());
            const GameMessageEnvelope envelope(0x99DCB094u, stream);
            CHECK(services.handleHudMessage(envelope));
            CHECK_EQ(g_previousMessages, 0);
            CuiConsent *const window = CuiConsentManager::findWindow(7);
            CHECK(window != nullptr);
            if (window)
                CHECK_EQ(N(window->getQuestionText()->GetText()), std::string("Leia asks you for 5 credits"));

            const std::vector<uint8_t> other = W1904::consentResponse(1, 2, false);
            Archive::ByteStream otherStream(other.data(), other.size());
            const GameMessageEnvelope otherEnvelope(0x6FC16AE8u, otherStream);
            CHECK(services.handleHudMessage(otherEnvelope));
            CHECK_EQ(g_previousMessages, 1);
        }

        // the route: "askconsent" opens an empty local request (id 0, no callback) and answers true; the other routes are the previous router's
        {
            const size_t widgets = CuiConsentManager::getWidgetCount();
            CHECK(ScreenHostsInternal::routeConsentAction("askconsent"));
            CHECK(!ScreenHostsInternal::routeConsentAction("getSample"));
            CHECK(services.routeAction("askconsent", Unicode::String(), nullptr, nullptr));
            CHECK_EQ(g_previousRoutes, 0);
            CHECK_EQ(CuiConsentManager::getWidgetCount(), widgets + 2);       // one window for each of the two calls
            CHECK_EQ(CuiConsentManager::getNextId(), 2);
            CuiConsent *const asked = CuiConsentManager::findWindow(0);
            CHECK(asked != nullptr);
            if (asked)
            {
                CHECK(N(asked->getQuestionText()->GetText()).empty());
                CHECK(asked->getClientOnly());
                asked->OnButtonPressed(asked->getNoButton());                    // no callback: nobody is called
            }
            CHECK(services.routeAction("getSample", Unicode::String(), nullptr, nullptr));
            CHECK_EQ(g_previousRoutes, 1);
            CHECK(!services.routeAction("somethingElse", Unicode::String(), nullptr, nullptr));
            CHECK_EQ(g_previousRoutes, 2);
        }

        ScreenHostsInternal::removeConsentRoutes();
        CHECK(!ScreenHostsInternal::isConsentRoutesInstalled());
        CHECK(!services.routeAction("askconsent", Unicode::String(), nullptr, nullptr));    // the previous router answers
        services.handleHudMessage = savedMessage;
        services.routeAction = savedRoute;
        ProsePackageManagerClient::setHost(nullptr);
        CuiOverlay::CuiOverlayHost::set(nullptr);
        CuiWorkspace::setGameWorkspace(nullptr);
        CuiMediatorHost::services().getGameWorkspace = nullptr;
        CuiConsentManager::resetForTest();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    FoundationDebug::setReportSink([](int, const char *) {});
    PerThreadData::install();
    PerThreadData::threadInstall();
    ct::Tables tables;
    tables["ui_consent"]["ask_prose"] = "%TU asks you for %DI credits";
    ct::installLocalization(tables);

    UIPage *const tree = W1904::loadConsentTree();
    CHECK(tree != nullptr);
    if (!tree)
        return 1;
    try
    {
        testManagerOnAFakeWorkspace(*tree);
        testRealWorkspaceAndTheServerRequest(*tree);
        testHudRoutes(*tree);
    }
    catch (const std::exception &e)
    {
        ++TestHarness::checks();
        ++TestHarness::failures();
        std::printf("FAIL: exception: %s\n", e.what());
    }
    std::printf("\nw19_04_consent_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
