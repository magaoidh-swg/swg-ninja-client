// w19_04_chat_senders_test -- the senders of the chat window's text messages and the root window's command receiver.
//
// SwgCuiChatWindow's constructor connects, for every window, receivers of three text messages:
//   * Game::Messages::ChatStartInput (the sender is called by the HUD's startChat* routes): the command line takes the keyboard and shows the text;
//   * Game::Messages::DebugPrintUi (the wide and the narrow sender: the command functions' output, the parser's result line): the current tab;
//   * PlayerObject::Messages::WhoStatusMessage (sender: PlayerObject's match making callback): the status text of a changed bit, in
//     the system message colour.  The bytes are Core3's: PLAY package 3, update 5 = the player bitmasks (PlayerObjectDeltaMessage3::updatePlayerBitmasks: a count of 4 and 4
//     ints; the bit numbers LFG 0, NEWBIEHELPER 1, ROLEPLAYER 2, AFK 7, FACTIONRANK 9, ANONYMOUS 127 of PlayerBitmasks.h are exactly the six bits the callback tests).
// The root window also connects to CuiMessageQueueManager's CommandParserRequest (the original never connects the strategy's onCommand): a command line of a hot
// key reaches the console helper of the window whose scene type is the current one -- once.
// The expectations are derived by hand (the order of the six bits 0 / 2 / 1 / 0x7f / 7 / 9, "on" when the new bit is set, the StringIds) and from Core3's bit numbers.
// The production bindings are the ones under test: SwgCuiChatWindowBindings::install (the PlayerObject hook), GroundHudBindings::bindToolbarHost (startChatText) and
// bindChatInput (the CommandParserRequest receiver).  No assets.
#include "TestHarness.h"
#include "ChatTestSupport.h"
#include "W1801Support.h"
#include "W1802World.h"
#include "W1904Support.h"

#include "ApplicationVersion.h"
#include "BaselineMessages.h"
#include "CellProperty.h"
#include "ClientObject.h"
#include "Command.h"
#include "CommandTable.h"
#include "Crc.h"
#include "ClientObjectExternals.h"
#include "ClientPlayerObjectTemplate.h"
#include "ClientTextManager.h"
#include "ConfigFile.h"
#include "ConfigSharedObject.h"
#include "CrashTrace.h"
#include "CreatureBuildingInstall.h"
#include "CuiChatHost.h"
#include "CuiMediator.h"
#include "CuiMessageQueueManager.h"
#include "DataTableManager.h"
#include "Fatal.h"
#include "GroundHudInternal.h"
#include "MemoryBlockManager.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "PlayerObject.h"
#include "Random.h"
#include "SlotIdManager.h"
#include "SwgCuiChatMessages.h"
#include "SwgCuiChatWindowBindings.h"
#include "SwgCuiChatWindowMediator.h"
#include "SwgCuiToolbarHost.h"
#include "Transform.h"
#include "UITextbox.h"

#include <cstdio>
#include <string>
#include <vector>

namespace
{
    typedef SwgCuiChatWindow::Tab Tab;

    std::string N(const Unicode::String &s) { return Unicode::wideToNarrow(s); }
    Unicode::String W(const std::string &s) { return Unicode::narrowToWide(s); }
    bool tabHas(const Tab &tab, const std::string &needle) { return N(tab.getText()).find(needle) != std::string::npos; }
    int tabCount(const Tab &tab, const std::string &needle)
    {
        const std::string text = N(tab.getText());
        int n = 0;
        for (size_t p = text.find(needle); p != std::string::npos; p = text.find(needle, p + needle.size()))
            ++n;
        return n;
    }
    std::string systemColored(const std::string &text) { return N(ClientTextManager::colorText(W(text), ClientTextManager::TT_systemMessage)); }

    // the status texts of the six bits (the test's string tables; the ids are the ones of the original)
    const struct { const char *table; const char *name; const char *text; } kStatusTexts[] = {
        { "ui_who", "looking_for_group_true", "You are now looking for a group." },
        { "ui_who", "looking_for_group_false", "You are no longer looking for a group." },
        { "ui_who", "roleplay_true", "You are now a role player." },
        { "ui_who", "roleplay_false", "You are no longer a role player." },
        { "ui_who", "helper_true", "You are now a helper." },
        { "ui_who", "helper_false", "You are no longer a helper." },
        { "ui_who", "anonymous_true", "You are now anonymous." },
        { "ui_who", "anonymous_false", "You are no longer anonymous." },
        { "ui_afk", "away_from_keyboard_on", "You are away from the keyboard." },
        { "ui_afk", "away_from_keyboard_off", "You are back at the keyboard." },
        { "ui_who", "displaying_faction_rank_true", "Your faction rank is shown." },
        { "ui_who", "displaying_faction_rank_false", "Your faction rank is hidden." }
    };

