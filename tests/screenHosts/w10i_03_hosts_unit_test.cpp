// w10i_03_hosts_unit_test.cpp -- behaviour tests of the production screen hosts with expectations written by hand (no assets):
//   * GameObjectTypeNames  * RadialMenuRanges (loader)
//   * ClientScreenHosts::installAll / removeAll: every screen host is the production host afterwards, none is the library default (the "host-is-default probe")
//   * the production hosts over a scripted game world (a NetworkScene with a player object, client objects in containers, the recording command queue, the system message
//     manager): inventory, chat window, world overlays, alarm clock, trade, craft manager, mission, dialogs, datapad, social, auction, community, prose variables
#include "TestHarness.h"

#include "ResourceTestSupport.h"

#include "TreeFileFactory.h"

#include "AlarmManager.h"
#include "Callback.h"
#include "CachedNetworkId.h"
#include "ObjectNotification.h"
#include "ClientCommandQueue.h"
#include "ClientCreatureObjectTemplate.h"
#include "CreatureBuildingInstall.h"
#include "CreatureObject.h"
#include "SwgCuiCharacterHost.h"
#include "ScreenHostsInternal.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ClientScreenHosts.h"
#include "ConfigFile.h"
#include "DataTableManager.h"
#include "ExamineHost.h"
#include "ContainedByProperty.h"
#include "Command.h"
#include "CommandTable.h"
#include "Crc.h"
#include "CuiChatHost.h"
#include "CuiCraftManagerHost.h"
#include "CuiDialogsHost.h"
#include "CuiMediatorHost.h"
#include "CuiMessageBox.h"
#include "CuiMissionHost.h"
#include "CuiOverlayHost.h"
#include "CuiPreferences.h"
#include "CuiSettings.h"
#include "CuiStringVariablesManager.h"
#include "CuiSystemMessageManager.h"
#include "Fatal.h"
#include "Game.h"
#include "GameObjectTypeNames.h"
#include "CuiMenuInfoHelper.h"
#include "CuiRadialMenuManager.h"
#include "IffSource.h"
#include "InventoryHost.h"
#include "MemoryBlockManager.h"
#include "NetworkScene.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "RadialMenuRanges.h"
#include "SocialHost.h"
#include "StubGraphicsApi.h"
#include "SwgCuiAuctionHost.h"
#include "SwgCuiCommunityHost.h"
#include "SwgCuiDatapadHost.h"
#include "SwgCuiTradeHost.h"
#include "Transceiver.h"
#include "Transform.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UIVolumePage.h"
#include "VolumeContainer.h"
#include "VolumeContainmentProperty.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <memory>

using namespace ResTest;

