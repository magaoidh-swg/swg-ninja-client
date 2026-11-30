// w17_01_hosts_test.cpp -- the production ManagersHost of the client application (src/game/client/application/SwgClient/ClientGameHosts.cpp, compiled into this test):
// its members reach the function that implements them instead of staying on their logging defaults ("CuiManagersHost: ... not available").
//   printConsole                              -> the chat system host's printToChat
//   add / removeConversationActions           conversationResponse0 .. 5 are registered in the CuiActionManager (CuiConversationManager::install)
//   performAction                             -> CuiActionManager::performAction
//   askConfirmDelete                          -> CuiPreferences::getConfirmObjDelete
//   alterOpenContainer / getSplittableContainer   a vanished object answers false
//   getPlayerGroupMemberNames                 without a player nobody
//   getCreatureAppearanceInventory
#include "TestHarness.h"

#include "AbstractFile.h"
#include "Callback.h"
#include "ClientGameHosts.h"
#include "ConfigClientUserInterface.h"
#include "CuiActionManager.h"
#include "CuiChatSystemHost.h"
#include "CuiConversationManager.h"
#include "CuiManagersHost.h"
#include "CuiPreferences.h"
#include "CuiSettingsExternals.h"
#include "Fatal.h"
#include "LocalMachineOptionManager.h"
#include "LocalizationManager.h"
#include "MemoryBlockManager.h"
#include "NetworkId.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "OptionManager.h"
#include "PerThreadData.h"
#include "Transform.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <string>
#include <vector>

namespace
{
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return 0; }
    };

    class RecordingChatSystemHost : public CuiChatSystemHost
    {
    public:
        virtual void printToChat(const Unicode::String &text) { lines.push_back(Unicode::wideToNarrow(text)); }
        virtual void playSound(const std::string &) {}
        std::vector<std::string> lines;
    };

    struct CountingAction : public CuiAction
    {
        CountingAction() : performed(0), lastParams() {}
        virtual bool performAction(const std::string &id, const Unicode::String &params) const
        {
            CountingAction *const self = const_cast<CountingAction *>(this);
            ++self->performed;
            self->lastParams = Unicode::wideToNarrow(params) + "@" + id;
            return true;
        }
        int performed;
        std::string lastParams;
    };

    void testManagersHost()
    {
        std::printf("-- ClientGameHosts ManagersHost: printConsole, conversation actions, performAction, confirm delete, vanished objects\n");
        ClientGameHosts::installManagersHost();
        CuiManagersHost &host = CuiManagersHost::get();

        // the console line is printed to the chat
        RecordingChatSystemHost chat;
        CuiChatSystemHost::setHost(&chat);
        host.printConsole("console text");
        CHECK_EQ(static_cast<int>(chat.lines.size()), 1);
        CHECK(!chat.lines.empty() && chat.lines[0] == "console text");
        CuiChatSystemHost::setHost(nullptr);

        CuiActionManager::install();
        CountingAction counting;
        CHECK(CuiActionManager::addAction("w17Test", &counting, false));
        host.performAction("w17Test", Unicode::narrowToWide("p"));
        CHECK_EQ(counting.performed, 1);
        CHECK(counting.lastParams == "p@w17Test");
        CuiActionManager::removeAction(&counting);

        for (int i = 0; i < 6; ++i)
            CHECK(!CuiActionManager::hasAction(CuiConversationManager::cs_actionNames[i]));
        host.addConversationActions();
        for (int i = 0; i < 6; ++i)
            CHECK(CuiActionManager::hasAction(CuiConversationManager::cs_actionNames[i]));
        // performing one answers the current conversation partner; there is none, so nothing is sent (and nothing crashes)
        CuiActionManager::performAction(CuiConversationManager::cs_actionNames[0], Unicode::String());
        host.removeConversationActions();
        for (int i = 0; i < 6; ++i)
            CHECK(!CuiActionManager::hasAction(CuiConversationManager::cs_actionNames[i]));
        CuiActionManager::remove();

        CuiSettingsExternals::resetHooks();
        CuiSettingsExternals::hooks().getSceneType = []() { return 0; };
        ConfigClientUserInterface::installDefaults();
        CuiPreferences::install(nullptr);
        CuiPreferences::setConfirmObjDelete(true);
        CHECK(host.askConfirmDelete());
        CuiPreferences::setConfirmObjDelete(false);
        CHECK(!host.askConfirmDelete());

        // the object is gone; not a splittable container
        const NetworkId gone(0x7e570001);
        CHECK(!host.alterOpenContainer(gone));
        NetworkId container(77);
        CHECK(!host.getSplittableContainer(gone, container));
        CHECK(container.getValue() == 77);

        // without a player; without a creature
        std::vector<std::string> names;
        host.getPlayerGroupMemberNames(names);
        CHECK(names.empty());
        CHECK(host.getCreatureAppearanceInventory(nullptr) == nullptr);

        ClientGameHosts::removeManagersHost();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    Transform::install();
    MemoryBlockManager::install(false);
    ObjectExternals::resetHooks();
    Object::install(false);
    {
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(new NullFileFactory, locales, false);
    }
    Callback::install();
    OptionManager::setOptionManagersEnabled(true);
    LocalMachineOptionManager::install();
    CurrentUserOptionManager::install();
    try
    {
        testManagersHost();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION %s\n", e.what());
        return 2;
    }
    std::printf("w17_01_hosts_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