    ct::Tables tables()
    {
        ct::Tables t;
        for (size_t i = 0; i < sizeof(kStatusTexts) / sizeof(kStatusTexts[0]); ++i)
            t[kStatusTexts[i].table][kStatusTexts[i].name] = kStatusTexts[i].text;
        return t;
    }

    // the Core3 bit numbers (PlayerBitmasks.h) as the four dwords of PlayerBitmasks::playerBitmask
    const int kLFG = 0, kHelper = 1, kRolePlay = 2, kAfk = 7, kLinkDead = 8, kFactionRank = 9, kAnonymous = 127;
    struct Bits
    {
        uint32_t dword[4];
        Bits() { dword[0] = dword[1] = dword[2] = dword[3] = 0; }
        Bits &set(int bit) { dword[bit / 32] |= 1u << (bit % 32); return *this; }       // PlayerBitmasks::setOneBit
    };

    // PlayerObjectDeltaMessage3::updatePlayerBitmasks: update 0x05, the count 4, the four dwords
    W1703::Core3Delta bitmaskDelta(int64_t player, const Bits &bits)
    {
        W1703::Core3Delta d(static_cast<uint64_t>(player), W1703::kPLAY, 3);
        d.startUpdate(0x05);
        d.insertInt(0x04);
        for (int i = 0; i < 4; ++i)
            d.insertInt(bits.dword[i]);
        d.close();
        return d;
    }

    // GameNetwork::receiveDeltasMessage: the package goes to the object
    void receiveDelta(ClientObject &object, const W1703::Core3Delta &w)
    {
        const Archive::ByteStream bytes = w.stream();
        Archive::ReadIterator ri = bytes.begin();
        const DeltasMessage message(ri);
        CHECK(message.getObjectId() == object.getNetworkId().getValue());
        object.applyDeltas(message.getPackageId(), message.getPayload());
    }

    int g_whoChanged = 0;
    W1801::TestChatHost *g_chatHost = nullptr;

    SwgCuiChatWindowMediator *makeWindow(bool root)
    {
        UIPage *const top = W1801::loadChatTop();
        CHECK(top != nullptr);
        if (!top)
            return nullptr;
        UIPage *const page = dynamic_cast<UIPage *>(top->GetObjectFromPath("chat"));
        SwgCuiChatWindowMediator *const window = new SwgCuiChatWindowMediator(*page, 0, root);
        window->fetch();
        if (window->getInput())
            window->getInput()->SetStyle(W1904::sharedTextboxStyle());                         // the caret code of UITextbox needs a style
        return window;
    }

    // =========================================================================================================================================================== 1
    void testChatStartInput(SwgCuiChatWindowMediator &root, SwgCuiChatWindowMediator &torn)
    {
        std::printf("-- Game::Messages::ChatStartInput -> every window's receiver: the HUD hook (GroundHudBindings::bindToolbarHost) emits it\n");
        CHECK(root.getInput() && torn.getInput());
        // the production binding of the HUD's startChat* routes
        SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
        CHECK(static_cast<bool>(host.startChatText));
        if (!host.startChatText)
            return;
        host.startChatText(root, W("/tell "));
        CHECK_EQ(N(root.getInput()->GetLocalText()), std::string("/tell "));
        CHECK_EQ(N(torn.getInput()->GetLocalText()), std::string("/tell "));                 // the message reaches the receiver of EVERY window, not only the HUD's
        // an empty text puts nothing into the line (tests the length)
        root.getInput()->SetLocalText(W("keep me"));
        SwgCuiChatMessages::emitChatStartInput(Unicode::String());
        CHECK_EQ(N(root.getInput()->GetLocalText()), std::string("keep me"));
        SwgCuiChatMessages::emitChatStartInput(W("/GroupChat "));
        CHECK_EQ(N(root.getInput()->GetLocalText()), std::string("/GroupChat "));
        CHECK_EQ(N(torn.getInput()->GetLocalText()), std::string("/GroupChat "));
    }

