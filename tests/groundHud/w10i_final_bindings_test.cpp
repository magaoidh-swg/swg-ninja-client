// w10i_final_bindings_test -- the bindings between the ground HUD libraries and the older screen libraries, with expectations derived by
// hand from the behaviour of the original client (no client install needed):
//   * the profanity flag: Game::isProfanityFiltered / setProfanityFiltered, the one value the combat HUD, the default command
//     parser ("filter") and the bazaar client read;
//   * ConfigClientGame's profanityFiltered (default true), targetingRangeGround / Space (160 / 2048) and Game::getTargetingRange
//     (isSpaceInterface ? space : ground);
//   * CombatHud::Services over a NetworkScene with a player CreatureObject (Game, the look-at target +0x598, posture 13 / 14,
//     the count +0x378, condition bit 8 at +0x38c, the localized name, the world position, the newbie hall check);
//   * SwgCuiCommandParserDefault::Host: the "filter" toggle, quitBlocked, the player mood read.
#include "TestHarness.h"

#include "AbstractFile.h"
#include "AuctionManagerClientBinding.h"
#include "CachedNetworkId.h"
#include "Callback.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "CombatHudHost.h"
#include "ConfigClientGame.h"
#include "ConfigFile.h"
#include "CreatureBuildingInstall.h"
#include "CreatureObject.h"
#include "Fatal.h"
#include "Game.h"
#include "GroundHudBindings.h"
#include "LocalizationManager.h"
#include "MemoryBlockManager.h"
#include "NetworkIdManager.h"
#include "NetworkScene.h"
#include "ObjectExternals.h"
#include "ObjectNotification.h"
#include "PerThreadData.h"
#include "StubGraphicsApi.h"
#include "SwgCuiCommandParserDefault.h"
#include "Transform.h"
#include "UnicodeUtils.h"

#include <cfloat>
#include <cmath>
#include <cstdio>