namespace
{
    // ---- a data table image (FORM DTII/0001): columns, type specs ("s" string, "f" float, "i" int) and the rows, as the client's .iff files hold them -----------------------
    namespace iffw
    {
        void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
        void le32(std::string &s, uint32_t v) { for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xFF); }
        void cstr(std::string &s, const std::string &v) { s += v; s += '\0'; }
        std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); s += payload; return s; }
        std::string form(const char *type, const std::string &children)
        {
            std::string s("FORM", 4);
            be32(s, static_cast<uint32_t>(children.size() + 4));
            s += std::string(type, 4);
            s += children;
            return s;
        }
        typedef std::vector<std::string> Row;
        std::string table(const Row &cols, const Row &types, const std::vector<Row> &rows)
        {
            std::string colsP;
            le32(colsP, static_cast<uint32_t>(cols.size()));
            for (size_t i = 0; i < cols.size(); ++i)
                cstr(colsP, cols[i]);
            std::string typeP;
            for (size_t i = 0; i < types.size(); ++i)
                cstr(typeP, types[i]);
            std::string rowsP;
            le32(rowsP, static_cast<uint32_t>(rows.size()));
            for (size_t r = 0; r < rows.size(); ++r)
                for (size_t c = 0; c < cols.size(); ++c)
                {
                    const std::string v = c < rows[r].size() ? rows[r][c] : std::string();
                    if (types[c][0] == 's')
                        cstr(rowsP, v);
                    else if (types[c][0] == 'f')
                    {
                        const float f = static_cast<float>(std::atof(v.c_str()));
                        uint32_t bits;
                        std::memcpy(&bits, &f, sizeof(bits));
                        le32(rowsP, bits);
                    }
                    else
                        le32(rowsP, static_cast<uint32_t>(std::atoi(v.c_str())));
                }
            return form("DTII", form("0001", chunk("COLS", colsP) + chunk("TYPE", typeP) + chunk("ROWS", rowsP)));
        }
    }

    // a version 1 string table file image (string/en/<table>.stf) held in memory
    struct StfEntry
    {
        unsigned int id;
        std::string text;
        std::string name;
    };
    void put32(std::vector<unsigned char> &v, unsigned int x)
    {
        for (int i = 0; i < 4; ++i)
            v.push_back(static_cast<unsigned char>(x >> (8 * i)));
    }
    std::vector<unsigned char> makeStf(const std::vector<StfEntry> &entries)
    {
        std::vector<unsigned char> v;
        put32(v, 0xabcd);
        v.push_back(1);
        put32(v, 100);
        put32(v, static_cast<unsigned int>(entries.size()));
        for (size_t i = 0; i < entries.size(); ++i)
        {
            put32(v, entries[i].id);
            put32(v, 0);
            put32(v, static_cast<unsigned int>(entries[i].text.size()));
            for (size_t k = 0; k < entries[i].text.size(); ++k)
            {
                v.push_back(static_cast<unsigned char>(entries[i].text[k]));
                v.push_back(0);
            }
        }
        for (size_t i = 0; i < entries.size(); ++i)
        {
            put32(v, entries[i].id);
            put32(v, static_cast<unsigned int>(entries[i].name.size()));
            for (size_t k = 0; k < entries[i].name.size(); ++k)
                v.push_back(static_cast<unsigned char>(entries[i].name[k]));
        }
        return v;
    }

    class MapProvider : public IffProvider
    {
    public:
        std::map<std::string, std::string> files;
        virtual bool exists(const std::string &p) const { return files.count(p) != 0; }
        virtual bool read(const std::string &p, std::vector<uint8_t> &out) const
        {
            std::map<std::string, std::string>::const_iterator i = files.find(p);
            if (i == files.end())
                return false;
            out.assign(i->second.begin(), i->second.end());
            return true;
        }
    };

    bool isNear(float a, float b) { return std::fabs(a - b) < 1e-4f; }

    void registerCommand(const char *name)
    {
        Command c;
        c.m_commandName = name;
        c.m_commandHash = Crc::normalizeAndCalculate(name);
        c.m_defaultPriority = Command::CP_Default;
        c.m_visibleToClients = 1;
        c.m_targetType = 0;
        const_cast<CommandTable::CommandMap &>(CommandTable::getCommandMap())[c.m_commandHash] = c;
    }

    // a table with three rows: name, range, description, flag (the layout of radial_menu.iff)
    std::string radialTable()
    {
        std::vector<iffw::Row> rows;
        iffw::Row r0; r0.push_back("none"); r0.push_back("0.0"); r0.push_back("zero"); r0.push_back("0"); rows.push_back(r0);
        iffw::Row r1; r1.push_back("examine"); r1.push_back("8.5"); r1.push_back("see"); r1.push_back("1"); rows.push_back(r1);
        iffw::Row r2; r2.push_back("use"); r2.push_back("2.25"); r2.push_back("do"); r2.push_back("1"); rows.push_back(r2);
        iffw::Row cols; cols.push_back("name"); cols.push_back("range"); cols.push_back("desc"); cols.push_back("flag");
        iffw::Row types; types.push_back("s"); types.push_back("f"); types.push_back("s"); types.push_back("i");
        return iffw::table(cols, types, rows);
    }

    // ---- 1. GameObjectTypeNames -----------------------------------------------------------------------------------------------------------------------------------
    void testTypeNames()
    {
        std::printf("-- GameObjectTypeNames: getName, getLocalizedName, the key list (the table)\n");
        const std::vector<int> keys = GameObjectTypeNames::getKeys();
        CHECK_EQ(static_cast<int>(keys.size()), 212);                    // 213 stores, 0x80005 twice
        bool ascending = true;
        for (size_t i = 1; i < keys.size(); ++i)
            ascending = ascending && keys[i - 1] < keys[i];
        CHECK(ascending);
        CHECK_EQ(keys.front(), 0);
        CHECK_STR(GameObjectTypeNames::getName(0).c_str(), "none");
        CHECK_STR(GameObjectTypeNames::getName(1).c_str(), "corpse");
        CHECK_STR(GameObjectTypeNames::getName(5).c_str(), "static");     // 5 -> s_static_018df8c4, 8 -> s_loadbeacon_018df8b8
        CHECK_STR(GameObjectTypeNames::getName(8).c_str(), "loadbeacon");
        CHECK_STR(GameObjectTypeNames::getName(0x200a).c_str(), "misc_food");
        CHECK_STR(GameObjectTypeNames::getName(0x2000c).c_str(), "weapon_ranged_rifle");
        CHECK_STR(GameObjectTypeNames::getName(0x40005).c_str(), "component_electronics");
        CHECK_STR(GameObjectTypeNames::getName(0x80001).c_str(), "powerup_weapon_melee");
        CHECK_STR(GameObjectTypeNames::getName(0x100003).c_str(), "powerup_armor_misc");
        CHECK_STR(GameObjectTypeNames::getName(0x400000).c_str(), "resource_container");
        CHECK_STR(GameObjectTypeNames::getName(0x40000c).c_str(), "resource_container_pseudo");
        CHECK_STR(GameObjectTypeNames::getName(0x20000006).c_str(), "ship_mining_asteroid_dynamic");
        CHECK_STR(GameObjectTypeNames::getName(0x4000000d).c_str(), "ship_component_missilepack");
        CHECK_STR(GameObjectTypeNames::getName(0x100).c_str(), "armor");
        CHECK_STR(GameObjectTypeNames::getName(0x2000).c_str(), "misc");
        CHECK_STR(GameObjectTypeNames::getName(0x2001).c_str(), "misc_ammunition");
        CHECK_STR(GameObjectTypeNames::getName(0x20000103).c_str(), "cybernetic_torso");
        CHECK_STR(GameObjectTypeNames::getName(0x7777).c_str(), "unknown");
        // every name is unique and non empty
        std::set<std::string> names;
        for (size_t i = 0; i < keys.size(); ++i)
            names.insert(GameObjectTypeNames::getName(keys[i]));
        CHECK_EQ(static_cast<int>(names.size()), 212);

        // the localized name is the "got_n" string table text of the canonical name, cached
        MemoryFileFactory *const files = new MemoryFileFactory;
        std::vector<StfEntry> entries;
        StfEntry misc;
        misc.id = 1;
        misc.name = "misc";
        misc.text = "Miscellaneous";
        entries.push_back(misc);
        files->add("string/en/got_n.stf", makeStf(entries));
        if (LocalizationManager::isInstalled())
            LocalizationManager::remove();
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(files, locales, false);
        GameObjectTypeNames::resetLocalizedCache();
        CHECK_STR(N(GameObjectTypeNames::getLocalizedName(0x2000)).c_str(), "Miscellaneous");
        CHECK(&GameObjectTypeNames::getLocalizedName(0x2000) == &GameObjectTypeNames::getLocalizedName(0x2000));   // the cache entry
        LocalizationManager::remove();
        installLocalization();
    }

    // ---- 2. RadialMenuRanges ----------------------------------------------------------------------------------------------------------------------------------------
    void testRadialRanges(MapProvider &provider)
    {
        std::printf("-- RadialMenuRanges loads datatables/player/radial_menu.iff (column 1 by row) looks the type up\n");
        provider.files["datatables/player/radial_menu.iff"] = radialTable();
        RadialMenuRanges::reset();
        float range = -1.0f;
        CHECK(RadialMenuRanges::getRangeForMenuType(1, range));
        CHECK(isNear(range, 8.5f));
        CHECK(RadialMenuRanges::getRangeForMenuType(2, range));
        CHECK(isNear(range, 2.25f));
        CHECK(RadialMenuRanges::getRangeForMenuType(0, range));
        CHECK(isNear(range, 0.0f));
        range = 123.0f;
        CHECK(!RadialMenuRanges::getRangeForMenuType(3, range));
        CHECK(isNear(range, 123.0f));                                // untouched on a miss
        CHECK(!RadialMenuRanges::getRangeForMenuType(-1, range));
        CHECK_EQ(RadialMenuRanges::getRowCount(), 3);
        provider.files.erase("datatables/player/radial_menu.iff");
    }

    // ---- the scripted world ---------------------------------------------------------------------------------------------------------------------------------------------
    struct World
    {
        World() : scene("w10i_03")
        {
            player.setNetworkId(NetworkId(9001));
            scene.setPlayer(&player);
            Game::setScene(&scene);
        }
        ~World() { Game::setScene(nullptr); }
        NetworkScene scene;
        Object player;
    };

    ClientObject *makeClientObject(int64_t id, const char *name)
    {
        ClientObject *const o = new ClientObject(new ClientObjectTemplate("object/test/shared_unit.iff"));
        o->setNetworkId(NetworkId(id));
        if (!o->getContainedByProperty())
            o->addProperty(*new ContainedByProperty(*o, nullptr));
        if (name)
            o->setObjectName(Unicode::narrowToWide(name));
        return o;
    }

    // ---- 3. installAll / removeAll ---------------------------------------------------------------------------------------------------------------------------------------
    void testInstall(ConfigFile &config)
    {
        std::printf("-- ClientScreenHosts::installAll / removeAll: every screen host is a production host, none is the default\n");
        CHECK(!ClientScreenHosts::isInstalled());
        CHECK_EQ(static_cast<int>(ClientScreenHosts::getDefaultHostNames().size()), 16);
        CHECK(ClientScreenHosts::getInstalledHostNames().empty());
        ClientScreenHosts::installAll(&config);
        CHECK(ClientScreenHosts::isInstalled());
        CHECK_EQ(static_cast<int>(ClientScreenHosts::getInstalledHostNames().size()), 16);
        CHECK(ClientScreenHosts::getDefaultHostNames().empty());          // the host-is-default probe
        CHECK(ScreenHostsInternal::isDroidCommandHostInstalled());         // installed beside the list (the host count stays 16)
        // the managers: 43 steps of CuiManagerManager::install / remove / update were plugged at original addresses by (later packages add theirs: the combat manager's
        // two), none of them was rejected as unknown
        CHECK(ScreenHostsInternal::getBoundManagerStepCount() >= 43);
        CHECK_EQ(ScreenHostsInternal::getRejectedManagerStepCount(), 0);
        // the radial menu range check reaches RadialMenuRanges and getFirstParentInWorld
        CHECK(static_cast<bool>(CuiMenuInfoHelper::services().getRangeForMenuType));
        CHECK(static_cast<bool>(CuiRadialMenuManager::host().getTopmostContainer));
        {
            float viaService = -1.0f, direct = -2.0f;
            const bool a = CuiMenuInfoHelper::services().getRangeForMenuType(1, viaService);
            const bool b = RadialMenuRanges::getRangeForMenuType(1, direct);
            CHECK(a == b && (!a || viaService == direct));
        }
        ClientScreenHosts::installAll(&config);                          // idempotent
        CHECK_EQ(static_cast<int>(ClientScreenHosts::getInstalledHostNames().size()), 16);
        // the late host (the prose variables) is installed by installAfterGame as well
        ClientScreenHosts::installAfterGame();
        CHECK(CuiStringVariablesManager::getHost() != nullptr);
        ClientScreenHosts::removeAll();
        CHECK(!ClientScreenHosts::isInstalled());
        CHECK(!ScreenHostsInternal::isDroidCommandHostInstalled());
        CHECK(!CuiMenuInfoHelper::services().getRangeForMenuType);
        CHECK(!CuiRadialMenuManager::host().getTopmostContainer);
        CHECK(!CuiMediatorHost::services().getFirstParentInWorld);
        CHECK_EQ(static_cast<int>(ClientScreenHosts::getDefaultHostNames().size()), 16);
        ClientScreenHosts::installAll(&config);
    }

    // ---- 4. the inventory host --------------------------------------------------------------------------------------------------------------------------------------------
    void testInventoryHost(MapProvider &provider)
    {
        std::printf("-- InventoryHost: Game, ContainerInterface::getFirstParentInWorld, the preferences and settings stores, the radial menu ranges, the type names\n");
        World world;
        InventoryHost &host = InventoryHost::get();
        CHECK(host.getPlayer() == &world.player);
        CHECK(host.getPlayerCreature() == nullptr);                       // a plain Object is no creature
        CHECK(!host.isSinglePlayer());
        CHECK(!host.isContainerRangeCheckDisabled());                     // [ClientGame] 0fd345d9 is not in the test configuration

        // the containment chain: item in bag in crate; nothing is in the world, so the walk ends at the crate
        ClientObject *const crate = makeClientObject(7001, "crate");
        ClientObject *const bag = makeClientObject(7002, "bag");
        ClientObject *const item = makeClientObject(7003, "item");
        bag->getContainedByProperty()->setContainedBy(crate->getNetworkId(), true);
        item->getContainedByProperty()->setContainedBy(bag->getNetworkId(), true);
        CHECK(host.getFirstParentInWorld(*item) == crate);
        CHECK(host.getFirstParentInWorld(*bag) == crate);
        CHECK(host.getFirstParentInWorld(*crate) == crate);               // no container: the object itself
        // CuiMediator::update reaches the same function through the mediator host
        CHECK(static_cast<bool>(CuiMediatorHost::services().getFirstParentInWorld));
        CHECK(CuiMediatorHost::services().getFirstParentInWorld && CuiMediatorHost::services().getFirstParentInWorld(*item) == crate);

        // the radial menu range table
        provider.files["datatables/player/radial_menu.iff"] = radialTable();
        RadialMenuRanges::reset();
        float range = 0.0f;
        CHECK(host.getRangeForMenuType(1, range) && isNear(range, 8.5f));
        CHECK(!host.getRangeForMenuType(9, range));
        provider.files.erase("datatables/player/radial_menu.iff");

        // preferences: the object icon size is clamped to [0.5, 2.0] and read back
        host.setObjectIconSize(5.0f);
        CHECK(isNear(host.getObjectIconSize(), 2.0f));
        host.setObjectIconSize(0.1f);
        CHECK(isNear(host.getObjectIconSize(), 0.5f));
        CuiPreferences::setShowIconNames(true);
        CHECK(host.getShowIconNames());
        CuiPreferences::setAutoSortInventoryContents(true);
        CHECK(host.getAutoSortInventoryContents());
        CHECK(host.getObjectIconCallback() == &CuiPreferences::getObjectIconCallback());

        // settings: saved under the owner and read back; absent keys are false
        bool value = false;
        CHECK(!host.loadBoolSetting("inv", "open", value));
        host.saveBoolSetting("inv", "open", true);
        CHECK(host.loadBoolSetting("inv", "open", value) && value);
        int number = 0;
        host.saveIntSetting("inv", "column", 3);
        CHECK(host.loadIntSetting("inv", "column", number) && number == 3);
        CHECK(!host.loadIntSetting("inv", "missing", number));

        // the game object type name of an object (the template reports type 0: "none")
        MemoryFileFactory *const files = new MemoryFileFactory;
        std::vector<StfEntry> entries;
        StfEntry none;
        none.id = 1;
        none.name = "none";
        none.text = "Nothing";
        entries.push_back(none);
        files->add("string/en/got_n.stf", makeStf(entries));
        LocalizationManager::remove();
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(files, locales, false);
        GameObjectTypeNames::resetLocalizedCache();
        CHECK_STR(N(host.getObjectTypeLocalizedName(*item)).c_str(), "Nothing");
        CHECK_STR(N(host.getTypeLocalizedName(0)).c_str(), "Nothing");
        LocalizationManager::remove();
        installLocalization();

        delete item;
        delete bag;
        delete crate;
    }

    // ---- 5. the chat host --------------------------------------------------------------------------------------------------------------------------------------------------
    struct SystemSink
    {
        SystemSink() { callback.connect(*this, &SystemSink::onReceived, static_cast<CuiSystemMessageManager::Messages::Received *>(nullptr)); }
        void onReceived(const CuiSystemMessageManager::Messages::Received::Payload &data) { texts.push_back(N(data.translated)); }
        MessageDispatch::Callback callback;
        std::vector<std::string> texts;
    };

    void testChatHost()
    {
        std::printf("-- CuiChatHost: objects, Game, preferences, CuiSettings, the system message manager, the command queue, profanity\n");
        World world;
        CuiChatHost &host = CuiChatHost::get();
        ClientObject *const named = makeClientObject(7101, "Test Person");
        CHECK(host.getObjectById(7101) == named);
        CHECK(host.getObjectById(424242) == nullptr);
        CHECK(host.getNetworkId(named) == 7101);
        CHECK_STR(N(host.getLocalizedName(named)).c_str(), "Test Person");
        CHECK(host.getLocalizedName(nullptr).empty());
        CHECK(host.asCreature(named) == nullptr);                         // a ClientObject is no creature
        CHECK(!host.creatureHasPlayerObject(named));
        CHECK(!host.creatureIsAwayFromKeyBoard(named));
        CHECK(host.getPlayer() == &world.player);
        CHECK(host.getClientPlayer() == &world.player);                   // answers the NetworkScene's player as well
        CHECK(host.getPlayerCreature() == nullptr && host.getPlayerPilotedShip() == nullptr);
        CHECK(host.isNetworkScene());
        CHECK(!host.getSinglePlayer());
        CHECK(!host.hasPlayerObject());
        CHECK(!host.playerSpeaksLanguage(1) && !host.playerComprehendsLanguage(1));
        CHECK_EQ(static_cast<int>(host.getPlayerSpokenLanguage()), 0);
        CHECK(host.isProfanityFiltered());                                // [ClientGame] profanityFiltered, default true

        // preferences
        CuiPreferences::setShowAFKSpeech(false);
        CuiPreferences::setShowNPCSpeech(true);
        CuiPreferences::setChatAutoEmote(true);
        CHECK(!host.getShowAFKSpeech() && host.getShowNPCSpeech() && host.getChatAutoEmote());

        // CuiSettings
        int number = 0;
        std::string data;
        Unicode::String text;
        host.settingsSaveInteger("chat", "tab", 4);
        CHECK(host.settingsLoadInteger("chat", "tab", number) && number == 4);
        host.settingsSaveData("chat", "blob", "abc");
        CHECK(host.settingsLoadData("chat", "blob", data) && data == "abc");
        host.settingsSaveString("chat", "title", Unicode::narrowToWide("General"));
        CHECK(host.settingsLoadString("chat", "title", text) && N(text) == "General");
        CHECK(!host.settingsLoadInteger("chat", "absent", number));

        // the time of day is a real local time
        int hour = -1, minute = -1, second = -1;
        host.getLocalTime(hour, minute, second);
        CHECK(hour >= 0 && hour < 24 && minute >= 0 && minute < 60 && second >= 0 && second < 62);

        // the system message line goes to the system message manager
        CuiSystemMessageManager::install();
        SystemSink sink;
        host.sendFakeSystemMessage(Unicode::narrowToWide("hello"));
        CHECK_EQ(static_cast<int>(sink.texts.size()), 1);
        CHECK(!sink.texts.empty() && sink.texts[0] == "hello");

        // the spatial chat command is queued with the target and the text
        RecordingQueueHost queue;
        ClientCommandQueue::resetForTest();
        ClientCommandQueue::setHost(&queue);
        ClientCommandQueue::install();
        registerCommand("spatialChatInternal");
        host.enqueueSpatialChatCommand(Crc::normalizeAndCalculate("spatialChatInternal"), 7101, Unicode::narrowToWide("1 2 3 4 5 words"));
        CHECK_EQ(static_cast<int>(queue.sent.size()), 1);
        if (!queue.sent.empty())
            CHECK(queue.sent[0].hash == Crc::normalizeAndCalculate("spatialChatInternal") && queue.sent[0].target == 7101 && queue.sent[0].params == "1 2 3 4 5 words");
        ClientCommandQueue::setHost(nullptr);
        ClientCommandQueue::resetForTest();

        // the prose text with participants (names only: no Host for the objects is needed for a StringId made of plain text)
        const Unicode::String filtered = host.filterText(Unicode::narrowToWide("a clean sentence"));
        CHECK(N(filtered) == "a clean sentence");
        CHECK_STR(host.getUiLocale().c_str(), UIManager::gUIManager().GetLocale().c_str());

        CuiSystemMessageManager::remove();
        delete named;
    }

    // ---- 6. the overlay host -------------------------------------------------------------------------------------------------------------------------------------------
    void testOverlayHost()
    {
        std::printf("-- CuiOverlayHost: describe (Object / ClientObject accessors), findObject, preferences, the [ClientUserInterface] chat bubble keys, the damage numbers\n");
        World world;
        CuiOverlay::CuiOverlayHost &host = CuiOverlay::CuiOverlayHost::get();
        CHECK(host.getPlayer() == &world.player);
        CHECK(host.getPlayerCreature() == nullptr);
        CHECK(host.hasScene());
        CHECK(!host.getSinglePlayer());
        std::puts("  make");
        ClientObject *const object = makeClientObject(7201, "Overlay Object");
        std::puts("  made");
        CHECK(host.findObject(7201) == object);
        CHECK(host.findObject(1) == nullptr);
        std::puts("  describe");
        CuiOverlay::ObjectInfo info;
        CHECK(host.describe(object, info));
        std::puts("  described");
        CHECK(info.id == 7201 && info.isClientObject && !info.isCreature && !info.isTangible && !info.isShip);
        CHECK(N(info.name) == "Overlay Object");
        CHECK(!info.hasPlayerObject && !info.mounted && info.guildId == 0 && info.groupId == 0);
        CHECK(!host.describe(nullptr, info));
        CHECK(!host.groupHasMember(0, 7201));
        CHECK(!host.groupHasMember(555, 7201));                           // no such group object
        CHECK_EQ(host.getNumberOfChildObjects(object), 0);
        CHECK(host.getChildObject(object, 0) == nullptr);

        // preferences
        CuiPreferences::setDrawObjectNames(true);
        CuiPreferences::setDrawSelfName(true);
        CuiPreferences::setObjectNameRange(55.0f);
        const CuiOverlay::NamePreferences prefs = host.getNamePreferences();
        CHECK(prefs.drawObjectNames && prefs.drawSelfName && isNear(prefs.objectNameRange, 55.0f));

        // the chat bubble keys come from the configuration (the defaults of without a key)
        CHECK(!host.getChatBubblesMinimized() && host.getChatBubblesEnabled() && host.getChatBubbleEmotesEnabled());
        CHECK(isNear(host.getChatBubbleDurationScale(), 0.25f) && isNear(host.getChatBubbleDurationMin(), 2.0f) && isNear(host.getChatBubbleDurationMax(), 10.0f));
        CHECK(isNear(host.getChatBubbleFontSize(), 1.0f) && isNear(host.getChatBubbleRangeFactor(), 1.0f));
        CHECK_EQ(host.getChatBubblesMaxStackHeight(), 6);

        // render target and frame time are the graphics layer's
        int w = 0, h = 0;
        host.getRenderTargetSize(w, h);
        CHECK(w >= 0 && h >= 0);
        CHECK(host.getFrameTime() >= 0.0f);
        CHECK(host.getElapsedTime() >= 0.0f);
        delete object;
    }

    // ---- 7. the alarm host ---------------------------------------------------------------------------------------------------------------------------------------------
    void testAlarmHost()
    {
        std::printf("-- AlarmManager::Host: CuiUtils time, the system message, the per frame alter\n");
        CHECK(AlarmManager::getHost() != nullptr);
        AlarmManager::Host &host = *AlarmManager::getHost();
        const uint32_t now = static_cast<uint32_t>(std::time(nullptr));
        const uint32_t seconds = host.getSystemSeconds();
        CHECK(seconds >= now && seconds <= now + 2);
        CHECK(!host.formatDate(seconds).empty());
        CHECK(!host.formatTimeDuration(3725, false, true, true, true, false).empty());
        const int zone = host.getTimeZoneDifferenceFromUTC();
        CHECK(zone > -24 * 3600 - 1 && zone < 24 * 3600 + 1);

        AlarmManager::install();
        AlarmManager::resetNextAlarmIdForTest();
        CuiSystemMessageManager::install();
        SystemSink sink;
        const int id = AlarmManager::addAlarmIn(0, 5, Unicode::narrowToWide("wake up"), 0, false);
        CHECK(id != AlarmManager::invalidAlarmId);
        CHECK(AlarmManager::isAlarmIdValid(id));
        Unicode::String message;
        AlarmManager::getAlarmMessage(id, message);
        CHECK(N(message) == "wake up");
        Unicode::String expire;
        AlarmManager::getAlarmExpireTimeString(id, expire);
        CHECK(!expire.empty());
        ClientScreenHosts::update(1.0f);                                    // not due: nothing is said
        CHECK(AlarmManager::isAlarmIdValid(id));
        CHECK(AlarmManager::removeAlarm(id));
        CHECK(!AlarmManager::isAlarmIdValid(id));
        CuiSystemMessageManager::remove();
        AlarmManager::remove();
    }

    // ---- 8. trade, craft manager, mission, dialogs, datapad, social, auction, community, prose variables ------------------------------------------------------------------------
    void testOtherHosts(MapProvider &provider)
    {
        std::printf("-- the trade, craft manager, mission, dialogs, datapad, social, auction, community and prose variable hosts\n");
        World world;

        // trade
        provider.files["datatables/player/radial_menu.iff"] = radialTable();
        RadialMenuRanges::reset();
        float range = 0.0f;
        CHECK(SwgCuiTradeHost::get().getRangeForMenuType(2, range) && isNear(range, 2.25f));
        SwgCuiTradeHost::get().sendSystemMessage(Unicode::narrowToWide("ignored without the manager"));

        // auction
        SwgCuiAuctionHost &auction = SwgCuiAuctionHost::get();
        CHECK(auction.getRangeForMenuType(1, range) && isNear(range, 8.5f));
        NetworkId id;
        CHECK(auction.getPlayerNetworkId(id) && id.getValue() == 9001);
        float x = 1, y = 1, z = 1;
        CHECK(auction.getPlayerPosition(x, y, z) && isNear(x, 0.0f) && isNear(y, 0.0f) && isNear(z, 0.0f));
        CHECK(!auction.hasPlayerCreature());
        CHECK(auction.getGameObjectTypeKeys().size() == 212 && auction.getGameObjectTypeName(0x100) == "armor");
        CHECK(auction.getPlayerInventory() == nullptr && auction.getPlayerDatapad() == nullptr);
        CHECK(!auction.playerHasCommand("anything"));
        int cash = 5, bank = 5;
        CHECK(!auction.getPlayerMoney(cash, bank));                       // the plain Object player is no ClientObject
        provider.files.erase("datatables/player/radial_menu.iff");

        // craft manager: no controller on the plain player; the confirm preference
        CuiCraftManagerHost &craft = CuiCraftManagerHost::get();
        CHECK(!craft.isSinglePlayer());
        CHECK(!craft.hasController());
        CHECK_EQ(craft.getPlayerCraftingStage(), 0);
        CHECK_EQ(craft.getPlayerExperimentPoints(), 0);
        CHECK(craft.getCraftingStation() == nullptr);
        CuiPreferences::setConfirmCrafting(false);
        CHECK(!craft.getConfirmCrafting());
        CuiPreferences::setConfirmCrafting(true);
        CHECK(craft.getConfirmCrafting());

        // mission: the box messages of the manager's listener and the player
        CuiMissionHost &mission = CuiMissionHost::get();
        CHECK(!mission.hasPlayerController());
        CuiMissionHost::BoxMessage decoded;
        const CuiMessageBox::CompletedMessage completed(nullptr, CuiMessageBox::GBT_Ok);
        CHECK(mission.decodeBoxMessage(completed, decoded));
        CHECK(decoded.kind == CuiMissionHost::BoxMessage::K_completed && decoded.buttonType == 1 && decoded.box == nullptr);
        const CuiMessageBox::BoxMessage closed(nullptr, CuiMessageBox::Messages::CLOSED);
        CHECK(mission.decodeBoxMessage(closed, decoded) && decoded.kind == CuiMissionHost::BoxMessage::K_closed);
        const MessageDispatch::Message<int> other(MessageDispatch::MessageBase::makeMessageTypeFromString("something else"), 1);
        CHECK(!mission.decodeBoxMessage(other, decoded));
        CHECK(mission.getSceneId() == Game::getSceneId());
        Vector position;
        CHECK(mission.getPlayerPosition(position));
        Unicode::String position_label;

        // dialogs: the profile directory name is the login id of the player path, the frame counters are the graphics layer's
        CuiDialogsHost &dialogs = CuiDialogsHost::get();
        std::string directory;
        CHECK(dialogs.getProfileDirectoryName(directory) && directory == "default_temporary");
        CHECK(dialogs.getFrameTime() >= 0.0f);
        CHECK(dialogs.findPaletteVariable(NetworkId(31337), "/shared_owner/color") == nullptr);   // no such object
        {
            UIVolumePage *const volume = new UIVolumePage;
            volume->Attach(nullptr);
            dialogs.volumePageSetCellSize(*volume, UISize(20, 10));
            dialogs.volumePageSetCellPadding(*volume, UISize(3, 4));
            CHECK(volume->GetLastSelectedIndex() == dialogs.volumePageGetSelectedIndex(*volume));
            std::vector<UIWidget *> items;
            dialogs.volumePageGetItems(*volume, items);
            CHECK(items.empty());
            volume->Detach(nullptr);
        }

        // datapad: the settings of a mediator, the waypoint request
        SwgCuiDatapadHost &datapad = SwgCuiDatapadHost::get();
        CHECK(datapad.getPlayerObject() == &world.player);
        CHECK(datapad.getClientPlayer() == &world.player);
        CHECK(datapad.getCameraObject() == nullptr);                      // the test scene has no camera
        float horizontal = 1.0f, vertical = 1.0f;
        CHECK(!datapad.getCameraFieldOfView(horizontal, vertical));
        datapad.settingsSaveInteger("pad", "sort", 2);
        int number = 0;
        CHECK(datapad.settingsLoadInteger("pad", "sort", number) && number == 2);
        datapad.settingsSaveBoolean("pad", "tab", true);
        bool flag = false;
        CHECK(datapad.settingsLoadBoolean("pad", "tab", flag) && flag);
        CuiPreferences::setShowWaypointArrowsOnscreen(false);
        CHECK(!datapad.getShowWaypointIndicators());
        datapad.setShowWaypointIndicators(true);
        CHECK(CuiPreferences::getShowWaypointArrowsOnscreen());
        CHECK(datapad.formatTimeDuration(125).size() > 0);
        {   // nothing is requested without a player creature (the test scene's player is a plain Object)
            RecordingQueueHost queue;
            ClientCommandQueue::resetForTest();
            ClientCommandQueue::setHost(&queue);
            registerCommand("requestWaypointAtPosition");
            datapad.createWaypointAt("home", Vector(1.5f, 0.0f, -2.0f));
            CHECK(queue.sent.empty());
            ClientCommandQueue::setHost(nullptr);
            ClientCommandQueue::resetForTest();
        }

        // examine: the profanity flag of the configuration, the filter and the type name
        CHECK(ExamineHost::host().isProfanityFiltered());
        CHECK(N(ExamineHost::host().filterText(Unicode::narrowToWide("plain words"))) == "plain words");
        CHECK(!ExamineHost::host().formatUnloadedObject(NetworkId(31337), position_label));

        // social, community
        CHECK(SocialHost::get().isSpaceInterface() == Game::isSpaceInterface());
        CHECK(SocialHost::get().getPlayerId().getValue() == 0 || SocialHost::get().getPlayerId().getValue() == 9001);
        SwgCuiCommunityHost::get().setPlayerBiography(Unicode::narrowToWide("no PlayerObject"), true);   // nothing happens without a PlayerObject

        // prose variables: the species and the type name of a client object
        ClientObject *const object = makeClientObject(7301, "Thing");
        CuiStringVariablesManager::Host *const variables = CuiStringVariablesManager::getHost();
        CHECK(variables != nullptr);
        if (variables)
        {
            CHECK(variables->asCreature(object) == nullptr);
            CHECK(N(variables->getLocalizedName(object)) == "Thing");
            CHECK(variables->getLocalizedName(nullptr).empty());
        }
        delete object;
    }

    // ---- 9. the hosts over a player CreatureObject ---------------------------------------------------------------------------------------------------------------------------
    void testCreatureWorld()
    {
        std::printf("-- the hosts over a player CreatureObject (Game::getPlayerCreature)\n");
        ClientCreatureObjectTemplate creatureTemplate("object/creature/test/shared_hosts.iff");
        CreatureObject *const creature = new CreatureObject(&creatureTemplate);
        creature->setNetworkId(NetworkId(9100));
        creature->setObjectName(Unicode::narrowToWide("Player One"));
        NetworkScene scene("w10i_03_creature");
        scene.setPlayer(creature);
        Game::setScene(&scene);

        CuiChatHost &chat = CuiChatHost::get();
        CHECK(chat.getPlayerCreature() == creature && chat.getPlayer() == creature);
        CHECK(chat.asCreature(creature) == creature);
        CHECK(!chat.creatureHasPlayerObject(creature) && !chat.creatureIsAwayFromKeyBoard(creature));
        chat.clientSetMoodTemporary(creature, 5, 3.0f);                    // the override is set, getMood still answers the saved mood while it is active
        CHECK_EQ(static_cast<int>(chat.getCreatureMood(creature)), 0);
        CHECK(chat.getLookAtTarget(creature) == nullptr);
        CHECK(chat.getPlayerPilotedShip() == nullptr);
        CHECK(InventoryHost::get().getPlayerCreature() == creature);

        CuiOverlay::ObjectInfo info;
        CHECK(CuiOverlay::CuiOverlayHost::get().describe(creature, info));
        CHECK(info.isCreature && info.isTangible && !info.isShip && info.isPlayerCharacter && info.uprightPosture && !info.mounted && !info.swimming);
        CHECK(info.id == 9100 && N(info.name) == "Player One" && !info.hasPlayerObject && info.groupId == 0);

        SwgCuiAuctionHost &auction = SwgCuiAuctionHost::get();
        CHECK(auction.hasPlayerCreature());
        int cash = -1, bank = -1;
        CHECK(auction.getPlayerMoney(cash, bank) && cash == 0 && bank == 0);

        SwgCuiCharacterHost &character = SwgCuiCharacterHost::get();
        CHECK(!character.hasPlayerGhost() && !character.playerGhostInitialized());
        CHECK_EQ(character.getTotalSkillPoints(), 0);
        std::vector<SwgCuiCharacterHost::SkillMod> mods;
        character.getSkillMods(mods);
        CHECK(mods.empty());
        SwgCuiCharacterCreatureInfo creatureInfo;
        CHECK(character.getPlayerCreatureInfo(creatureInfo));
        CHECK(creatureInfo.networkId.getValue() == 9100 && N(creatureInfo.name) == "Player One" && creatureInfo.hasSpecies && creatureInfo.shockWounds == 0);
        SwgCuiCharacterGhostInfo ghostInfo;
        CHECK(!character.getPlayerGhostInfo(ghostInfo));
        character.requestBiography();                                       // no PlayerObject: nothing is queued

        {   // with a player creature: the server command with "<planet> <x> <y> <z> <name>"
            RecordingQueueHost queue;
            ClientCommandQueue::resetForTest();
            ClientCommandQueue::setHost(&queue);
            ClientCommandQueue::install();
            registerCommand("requestWaypointAtPosition");
            ScreenHostsInternal::requestWaypoint(Unicode::narrowToWide("home"), "tatooine", Vector(1.5f, 0.0f, -2.0f));
            CHECK_EQ(static_cast<int>(queue.sent.size()), 1);
            if (!queue.sent.empty())
            {
                CHECK(queue.sent[0].hash == Crc::normalizeAndCalculate("requestWaypointAtPosition"));
                CHECK(queue.sent[0].params == "tatooine 1.500000 0.000000 -2.000000 home");
                CHECK(queue.sent[0].target == 0);
            }
            queue.sent.clear();
            ScreenHostsInternal::requestWaypoint(Unicode::narrowToWide("home"), "", Vector());      // an empty planet is a warning, nothing is sent
            CHECK(queue.sent.empty());
            ClientCommandQueue::setHost(nullptr);
            ClientCommandQueue::resetForTest();
        }

        Game::setScene(nullptr);
        delete creature;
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
    installLocalization();
    ClientObjectExternals::resetHooks();
    installIdHooks();
    CreatureBuildingInstall::installCreatureBuilding();
    Callback::install();                                                           // CuiPreferences, the CuiSettings callbacks
    struct CountingNotification : public ObjectNotification
    {
        virtual void addToWorld(Object &) const {}
    };
    ClientObjectExternals::hooks().getTangibleNotification = []() -> const ObjectNotification * { static CountingNotification n; return &n; };
    ClientObjectExternals::hooks().volumeContainerRecalculate = [](Property *) {};
    ClientObjectExternals::hooks().getPlayer = []() -> Object * { return Game::getPlayer(); };   // SetupClientGame binds these; ClientWaypointObject::requestWaypoint reads them
    ClientObjectExternals::hooks().getSinglePlayer = []() { return Game::getSinglePlayer(); };
    ClientObjectExternals::hooks().enqueueCommand = [](uint32_t crc, const NetworkId &target, const Unicode::String &params) { ClientCommandQueue::enqueueCommand(crc, target, params); };
    ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
    ObjectExternals::hooks().getWorldCellProperty = []() -> CellProperty * { return nullptr; };
    ObjectExternals::hooks().containedByPropertyGetContainedBy = [](const ContainedByProperty *p) -> Object * { return NetworkIdManager::getObjectById(p->getContainedByNetworkId()); };
    CommandTable::clear();

    DataTableManager::install(false);
    MapProvider provider;
    IffSource::setProvider(&provider);
    ConfigFile config;
    config.loadString("[ClientGame]\nprofanityFiltered=1\n", "", "w10i_03");

    testTypeNames();
    testRadialRanges(provider);
    testInstall(config);
    testInventoryHost(provider);
    testChatHost();
    testOverlayHost();
    testAlarmHost();
    testOtherHosts(provider);
    testCreatureWorld();

    ClientScreenHosts::removeAll();
    IffSource::setProvider(nullptr);
    std::printf("\n%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
