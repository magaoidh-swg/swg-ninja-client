// w8_01_game_unit_test -- the Game additions the user interface game flow needs: the player path and the path of the previous scene
// (stored by setScene and compared with the new one), the scene kind of the interface, the scene cleanup
// timer flag, the feature bits and the install argument.  Expected values are derived by hand.
#include "TestHarness.h"

#include "CellProperty.h"
#include "Fatal.h"
#include "Game.h"
#include "MemoryBlockManager.h"
#include "NetworkScene.h"
#include "StubGraphicsApi.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "Transform.h"
#include "SwgCuiCoreBindings.h"
#include "SwgCuiCoreHost.h"
#include "UICanvas.h"
#include "UIManager.h"

#include <string>
#include <vector>

namespace
{
    void testPlayerPath()
    {
        std::printf("-- Game::getPlayerPath / getLastPlayerPath / isSameCharacterAsLast\n");
        Game::setLastPlayerPathForTesting("", "", NetworkId());
        std::string login = "keep", cluster = "keep";
        Unicode::String name;
        NetworkId id(5);
        CHECK(!Game::getPlayerPath(login, cluster, name, id));                         // no scene: false, nothing is written
        CHECK(login == "keep" && cluster == "keep" && id.getValue() == 5);
        CHECK(!Game::isSameCharacterAsLast());

        NetworkScene sceneA("a");
        Object playerA;
        playerA.setNetworkId(NetworkId(111));
        sceneA.setPlayer(&playerA);
        FoundationDebug::resetWarningCount();
        Game::setScene(&sceneA);                                                       // no previous scene: the last path stays empty
        std::string lastLogin, lastCluster;
        NetworkId lastId;
        Game::getLastPlayerPath(lastLogin, lastCluster, lastId);
        CHECK(lastLogin.empty() && lastCluster.empty() && lastId.getValue() == 0);
        CHECK(Game::hasScene() && Game::getScene() == &sceneA);

        // no GameNetwork: the login id is "default_temporary", the cluster name empty (the last one is empty too), the id the player's
        CHECK(Game::getPlayerPath(login, cluster, name, id));
        CHECK(login == "default_temporary" && cluster.empty() && id.getValue() == 111 && name.empty());
        CHECK(!Game::isSameCharacterAsLast());                                         // the stored path is empty

        // the next scene stores the path of the scene that is left (setScene calls into the statics)
        NetworkScene sceneB("b");
        Object playerB;
        playerB.setNetworkId(NetworkId(222));
        sceneB.setPlayer(&playerB);
        Game::setScene(&sceneB);
        Game::getLastPlayerPath(lastLogin, lastCluster, lastId);
        CHECK(lastLogin == "default_temporary" && lastCluster.empty() && lastId.getValue() == 111);
        CHECK(!Game::isSameCharacterAsLast());                                         // 222 != 111
        // the same character comes back: scene C with the player of B
        NetworkScene sceneC("c");
        sceneC.setPlayer(&playerB);
        Game::setScene(&sceneC);
        Game::getLastPlayerPath(lastLogin, lastCluster, lastId);
        CHECK(lastId.getValue() == 222);
        CHECK(Game::isSameCharacterAsLast());                                          // login, cluster and id all equal
        Game::setLastPlayerPathForTesting("other", "", NetworkId(222));
        CHECK(!Game::isSameCharacterAsLast());                                         // login id differs
        Game::setLastPlayerPathForTesting("default_temporary", "Galaxy", NetworkId(222));
        // the cluster name falls back to the last one when GameNetwork has none (not single player), so the comparison still holds
        CHECK(Game::getPlayerPath(login, cluster, name, id));
        CHECK(cluster == "Galaxy");
        CHECK(Game::isSameCharacterAsLast());
        Game::setLastPlayerPathForTesting("default_temporary", "", NetworkId(222));
        CHECK(Game::isSameCharacterAsLast());

        Game::setScene(nullptr);
        CHECK(!Game::hasScene());
        Game::setLastPlayerPathForTesting("", "", NetworkId());
    }

    void testSceneKind()
    {
        std::printf("-- the scene kind of the interface\n");
        CHECK_EQ(Game::getHudSceneType(), 3);                                          // starts at 3
        CHECK(!Game::isSpaceInterface() && !Game::isSceneLoading());                   // no scene, no creature, no ground scene
        NetworkScene scene("t");
        Object player;
        player.setNetworkId(NetworkId(9));
        scene.setPlayer(&player);
        Game::setScene(&scene);                                                        // the SCENE_CHANGED announcement ends with updateHudSceneType
        CHECK_EQ(Game::getHudSceneType(), 0);                                          // ground: no creature in a seat
        CHECK(!Game::isSpaceInterface());
        CHECK(!Game::isSceneLoading());                                                // not a GroundScene
        Game::invalidateHudSceneType();
        CHECK_EQ(Game::getHudSceneType(), 2);
        Game::updateHudSceneType();
        CHECK_EQ(Game::getHudSceneType(), 0);
        Game::setScene(nullptr);
        CHECK_EQ(Game::getHudSceneType(), 0);
        CHECK_EQ(Game::getSceneChangedCount() > 0, true);
    }