namespace
{
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return nullptr; }
    };

    bool isNear(float a, float b) { return std::fabs(a - b) < 1e-4f; }

    // ---- 1. the profanity flag and the [ClientGame] keys ------------------------------------------------------------------------------------------------------------
    void testConfigAndProfanity()
    {
        std::printf("-- ConfigClientGame profanityFiltered / targeting ranges, Game::isProfanityFiltered / setProfanityFiltered\n");
        ConfigClientGame::installDefaults();
        CHECK(ConfigClientGame::getProfanityFiltered());                             // getKeyBool(..., true)
        CHECK(isNear(ConfigClientGame::getTargetingRangeGround(), 160.0f));
        CHECK(isNear(ConfigClientGame::getTargetingRangeSpace(), 2048.0f));
        CHECK(Game::isProfanityFiltered());                                          // before Game::install: the configuration default

        ConfigFile config;
        config.loadString("[ClientGame]\n\tprofanityFiltered=0\n\ttargetingRangeGround=64.5\n\ttargetingRangeSpace=1000\n", ".", "<w10i final>");
        ConfigClientGame::install(config);
        CHECK(!ConfigClientGame::getProfanityFiltered());
        CHECK(isNear(ConfigClientGame::getTargetingRangeGround(), 64.5f));
        CHECK(isNear(ConfigClientGame::getTargetingRangeSpace(), 1000.0f));
        CHECK(!Game::isSpaceInterface());                                            // no scene, no player: the ground range
        CHECK(isNear(Game::getTargetingRange(), 64.5f));

        // one flag for every reader
        CHECK(CombatHud::isProfanityFiltered() == Game::isProfanityFiltered());
        Game::setProfanityFiltered(false);
        CHECK(!CombatHud::isProfanityFiltered());
        CHECK(!AuctionManagerClientBinding::get().isProfanityFiltered());
        SwgCuiCommandParserDefault::Host &parser = SwgCuiCommandParserDefault::host();
        CHECK(parser.isProfanityFiltered && parser.setProfanityFiltered);
        if (parser.isProfanityFiltered && parser.setProfanityFiltered)
        {
            CHECK(!parser.isProfanityFiltered());
            parser.setProfanityFiltered(!parser.isProfanityFiltered());                 // the "filter" command toggles it
            CHECK(Game::isProfanityFiltered());
            CHECK(CombatHud::isProfanityFiltered());
            CHECK(AuctionManagerClientBinding::get().isProfanityFiltered());
        }
        CHECK(isNear(CombatHud::getTargetingRange(), 64.5f));
        CHECK(parser.quitBlocked && !parser.quitBlocked());                           // the flag is 0 without Game::install
        CHECK(parser.performAction && parser.localize && parser.copyToClipboard && parser.quitGame);
        ConfigClientGame::installDefaults();
    }

    // ---- 2. the combat HUD without a player ----------------------------------------------------------------------------------------------------------------------------
    void testNoPlayer()
    {
        std::printf("-- CombatHud::Services without a scene\n");
        CombatHud::clearUnimplementedReports();
        CHECK(!CombatHud::hasPlayer());
        CHECK(!CombatHud::hasPlayerCreature());
        CHECK(CombatHud::getPlayerLookAtTarget() == CombatHud::InvalidObjectId);
        CHECK(CombatHud::getPlayerPrimaryDefender() == CombatHud::InvalidObjectId);
        CHECK(CombatHud::getPlayerCreatureId() == CombatHud::InvalidObjectId);
        CHECK(!CombatHud::isPlayerIncapacitated());
        CHECK(!CombatHud::isPlayerInNewbieHall());
        CHECK(!CombatHud::getObjectFacts(424242).exists);
        CHECK(CombatHud::getObjectLocalizedName(424242).empty());
        CHECK(!CombatHud::isPlayerCreature(nullptr));
        // none of the bound queries reports UNIMPLEMENTED
        CHECK(CombatHud::unimplementedReports().empty());
        for (std::set<std::string>::const_iterator it = CombatHud::unimplementedReports().begin(); it != CombatHud::unimplementedReports().end(); ++it)
            std::printf("   unexpected UNIMPLEMENTED: %s\n", it->c_str());
    }

    // ---- 3. the combat HUD over a player creature and a target --------------------------------------------------------------------------------------------------------
    void testPlayerWorld()
    {
        std::printf("-- CombatHud::Services over a player CreatureObject and a target (Game::getPlayerCreature)\n");
        ClientCreatureObjectTemplate creatureTemplate("object/creature/test/shared_w10i_final.iff");
        CreatureObject *const player = new CreatureObject(&creatureTemplate);
        player->setNetworkId(NetworkId(9100));
        player->setObjectName(Unicode::narrowToWide("Player One"));
        CreatureObject *const target = new CreatureObject(&creatureTemplate);
        target->setNetworkId(NetworkId(9200));
        target->setObjectName(Unicode::narrowToWide("Target Two"));
        NetworkScene scene("w10i_final");
        scene.setPlayer(player);
        Game::setScene(&scene);
        CombatHud::clearUnimplementedReports();

        CHECK(CombatHud::hasPlayer());
        CHECK(CombatHud::hasPlayerCreature());
        CHECK(CombatHud::getPlayerCreatureId() == 9100);
        CHECK(CombatHud::isPlayerCreature(player));
        CHECK(!CombatHud::isPlayerCreature(target));
        CHECK(!CombatHud::isSpace());                                                 // no seat
        CHECK(!CombatHud::isPlayerInNewbieHall());                                    // no parent cell (the world)

        // the look-at target (+0x598) is the raw id; the facts resolve it
        CHECK(CombatHud::getPlayerLookAtTarget() == CombatHud::InvalidObjectId);
        player->setLookAtTarget(CachedNetworkId(NetworkId(9200)));
        CHECK(CombatHud::getPlayerLookAtTarget() == 9200);
        CombatHud::ObjectFacts facts = CombatHud::getObjectFacts(9200);
        CHECK(facts.exists && facts.isTangible && facts.isCreature);
        CHECK(!facts.isDead && !facts.invulnerable && !facts.hasMaxHitPoints);
        CHECK(Unicode::wideToNarrow(CombatHud::getObjectLocalizedName(9200)) == "Target Two");
        target->setVisualPosture(14);                                                 // dead
        target->setCondition(0x100);                                                  // condition bit 8: invulnerable
        facts = CombatHud::getObjectFacts(9200);
        CHECK(facts.isDead && facts.invulnerable);
        player->setLookAtTarget(CachedNetworkId(NetworkId(9300)));                    // an id nobody has: still answered (the window hides only on cms_invalid)
        CHECK(CombatHud::getPlayerLookAtTarget() == 9300);
        CHECK(!CombatHud::getObjectFacts(9300).exists);

        // incapacitation: posture 13 and the count (+0x378) is the time left
        CHECK(!CombatHud::isPlayerIncapacitated());
        player->setVisualPosture(13);
        CHECK(CombatHud::isPlayerIncapacitated());
        ClientObjectExternals::hooks().getSinglePlayer = []() { return true; };      // TangibleObject::setCount writes only in the single player mode
        player->setCount(7);
        ClientObjectExternals::hooks().getSinglePlayer = []() { return false; };
        CHECK_EQ(CombatHud::getPlayerIncapacitationCount(), 7);
        CHECK(CombatHud::getPlayerPrimaryDefender() == CombatHud::InvalidObjectId);   // no defenders

        // the position the target brackets measure from
        player->setPosition_p(Vector(1.5f, -2.0f, 30.25f));
        float position[3] = { 0.0f, 0.0f, 0.0f };
        CombatHud::getPlayerPosition(position);
        CHECK(isNear(position[0], 1.5f) && isNear(position[1], -2.0f) && isNear(position[2], 30.25f));

        // the "mood" command of the default parser reads the player creature's mood
        SwgCuiCommandParserDefault::Host &parser = SwgCuiCommandParserDefault::host();
        CHECK(parser.hasPlayerCreature && parser.hasPlayerCreature());
        CHECK(parser.getPlayerMood && parser.getPlayerMood() == player->getMood());

        CHECK(CombatHud::unimplementedReports().empty());
        for (std::set<std::string>::const_iterator it = CombatHud::unimplementedReports().begin(); it != CombatHud::unimplementedReports().end(); ++it)
            std::printf("   unexpected UNIMPLEMENTED: %s\n", it->c_str());

        Game::setScene(nullptr);
        CHECK(!CombatHud::hasPlayerCreature());
        delete target;
        delete player;
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    FoundationDebug::setReportSink([](int, const char *text) { std::printf("REPORT %s\n", text); });
    {   // the retail client runs the x87 in 24 bit precision
        unsigned int cw = 0;
        _controlfp_s(&cw, _PC_24, _MCW_PC);
    }
    PerThreadData::install();
    Transform::install();
    MemoryBlockManager::install(false);
    ObjectExternals::resetHooks();
    Object::install(false);
    StubGraphicsApi::install();
    {
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(new NullFileFactory, locales, false);
    }
    ClientObjectExternals::resetHooks();
    ObjectExternals::hooks().networkIdManagerAddObject = [](Object *o) { NetworkIdManager::addObject(*o); };
    ObjectExternals::hooks().networkIdManagerRemoveObject = [](Object *o) { NetworkIdManager::removeObject(*o); };
    ClientObjectExternals::hooks().getObjectById = [](const NetworkId &id) -> Object * { return NetworkIdManager::getObjectById(id); };
    CreatureBuildingInstall::installCreatureBuilding();
    Callback::install();
    struct NullNotification : public ObjectNotification
    {
        virtual void addToWorld(Object &) const {}
    };
    ClientObjectExternals::hooks().getTangibleNotification = []() -> const ObjectNotification * { static NullNotification n; return &n; };
    ClientObjectExternals::hooks().volumeContainerRecalculate = [](Property *) {};
    ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
    ObjectExternals::hooks().getWorldCellProperty = []() -> CellProperty * { return nullptr; };

    // the bindings under test: the ground HUD install binds the combat HUD queries and the default parser's hooks
    CombatHud::reset();
    SwgCuiCommandParserDefault::resetHost();
    ConfigFile clientConfig;
    clientConfig.loadString("[ClientGame]\n\thudDisabled=0\n", ".", "<w10i final client>");
    GroundHudBindings::install(clientConfig);

    testConfigAndProfanity();
    testNoPlayer();
    testPlayerWorld();

    std::printf("\n%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
