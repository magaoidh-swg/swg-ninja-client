// w15c_01_hooks_test.cpp -- behaviour tests of the chat, preferences and CUI hooks.  Nothing here is compared against the code under test:
// the expectations are those of the original functions named next to each group.
//   1. buildReplyChatText  the startChatReply branch: "/tell " + name + " "; another cluster's sender is "<game>.<cluster>.<name>"
//   2. ChatLogManager host  gameStart caches "Logging In [<ctime>]", flush appends to profiles/<login>/<cluster>/<id>_chatlog.txt with the UTF-8
//                                 byte order mark; the host reads [ClientGame] enableChatLogging for install; the SwgCuiCoreHost seam no longer reports the missing host
//   3. reply hook  a tell received through CuiInstantMessageManager::receiveMessage becomes the last chat id and the reply text
//   4. the chat window's strategy the three callouts and the socials parser constructor are bound; chat room send answers false without a room
//   5. TangibleObject callbacks   the callback manager hook follows the CuiPreferences flag; one receiver is attached to / detached from the interesting appearance callback when
//                                 condition bit 11 / 15 turns on / off, the destructor detaches, the callback reaches updateInterestingObject
//   5b. disk follow  the TangibleObject::alter tail: the interesting object disk at Vector::unitY * 0.25 + the head point while the appearance
//                                 was rendered this frame; the production binding is ChatPrefsHooks -> CuiObjectTextManager::getCurrentObjectHeadPoint_o
//   6. HUD routes / stopSounds  the inspection line and SwgCuiCoreHost::stopSounds are bound
#include "TestHarness.h"

#include "AbstractFile.h"
#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "AwayFromKeyBoardManager.h"
#include "Callback.h"
#include "ChatLogManager.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientScreenHosts.h"
#include "ClientTangibleObjectTemplate.h"
#include "ConfigClientUserInterface.h"
#include "ConfigFile.h"
#include "Fatal.h"
#include "CuiChatParserStrategy.h"
#include "CuiChatSystemHost.h"
#include "CuiInstantMessageManager.h"
#include "CuiPreferences.h"
#include "CuiSettingsExternals.h"
#include "CuiSocialsParser.h"
#include "Game.h"
#include "GameMessageTypes.h"
#include "LocalMachineOptionManager.h"
#include "LocalizationManager.h"
#include "MemoryBlockManager.h"
#include "NetworkScene.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "OptionManager.h"
#include "PerThreadData.h"
#include "ScreenHostsInternal.h"
#include "StubGraphicsApi.h"
#include "SwgCuiChatWindowMediator.h"
#include "SwgCuiToolbarHost.h"
#include "Tag.h"
#include "TangibleObject.h"
#include "Transform.h"
#include "Vector.h"
#include "UnicodeUtils.h"
#ifdef SWG_W15C01_CORE_BINDINGS
#include "SwgCuiCoreBindings.h"
#include "SwgCuiCoreHost.h"
#endif

#include <cstdio>
#include <cstring>
#include <direct.h>
#include <new>
#include <string>
#include <vector>
#include <windows.h>