    // =========================================================================================================================================================== 2
    void testDebugPrintUi(SwgCuiChatWindowMediator &root, SwgCuiChatWindowMediator &torn)
    {
        std::printf("-- Game::Messages::DebugPrintUi -> every window's receiver: the current tab\n");
        SwgCuiChatWindow &core = root.getCore();
        Tab *const tab = core.getActiveTab();
        CHECK(tab != nullptr);
        if (!tab)
            return;
        // the wide sender, and the function the command functions print through (CommandCppFuncs::printToChat = SwgCuiChatWindow::printPrelocalizedChat)
        SwgCuiChatMessages::emitDebugPrintUi(W("a wide line"));
        CHECK(tabHas(*tab, "a wide line"));
        SwgCuiChatWindow::printPrelocalizedChat(W("a printed line"));
        CHECK(tabHas(*tab, "a printed line"));
        // the narrow sender widens first
        SwgCuiChatMessages::emitDebugPrintUi("a narrow line");
        CHECK(tabHas(*tab, "a narrow line"));
        SwgCuiChatMessages::emitDebugPrintUi(static_cast<const char *>(nullptr));         // no text: an empty line, nothing crashes
        // a torn-off window's receiver runs too, but shows the text only in the root window while the root has tabs
        Tab *const tornTab = torn.getCore().getActiveTab();
        CHECK(tornTab == nullptr || !tabHas(*tornTab, "a wide line"));
        // once per emit, however many windows are registered
        CHECK_EQ(tabCount(*tab, "a wide line"), 1);
    }

    // =========================================================================================================================================================== 3
    void testWhoStatus(SwgCuiChatWindowMediator &root)
    {
        std::printf("-- PlayerObject::Messages::WhoStatusMessage: PLAY 3 update 5 (Core3's PlayerBitmasks) -> every window's receiver\n");
        ClientPlayerObjectTemplate *t = new ClientPlayerObjectTemplate("object/player/shared_player.iff");
        PlayerObject *const player = dynamic_cast<PlayerObject *>(t->createObject());
        CHECK(player != nullptr);
        if (!player)
            return;
        player->setNetworkId(NetworkId(W1802::nextId()++));
        const int64_t id = player->getNetworkId().getValue();
        PlayerObject::resetHooks();
        PlayerObject::hooks().isLocalPlayerObject = [](const PlayerObject &) { return true; };
        PlayerObject::hooks().whoStatusChanged = [](const PlayerObject &) { ++g_whoChanged; };
        SwgCuiChatWindowBindings::remove();                                                 // the chat bindings were installed by main(): install them again over the fresh hooks
        SwgCuiChatWindowBindings::install();                                                // binds PlayerObject::hooks().whoStatusMessage
        CHECK(PlayerObject::hooks().whoStatusMessage != nullptr);
        player->setPlayerSpecificCallbacks();                                                // the local player's callbacks
        Tab *const tab = root.getCore().getActiveTab();
        CHECK(tab != nullptr);
        if (!tab)
            return;
        const auto line = [](const char *text) { return systemColored(text); };

        // looking for group: bit 0 of the first dword
        Bits bits;
        bits.set(kLFG);
        g_whoChanged = 0;
        receiveDelta(*player, bitmaskDelta(id, bits));
        CHECK(tabHas(*tab, line("You are now looking for a group.")));
        CHECK_EQ(g_whoChanged, 1);                                                          // WhoStatusChanged(new id) follows the texts
        const std::string afterLfg = N(tab->getText());
        // the same bits again: nothing changed, no text (the callback compares old and new)
        receiveDelta(*player, bitmaskDelta(id, bits));
        CHECK_EQ(N(tab->getText()), afterLfg);

        // every bit at once: the texts come in the order of the original -- bit 0 (already set: silent), 2, 1, 0x7f, 7, 9
        bits.set(kRolePlay).set(kHelper).set(kAnonymous).set(kAfk).set(kFactionRank);
        const size_t before = N(tab->getText()).size();
        receiveDelta(*player, bitmaskDelta(id, bits));
        const std::string text = N(tab->getText());
        const std::string rp = line("You are now a role player."), helper = line("You are now a helper."), anon = line("You are now anonymous."),
                          afk = line("You are away from the keyboard."), rank = line("Your faction rank is shown.");
        const size_t pRp = text.find(rp, before), pHelper = text.find(helper, before), pAnon = text.find(anon, before), pAfk = text.find(afk, before), pRank = text.find(rank, before);
        CHECK(pRp != std::string::npos && pHelper != std::string::npos && pAnon != std::string::npos && pAfk != std::string::npos && pRank != std::string::npos);
        CHECK(pRp < pHelper && pHelper < pAnon && pAnon < pAfk && pAfk < pRank);
        CHECK_EQ(tabCount(*tab, line("You are now looking for a group.")), 1);              // not repeated

        // clearing: "off" texts, in the same order (bit 0 first)
        const size_t beforeOff = N(tab->getText()).size();
        receiveDelta(*player, bitmaskDelta(id, Bits()));
        const std::string offText = N(tab->getText());
        const size_t q0 = offText.find(line("You are no longer looking for a group."), beforeOff);
        const size_t q2 = offText.find(line("You are no longer a role player."), beforeOff);
        const size_t q1 = offText.find(line("You are no longer a helper."), beforeOff);
        const size_t q127 = offText.find(line("You are no longer anonymous."), beforeOff);
        const size_t q7 = offText.find(line("You are back at the keyboard."), beforeOff);
        const size_t q9 = offText.find(line("Your faction rank is hidden."), beforeOff);
        CHECK(q0 != std::string::npos && q2 != std::string::npos && q1 != std::string::npos && q127 != std::string::npos && q7 != std::string::npos && q9 != std::string::npos);
        CHECK(q0 < q2 && q2 < q1 && q1 < q127 && q127 < q7 && q7 < q9);

        // a bit that has no text (link dead) changes nothing in the chat window, but the id change is still announced to the community windows
        const std::string quiet = N(tab->getText());
        g_whoChanged = 0;
        Bits dead;
        dead.set(kLinkDead);
        receiveDelta(*player, bitmaskDelta(id, dead));
        CHECK_EQ(N(tab->getText()), quiet);
        CHECK_EQ(g_whoChanged, 1);

        // not the local player: nothing is shown, nothing is announced
        PlayerObject::hooks().isLocalPlayerObject = [](const PlayerObject &) { return false; };
        g_whoChanged = 0;
        Bits other;
        other.set(kAfk);
        receiveDelta(*player, bitmaskDelta(id, other));
        CHECK_EQ(N(tab->getText()), quiet);
        CHECK_EQ(g_whoChanged, 0);

        SwgCuiChatWindowBindings::remove();
        CHECK(PlayerObject::hooks().whoStatusMessage == nullptr);
        PlayerObject::resetHooks();
        delete player;
        delete t;
    }