    void testCleanupTimerAndBits()
    {
        std::printf("-- scheduleSceneCleanup, the feature bits, the install argument\n");
        CHECK(!Game::isSceneCleanupScheduled());
        Game::scheduleSceneCleanup();
        CHECK(Game::isSceneCleanupScheduled());
        NetworkScene scene("t");
        Object player;
        scene.setPlayer(&player);
        Game::setScene(&scene);                                                        // setScene clears the enable flag
        CHECK(!Game::isSceneCleanupScheduled());
        Game::setScene(nullptr);

        CHECK_EQ(Game::getGameFeatureBits(), 0u);
        Game::setGameFeatureBits(0x1234u);
        Game::setSubscriptionFeatureBits(0x5u);
        CHECK_EQ(Game::getGameFeatureBits(), 0x1234u);
        CHECK_EQ(Game::getSubscriptionFeatureBits(), 0x5u);
        CHECK_EQ(Game::getInstallArgument(), 0);

        // the cell access hook: the world cell is always accessible without a player creature
        CellProperty::install();
        if (CellProperty::getWorldCellProperty())
            CHECK(Game::isCellAccessAllowed(*CellProperty::getWorldCellProperty()));
        CellProperty::remove();
    }

    void testBindingsReport()
    {
        std::printf("-- SwgCuiCoreBindings\n");
        SwgCuiCoreHost::reset();
        SwgCuiCoreBindings::install();
        const std::vector<std::string> unbound = SwgCuiCoreBindings::getUnboundHooks();
        std::string list;
        for (size_t i = 0; i < unbound.size(); ++i)
            list += (i ? " " : "") + unbound[i];
        std::printf("   unbound hooks: %s\n", list.c_str());
        const SwgCuiCoreHost::Services &s = SwgCuiCoreHost::services();
        CHECK(s.isSpaceInterface && s.isSceneLoading && s.isSameCharacterAsLast && s.setDone && s.cleanupScene && s.scheduleSceneCleanup && s.announceSceneChanged);
        CHECK(s.getHudSceneType && s.isSpaceSceneId && s.resetResourceIcons && s.resetDraftSchematics && s.clearLastRegion && s.saveUserOptions && s.setUserOptionsFileName);
        CHECK(s.customerServiceGameStart && s.communityGameStart && s.chatLogGameStart && s.resetShipWeaponGroups && s.resetAwayFromKeyboard && s.loadClientText);
        CHECK(s.loadMatchMakingSettings && s.alterAudio && s.printToChat && s.enqueueCommand && s.formatCurrentDate);
        CHECK(s.installAvatarCreationHelper && s.removeAvatarCreationHelper);     // SwgCuiAvatarCreationHelper::install / remove
        // updateHudCursor is bound: UIManager::SetCursorSet reloads the "ui_rebel_final" canvas with the texture of the interface kind
        CHECK(static_cast<bool>(s.updateHudCursor));
        {
            struct ReloadCanvas : UICanvas
            {
                std::vector<std::string> *log;
                explicit ReloadCanvas(std::vector<std::string> *l) : UICanvas(UISize(32, 32)), log(l) {}
                void Reload(const UINarrowString &name) { log->push_back(name); }
                UIBaseObject *Clone() const { return nullptr; }
            };
            struct Factory : UICanvasFactory
            {
                std::vector<std::string> log;
                UICanvas *createCanvas(const UINarrowString &, const UINarrowString &) { return new ReloadCanvas(&log); }
            } factory;
            UIManager::gUIManager().AddCanvasFactory(&factory);
            CHECK(UIManager::gUIManager().GetCanvas(UIUnicode::narrowToWide("ui_rebel_final")) != nullptr);
            UIManager::gUIManager().GetCanvas(UIUnicode::narrowToWide("ui_other"));
            s.updateHudCursor(true);
            s.updateHudCursor(false);
            UIManager::gUIManager().SetCursorSet("ui_rebel_final", "texture/x.dds");
            UIManager::gUIManager().RemoveCanvasFactory(&factory);
            CHECK_EQ(factory.log.size(), static_cast<size_t>(3));
            if (factory.log.size() == 3)
            {
                CHECK(factory.log[0] == "texture/ui_rebel_final_space.dds");
                CHECK(factory.log[1] == "texture/ui_rebel_final.dds");
                CHECK(factory.log[2] == "texture/x.dds");
            }
        }
        // the ones this binding does not bind stay unbound and are listed (resetChatRooms is bound: it is CuiChatRoomManager::reset)
        CHECK(!s.resetInventoryState && s.resetChatRooms && !s.setActionManagerSceneType && !s.mfdStatusUpdate && !s.getGameInputMap && !s.loadCuiSettings);
        // the hooks are the Game functions themselves
        CHECK(s.isSpaceSceneId("space_x") && !s.isSpaceSceneId("naboo"));
        CHECK_EQ(s.getHudSceneType(), Game::getHudSceneType());
        // a player path through the login host binding
        SwgCuiCoreHost::reset();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    // plain Objects (the players of the scenes): the NetworkIdManager, AlterScheduler and world cell collaborators are not under test
    PerThreadData::install();
    Transform::install();
    MemoryBlockManager::install(false);
    ObjectExternals::resetHooks();
    Object::install(false);
    StubGraphicsApi::install();                                                    // Game::setScene hands the brightness / contrast / gamma to Graphics
    ObjectExternals::Hooks &hooks = ObjectExternals::hooks();
    hooks.networkIdManagerAddObject = [](Object *) {};
    hooks.networkIdManagerRemoveObject = [](Object *) {};
    hooks.alterSchedulerRemoveObject = [](Object *) {};
    hooks.getWorldCellProperty = []() -> CellProperty * { return nullptr; };
    testSceneKind();
    testPlayerPath();
    testCleanupTimerAndBits();
    testBindingsReport();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