namespace
{
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return 0; }
    };

    class QuietNotification : public ObjectNotification
    {
    public:
        QuietNotification() {}
    };

    std::string N(const Unicode::String &s) { return Unicode::wideToNarrow(s); }

    std::string tempDir()
    {
        char path[MAX_PATH];
        GetTempPathA(MAX_PATH, path);
        const std::string d = std::string(path) + "swg_w15c_01_" + std::to_string(GetCurrentProcessId());
        CreateDirectoryA(d.c_str(), nullptr);
        return d;
    }

    std::string readFile(const std::string &path)
    {
        std::string out;
        FILE *const f = std::fopen(path.c_str(), "rb");
        if (!f)
            return "<missing>";
        char b[512];
        size_t n;
        while ((n = std::fread(b, 1, sizeof(b), f)) > 0)
            out.append(b, n);
        std::fclose(f);
        return out;
    }

    // the chat window line, recorded
    class RecordingChatSystemHost : public CuiChatSystemHost
    {
    public:
        virtual void printToChat(const Unicode::String &text) { lines.push_back(N(text)); }
        virtual void playSound(const std::string &) {}
        std::vector<std::string> lines;
    };

    class QuietAwayHost : public AwayFromKeyBoardManager::Host
    {
    public:
        virtual uint32_t getSystemSeconds() { return 0; }
        virtual bool hasPlayerObject() { return false; }
        virtual bool isPlayerAwayFromKeyBoard() { return false; }
        virtual void togglePlayerAwayFromKeyBoard() {}
        virtual Unicode::String localize(const StringId &) { return Unicode::String(); }
        virtual void sendSystemMessage(const Unicode::String &) {}
    };

    // ---- 1. the reply text ------------------------------------------------------------------------------------------------------------------------------------
    void testReplyText()
    {
        std::printf("-- startChatReply text\n");
        ChatAvatarId bob;
        bob.game = "SWG";
        bob.galaxy = "TestGalaxy";
        bob.name = "Bob";
        // the sender is on this cluster: the plain name; "/" + "tell" + " " + name + " "
        CHECK(N(ScreenHostsInternal::buildReplyChatText(bob, "TestGalaxy")) == "/tell Bob ");
        // another cluster: the full name "<game>.<cluster>.<name>"
        CHECK(N(ScreenHostsInternal::buildReplyChatText(bob, "Other")) == "/tell SWG.TestGalaxy.Bob ");
        CHECK(N(ScreenHostsInternal::buildReplyChatText(bob, "")) == "/tell SWG.TestGalaxy.Bob ");
        // nobody sent a tell yet: the static "/tell " and the space
        ChatAvatarId nobody;
        CHECK(N(ScreenHostsInternal::buildReplyChatText(nobody, "TestGalaxy")) == "/tell  ");
    }

    // ---- 2. the chat log ---------------------------------------------------------------------------------------------------------------------------------------
    void testChatLog(const std::string &dir)
    {
        std::printf("-- ChatLogManager production host\n");
        _chdir(dir.c_str());
        CreateDirectoryA("profiles", nullptr);
        CreateDirectoryA("profiles\\default_temporary", nullptr);
        CreateDirectoryA("profiles\\default_temporary\\testcluster", nullptr);

        // the player path: Game::getPlayerPath -- the NetworkScene's player, "default_temporary" without a network, the cluster of the previous character
        NetworkScene scene("w15c_01");
        Object player;
        player.setNetworkId(NetworkId(9001));
        scene.setPlayer(&player);
        Game::setScene(&scene);
        Game::setLastPlayerPathForTesting("", "testcluster", NetworkId(9001));

        ConfigFile config;
        config.loadString("[ClientGame]\nenableChatLogging=1\n", "", "w15c_01");
        ScreenHostsInternal::setConfig(&config);

        CHECK(!ChatLogManager::hasHost());
        ScreenHostsInternal::installChatLogHost();
        CHECK(ChatLogManager::hasHost());
        CHECK(ChatLogManager::getFileName() == "profiles/default_temporary/testcluster/9001_chatlog.txt");

        // ChatLogManager::install turns the log on when [ClientGame] enableChatLogging says so
        CHECK(!ChatLogManager::isInstalled());
        ScreenHostsInternal::installChatLogManager();
        CHECK(ChatLogManager::isInstalled());
        CHECK(ChatLogManager::isEnabled());

        // gameStart: "Logging In [<FormatDate(GetSystemSeconds())>]\n" is cached, flush writes it (the newline of the date line becomes a space)
        const time_t before = time(nullptr);
        ChatLogManager::gameStart();
        const time_t after = time(nullptr);
        CHECK_EQ(ChatLogManager::getCachedLineCount(), 1u);
        ChatLogManager::appendLine(Unicode::narrowToWide("hello \\#ff0000world"));
        ChatLogManager::flush();
        CHECK_EQ(ChatLogManager::getCachedLineCount(), 0u);
        const std::string file = readFile(dir + "\\profiles\\default_temporary\\testcluster\\9001_chatlog.txt");
        CHECK(file.compare(0, 3, "\xEF\xBB\xBF") == 0);                 // a new file starts with the UTF-8 byte order mark
        // the date is ctime of a second between the two reads (24 characters: "Www Mmm dd hh:mm:ss yyyy")
        bool dateMatches = false;
        for (time_t t = before; t <= after && !dateMatches; ++t)
        {
            char text[64];
            const char *const c = ctime(&t);
            std::snprintf(text, sizeof(text), "Logging In [%.24s] ", c);
            dateMatches = file.find(std::string(text)) != std::string::npos;
        }
        CHECK(dateMatches);
        CHECK(file.find("\nhello world\r\n") != std::string::npos || file.find("\r\nhello world") != std::string::npos);   // TextIterator strips the colour code

#ifdef SWG_W15C01_CORE_BINDINGS
        // the scene change seam: with the host installed the binding calls gameStart instead of reporting that the host is missing
        SwgCuiCoreHost::reset();
        SwgCuiCoreBindings::install();
        SwgCuiCoreHost::clearUnimplementedReports();
        CHECK(static_cast<bool>(SwgCuiCoreHost::services().chatLogGameStart));
        SwgCuiCoreHost::services().chatLogGameStart();
        CHECK_EQ(ChatLogManager::getCachedLineCount(), 1u);
        bool missingHostReported = false;
        for (std::set<std::string>::const_iterator i = SwgCuiCoreHost::unimplementedReports().begin(); i != SwgCuiCoreHost::unimplementedReports().end(); ++i)
            missingHostReported = missingHostReported || i->find("needs ChatLogManager::setHost") != std::string::npos;
        CHECK(!missingHostReported);
        ChatLogManager::flush();

        // stopSounds starts with Audio::stopSound(id, fade): the hook is bound and stops nothing (the id is never written)
        CHECK(static_cast<bool>(SwgCuiCoreHost::services().stopSounds));
        SwgCuiCoreHost::services().stopSounds();
        bool stopSoundsUnbound = false;
        const std::vector<std::string> unbound = SwgCuiCoreBindings::getUnboundHooks();
        for (size_t i = 0; i < unbound.size(); ++i)
            stopSoundsUnbound = stopSoundsUnbound || unbound[i] == "stopSounds";
        CHECK(!stopSoundsUnbound);
        SwgCuiCoreHost::reset();
#endif

        // the text lines of /chatlog go through the chat system host: the localized texts are empty here (no tables), the line is still sent once
        RecordingChatSystemHost chat;
        CuiChatSystemHost::setHost(&chat);
        ChatLogManager::showDisabledText();
        CHECK_EQ(static_cast<int>(chat.lines.size()), 1);
        CuiChatSystemHost::setHost(nullptr);

        Game::setScene(nullptr);
        ScreenHostsInternal::setConfig(nullptr);
        _chdir("\\");
    }

    // ---- 3./4. the chat window ------------------------------------------------------------------------------------------------------------------------------------
    void testChatWindow()
    {
        std::printf("-- chat window: the reply hook over CuiInstantMessageManager, the strategy callouts, the socials parser\n");
        QuietAwayHost away;
        AwayFromKeyBoardManager::setHost(&away);
        RecordingChatSystemHost chat;
        CuiChatSystemHost::setHost(&chat);

        SwgCuiToolbarHost::Services &toolbar = SwgCuiToolbarHost::services();
        const bool replyWasSet = static_cast<bool>(toolbar.getReplyChatText);
        ScreenHostsInternal::installChatPrefsHooks();
        CHECK(ScreenHostsInternal::isChatPrefsHooksInstalled());
        CHECK(!replyWasSet);
        CHECK(static_cast<bool>(toolbar.getReplyChatText));
        CHECK(static_cast<bool>(toolbar.showInspectTarget));

        // a tell from Alice on another cluster: receiveMessage keeps her id (LastMessage::incoming); the reply addresses her with the full name
        CuiInstantMessageManager::resetForTest();
        ChatAvatarId alice;
        alice.game = "SWG";
        alice.galaxy = "Far";
        alice.name = "alice";
        CuiInstantMessageManager::receiveMessage(alice, Unicode::narrowToWide("hi"));
        CHECK(CuiInstantMessageManager::getLastChatId().name == "alice");
        Unicode::String replyText;
        CHECK(toolbar.getReplyChatText(replyText));                                 // a last sender: the branch answers true
        CHECK(N(replyText) == "/tell SWG.Far.alice ");                              // GameNetwork is not installed: the cluster name is empty, nothing is the same cluster
        CuiInstantMessageManager::resetForTest();
        replyText.clear();
        CHECK(!toolbar.getReplyChatText(replyText));                                // no last sender: "/tell  " still goes out, the branch answers false (xor al,al)
        CHECK(N(replyText) == "/tell  ");

        // the strategy's callouts
        CuiChatParserStrategy::Host &strategy = CuiChatParserStrategy::host();
        CHECK(static_cast<bool>(strategy.trySocial) && static_cast<bool>(strategy.sendToChatRoom) && static_cast<bool>(strategy.sendPrelocalizedChat));
        Unicode::String result;
        CHECK(!strategy.trySocial(Unicode::narrowToWide("not_an_emoticon target"), result));         // the emoticon table is not loaded / no such verb
        CHECK(!strategy.sendToChatRoom(Unicode::narrowToWide("noroom hello there"), result));        // no entered room named "noroom"
        strategy.sendPrelocalizedChat(Unicode::narrowToWide("a result line"));
        CHECK_EQ(static_cast<int>(chat.lines.size()), 1);
        CHECK(!chat.lines.empty() && chat.lines[0] == "a result line");

        // the socials parser constructor for the strategy
        SwgCuiChatWindowMediator::Hooks &hooks = SwgCuiChatWindowMediator::hooks();
        CHECK(static_cast<bool>(hooks.createSocialsParser));
        CommandParser *const socials = hooks.createSocialsParser();
        CHECK(dynamic_cast<CuiSocialsParser *>(socials) != nullptr);
        delete socials;

        ScreenHostsInternal::removeChatPrefsHooks();
        CHECK(!ScreenHostsInternal::isChatPrefsHooksInstalled());
        CHECK(!toolbar.getReplyChatText);
        CHECK(!strategy.trySocial && !strategy.sendToChatRoom && !strategy.sendPrelocalizedChat);
        CHECK(!hooks.createSocialsParser);
        CuiChatSystemHost::setHost(nullptr);
        AwayFromKeyBoardManager::setHost(nullptr);
    }

    // ---- 5. the tangible objects ---------------------------------------------------------------------------------------------------------------------------------
    int g_flagReads = 0;
    bool countingFlag()
    {
        ++g_flagReads;
        return CuiPreferences::getShowInterestingAppearance();
    }

    void testTangibleCallbacks()
    {
        std::printf("-- TangibleObject: CuiPreferences flag, the receiver add / remove, performCallback\n");
        ClientObjectExternals::resetHooks();
        ClientObjectExternals::hooks().getTangibleNotification = []() -> const ObjectNotification * { static QuietNotification n; return &n; };
        ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
        ObjectExternals::hooks().getWorldCellProperty = []() -> CellProperty * { return nullptr; };

        Callback::install();
        OptionManager::setOptionManagersEnabled(true);
        LocalMachineOptionManager::install();
        CurrentUserOptionManager::install();
        CuiSettingsExternals::resetHooks();
        CuiSettingsExternals::hooks().getSceneType = []() { return 0; };
        ConfigClientUserInterface::installDefaults();
        CuiPreferences::install(nullptr);
        CHECK(CuiPreferences::isInstalled());

        ScreenHostsInternal::installChatPrefsHooks();
        ClientObjectExternals::Hooks &hooks = ClientObjectExternals::hooks();
        CHECK(hooks.showInterestingAppearance == &CuiPreferences::getShowInterestingAppearance);
        CHECK(hooks.callbackManagerIsInstalled != nullptr && hooks.callbackManagerIsInstalled());
        CHECK(CuiPreferences::getShowInterestingAppearance());

        Callback &callback = CuiPreferences::getShowInterestingAppearanceCallback();
        CHECK_EQ(callback.getNumberOfReceivers(), 0);

        ClientTangibleObjectTemplate *const t = new ClientTangibleObjectTemplate("object/tangible/test/shared_w15c01.iff");
        TangibleObject *const o = new TangibleObject(t);
        o->endBaselines();
        CuiPreferences::setShowInterestingAppearance(false);                        // no disk is built below (its appearance, notification and dynamics are other packages')
        CHECK(!hooks.showInterestingAppearance());

        // condition bit 11 (ground) attaches the receiver once, bit 15 (space) keeps it, no bit detaches it
        o->setCondition(TangibleObject::C_interestingGround);
        CHECK_EQ(callback.getNumberOfReceivers(), 1);
        CHECK_EQ(static_cast<int>(ScreenHostsInternal::getTangibleReceiverCount()), 1);
        o->setCondition(TangibleObject::C_interestingGround | TangibleObject::C_interestingSpace);
        CHECK_EQ(callback.getNumberOfReceivers(), 1);
        o->clearCondition(TangibleObject::C_interestingGround | TangibleObject::C_interestingSpace);
        CHECK_EQ(callback.getNumberOfReceivers(), 0);
        CHECK_EQ(static_cast<int>(ScreenHostsInternal::getTangibleReceiverCount()), 0);

        // the callback reaches the object: performCallback refreshes the interesting object while the object is in the world (the flag getter is read)
        o->addToWorld();
        hooks.showInterestingAppearance = &countingFlag;
        o->setCondition(TangibleObject::C_interestingSpace);
        CHECK_EQ(callback.getNumberOfReceivers(), 1);
        const int readsBefore = g_flagReads;
        callback.performCallback();
        CHECK_EQ(g_flagReads, readsBefore + 1);

        // the destructor detaches the receiver while the preferences are installed
        o->removeFromWorld();
        delete o;
        CHECK_EQ(callback.getNumberOfReceivers(), 0);
        CHECK_EQ(static_cast<int>(ScreenHostsInternal::getTangibleReceiverCount()), 0);

        // the preferences go away while an object still receives (skips the detach when says not installed); an object at the same address attaches
        // again once the preferences are back
        {
            TangibleObject *const a = new TangibleObject(t);
            a->endBaselines();
            a->setCondition(TangibleObject::C_interestingGround);
            CHECK_EQ(static_cast<int>(ScreenHostsInternal::getTangibleReceiverCount()), 1);
            CuiPreferences::remove();
            Object *const reused = a;
            a->~TangibleObject();                                                    // the destructor runs without the preferences: nothing is detached
            CuiPreferences::install(nullptr);
            CuiPreferences::setShowInterestingAppearance(false);                    // the install resets the flag to its default; no disk below either
            TangibleObject *const b = new (reused) TangibleObject(t);                // the same address
            b->endBaselines();
            b->setCondition(TangibleObject::C_interestingGround);
            CHECK_EQ(CuiPreferences::getShowInterestingAppearanceCallback().getNumberOfReceivers(), 1);
            CHECK_EQ(static_cast<int>(ScreenHostsInternal::getTangibleReceiverCount()), 1);
            delete b;
            CHECK_EQ(CuiPreferences::getShowInterestingAppearanceCallback().getNumberOfReceivers(), 0);
            CHECK_EQ(static_cast<int>(ScreenHostsInternal::getTangibleReceiverCount()), 0);
        }
        delete t;

        ScreenHostsInternal::removeChatPrefsHooks();
        CHECK(hooks.showInterestingAppearance != &CuiPreferences::getShowInterestingAppearance);   // restored to the library default
        CuiPreferences::remove();
        ClientObjectExternals::resetHooks();
    }

    // 5b. the interesting object disk follows the head point (the TangibleObject::alter tail)
    // Expectations: when the disk (+0x3b8) and the appearance (+0x28) exist and the appearance was rendered this frame,
    // the disk's object-to-parent translation becomes Vector::unitY * 0.25 + the head point of the object and positionChanged runs; otherwise the disk stays.
    struct DiskTemplate : AppearanceTemplate
    {
        explicit DiskTemplate(const char *name) : AppearanceTemplate(name) {}
    };
    AppearanceTemplate *createDiskTemplate(const char *name, Iff *) { return new DiskTemplate(name); }

    void putTag(std::vector<uint8_t> &out, const char *tag) { out.insert(out.end(), tag, tag + 4); }
    void putBe32(std::vector<uint8_t> &out, size_t v)
    {
        for (int shift = 24; shift >= 0; shift -= 8)
            out.push_back(static_cast<uint8_t>((v >> shift) & 0xff));
    }
    std::vector<uint8_t> chunk(const char *tag, const std::vector<uint8_t> &payload)
    {
        std::vector<uint8_t> out;
        putTag(out, tag);
        putBe32(out, payload.size());
        out.insert(out.end(), payload.begin(), payload.end());
        return out;
    }
    std::vector<uint8_t> form(const char *tag, const std::vector<uint8_t> &children)
    {
        std::vector<uint8_t> out;
        putTag(out, "FORM");
        putBe32(out, children.size() + 4);
        putTag(out, tag);
        out.insert(out.end(), children.begin(), children.end());
        return out;
    }

    int g_diskFiles = 0;
    bool diskExists(const char *) { return true; }
    // appearance/info_disk.apt is a redirector (FORM APT / FORM 0000 / NAME) to a stand-in template file of the tag "DISK"
    bool diskRead(const char *path, std::vector<uint8_t> &data)
    {
        ++g_diskFiles;
        if (std::strstr(path, ".apt") != nullptr)
        {
            const char target[] = "appearance/w15c_final_disk.dsk";
            data = form("APT ", form("0000", chunk("NAME", std::vector<uint8_t>(target, target + sizeof(target)))));
        }
        else
            data = form("DISK", std::vector<uint8_t>());
        return true;
    }
    bool diskLogging() { return false; }
    void diskTouch(const char *) {}

    Vector g_fakeHead;
    int g_headReads = 0;
    bool fakeHeadPoint(const Object &, Vector &head)
    {
        ++g_headReads;
        head = g_fakeHead;
        return true;
    }

    void testInterestingObjectFollow()
    {
        std::printf("-- TangibleObject::alter tail: the interesting object disk at unitY * 0.25 + head point while the appearance is rendered\n");
        ClientObjectExternals::resetHooks();
        ClientObjectExternals::hooks().getTangibleNotification = []() -> const ObjectNotification * { static QuietNotification n; return &n; };
        ClientObjectExternals::hooks().getIntangibleNotification = []() -> const ObjectNotification * { static QuietNotification n; return &n; };
        ClientObjectExternals::hooks().renderWorldAddObjectNotifications = [](Object &) {};
        ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
        ObjectExternals::hooks().getWorldCellProperty = []() -> CellProperty * { return nullptr; };

        if (!AppearanceTemplateList::isInstalled())
            AppearanceTemplateList::install(false, false);
        const AppearanceTemplateList::FileProvider provider = { &diskExists, &diskRead, &diskLogging, &diskTouch };
        AppearanceTemplateList::setFileProvider(&provider);
        AppearanceTemplateList::assignBinding(TAG_STR("DISK"), &createDiskTemplate);

        // Callback, the option managers and the CuiSettings hooks are installed by testTangibleCallbacks (runs first)
        const ClientObjectExternals::Hooks defaults = ClientObjectExternals::hooks();
        CuiPreferences::install(nullptr);
        ScreenHostsInternal::installChatPrefsHooks();
        ClientObjectExternals::Hooks &hooks = ClientObjectExternals::hooks();
        CHECK(hooks.getCurrentObjectHeadPoint_o != defaults.getCurrentObjectHeadPoint_o);
        CHECK(CuiPreferences::getShowInterestingAppearance());   // the disk is built

        ClientTangibleObjectTemplate *const t = new ClientTangibleObjectTemplate("object/tangible/test/shared_w15c_final.iff");
        TangibleObject *const o = new TangibleObject(t);
        o->endBaselines();
        o->setAppearance(new Appearance(nullptr));
        o->addToWorld();
        o->setCondition(TangibleObject::C_interestingGround);    // builds the disk and attaches it as a child
        CHECK(g_diskFiles >= 2);
        CHECK_EQ(o->getNumberOfChildObjects(), 1);
        Object *const disk = o->getNumberOfChildObjects() == 1 ? o->getChildObject(0) : nullptr;
        if (disk)
        {
            CHECK(disk->getPosition_p().x == 0.0f && disk->getPosition_p().y == 0.0f && disk->getPosition_p().z == 0.0f);

            // the production binding (ChatPrefsHooks -> CuiObjectTextManager): the overlay host of this test describes no extent, so the head point is the zero
            // vector (without an appearance extent) and the disk goes to (0, 0.25, 0)
            o->getAppearance()->setRenderedThisFrame();
            o->alter(0.0f);
            CHECK(disk->getPosition_p().x == 0.0f && disk->getPosition_p().y == 0.25f && disk->getPosition_p().z == 0.0f);

            // the arithmetic of the tail with a head point that is not zero
            hooks.getCurrentObjectHeadPoint_o = &fakeHeadPoint;
            g_fakeHead = Vector(1.5f, 2.0f, -0.75f);
            o->getAppearance()->setRenderedThisFrame();
            o->alter(0.0f);
            CHECK_EQ(g_headReads, 1);
            CHECK(disk->getPosition_p().x == 1.5f && disk->getPosition_p().y == 2.25f && disk->getPosition_p().z == -0.75f);
            CHECK(disk->getPosition_w().x == o->getPosition_w().x + 1.5f);       // positionChanged reached the world transform of the child

            // not rendered this frame: the head point is not read and the disk stays
            Appearance::beginNewFrame();                                            // the frame number moves on
            g_fakeHead = Vector(-4.0f, 1.0f, 3.0f);
            o->alter(0.0f);
            CHECK_EQ(g_headReads, 1);
            CHECK(disk->getPosition_p().x == 1.5f && disk->getPosition_p().y == 2.25f && disk->getPosition_p().z == -0.75f);
        }

        o->removeFromWorld();
        delete o;
        delete t;
        ScreenHostsInternal::removeChatPrefsHooks();
        CHECK(ClientObjectExternals::hooks().getCurrentObjectHeadPoint_o == defaults.getCurrentObjectHeadPoint_o);   // remove restores what the install replaced
        CuiPreferences::remove();
        AppearanceTemplateList::removeBinding(TAG_STR("DISK"));
        AppearanceTemplateList::setFileProvider(nullptr);
        ClientObjectExternals::resetHooks();
    }

    // ---- 6. the HUD inspection line --------------------------------------------------------------------------------------------------------------------------------
    void testInspectionHook()
    {
        std::printf("-- HUD: the inspection line hook\n");
        SwgCuiToolbarHost::Services &toolbar = SwgCuiToolbarHost::services();
        ScreenHostsInternal::installChatPrefsHooks();
        CHECK(static_cast<bool>(toolbar.showInspectTarget));
        // no trade request is pending (the request initiator is the invalid id): no object, nothing is said and nothing breaks
        toolbar.showInspectTarget();
        ScreenHostsInternal::removeChatPrefsHooks();
        CHECK(!toolbar.showInspectTarget);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    {   // the retail client runs the x87 in 24 bit precision
        unsigned int cw = 0;
        _controlfp_s(&cw, _PC_24, _MCW_PC);
    }
    PerThreadData::install();
    Transform::install();
    MemoryBlockManager::install(false);
    ObjectExternals::resetHooks();
    Object::install(false);
    StubGraphicsApi::install();                                                    // Game::setScene sets the brightness / contrast / gamma
    {
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(new NullFileFactory, locales, false);
    }

    const std::string dir = tempDir();
    testReplyText();
    testChatLog(dir);
    testChatWindow();
    testTangibleCallbacks();
    testInterestingObjectFollow();
    testInspectionHook();

    std::printf("\n%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