    // =========================================================================================================================================================== 4
    void testCommandRequest(SwgCuiChatWindowMediator &root, SwgCuiChatWindowMediator &torn)
    {
        std::printf("-- the root window's CommandParserRequest receiver: a hot key's \"/command\" line, once, in the window of the current scene type\n");
        Tab *const tab = root.getCore().getActiveTab();
        CHECK(tab != nullptr);
        if (!tab)
            return;
        const std::string version = std::string(ApplicationVersion::getInternalVersion());
        CHECK(!version.empty());
        const int before = tabCount(*tab, version);
        CHECK(CuiMessageQueueManager::executeCommandByString("/version", false));
        CHECK_EQ(tabCount(*tab, version), before + 1);                                       // one receiver: not the strategy's as well
        Tab *const tornTab = torn.getCore().getActiveTab();
        CHECK(tornTab == nullptr || !tabHas(*tornTab, version));
        // "+" signs become spaces when asked; an unknown line is the parser's error, shown the same way
        CHECK(CuiMessageQueueManager::executeCommandByString("/version", true));
        CHECK_EQ(tabCount(*tab, version), before + 2);
        // the window of the OTHER scene type does not take the request: the space HUD's window would, this ground one does not (compares the scene type)
        g_chatHost->space = true;
        CHECK(CuiMessageQueueManager::executeCommandByString("/version", false));
        CHECK_EQ(tabCount(*tab, version), before + 2);
        g_chatHost->space = false;
        // an empty request is ignored (the receiver tests the string)
        CHECK(CuiMessageQueueManager::executeCommandByString("", false));
        CHECK_EQ(tabCount(*tab, version), before + 2);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    CrashTrace::install();
    FoundationDebug::setThrowOnFatal(true);
    FoundationDebug::setReportSink([](int, const char *) {});
    PerThreadData::install();
    PerThreadData::threadInstall();
    Random::install(1);
    ConfigSharedObject::installDefaults();
    Transform::install();
    CellProperty::install();
    ObjectExternals::installContainerHooks();
    MemoryBlockManager::install(false);
    ct::installLocalization(tables());
    W1802::MapProvider provider;
    W1802::addSlotDefinitions(provider);
    IffSource::setProvider(&provider);
    DataTableManager::install(false);
    SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
    W1802::bindObjectHooks();
    CreatureBuildingInstall::installCreatureBuilding();

    // the colour codes of the chat text: no player profile is read or written
    class NoPlayerTextHost : public ClientTextManager::Host
    {
    public:
        bool getPlayerPath(std::string &, std::string &, Unicode::String &, NetworkId &) override { return false; }
    } textHost;
    ClientTextManager::setHost(&textHost);
    ClientTextManager::install();

    W1801::TestChatHost chatHost(CuiChatHost::get());
    CuiChatHost::set(&chatHost);
    g_chatHost = &chatHost;
    SwgCuiCommandParserDefault::resetHost();
    SwgCuiChatWindowMediator::resetHooks();
    SwgCuiChatWindowBindings::install();
    // the HUD's production bindings of the chat: the startChat* text (bindToolbarHost) and the CommandParserRequest receiver (bindChatInput); the actions are not under test
    ConfigFile config;
    GroundHudBindings::bindToolbarHost(config);
    GroundHudBindings::bindChatInput();
    SwgCuiChatWindowMediator::hooks().getModalChat = []() { return false; };                  // CuiPreferences is not installed here
    SwgCuiChatWindowMediator::hooks().addAction = [](const std::string &, ActionHandler *) {};
    SwgCuiChatWindowMediator::hooks().removeAction = [](ActionHandler *) {};
    CHECK(static_cast<bool>(SwgCuiChatWindowMediator::hooks().connectCommandRequest));
    CHECK(!static_cast<bool>(SwgCuiChatWindowMediator::hooks().connectCommandParser));      // the strategy route is not the production route

    // the command table is never empty in the client, and the commands parser built from it is the FIRST parser of the strategy; a parser with no
    // node at all answers "No CommandParser nodes attached." (ERR_NO_NODES) to every line and ends the search, so the built-in "/version" below would never be reached.  One row:
    {
        Command sit;
        sit.m_commandName = "sit";
        sit.m_commandHash = Crc::normalizeAndCalculate("sit");
        sit.m_visibleToClients = 3;
        const_cast<CommandTable::CommandMap &>(CommandTable::getCommandMap())[sit.m_commandHash] = sit;
    }

    SwgCuiChatWindowMediator *const root = makeWindow(true);
    SwgCuiChatWindowMediator *const torn = makeWindow(false);
    CHECK(root != nullptr && torn != nullptr);
    if (root && torn)
    {
        CHECK(root->isRootWindow() && !torn->isRootWindow());
        CHECK(root->getCore().getActiveTab() != nullptr);
        try
        {
            testChatStartInput(*root, *torn);
            testDebugPrintUi(*root, *torn);
            testWhoStatus(*root);
            testCommandRequest(*root, *torn);
        }
        catch (const std::exception &e)
        {
            ++TestHarness::checks();
            ++TestHarness::failures();
            std::printf("FAIL: exception: %s\n", e.what());
        }

        // a window that is gone is not a receiver any more
        torn->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        SwgCuiChatMessages::emitChatStartInput(W("/tell "));
        SwgCuiChatMessages::emitDebugPrintUi(W("after the torn-off window"));
        SwgCuiChatMessages::emitWhoStatusMessage(W("status after"));
        CHECK(tabHas(*root->getCore().getActiveTab(), "after the torn-off window"));
        CHECK(tabHas(*root->getCore().getActiveTab(), systemColored("status after")));
        root->release();
        CuiMediator::updateAll(0.0f);
        CuiMediator::garbageCollect(true);
        // nobody is listening: the senders still return
        SwgCuiChatMessages::emitDebugPrintUi(W("nobody"));
        SwgCuiChatMessages::emitWhoStatusMessage(W("nobody"));
        SwgCuiChatMessages::emitChatStartInput(W("nobody"));
    }
    SwgCuiChatWindowBindings::remove();
    CuiChatHost::set(nullptr);
    IffSource::setProvider(nullptr);
    std::printf("\nw19_04_chat_senders_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
