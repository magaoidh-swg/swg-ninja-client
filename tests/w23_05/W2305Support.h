// W2305Support.h -- TEST-ONLY helpers of the space navigation tests: in-memory string tables, a recording ClientCommandQueue host, synthetic UI pages built from text and the engine environment
// (the recipe of tests/shipObject) with a real ShipObject.
#ifndef SWG_TESTS_W23_05_SUPPORT_H
#define SWG_TESTS_W23_05_SUPPORT_H

#include "ShipObject.h"   // first: ShipBitArray.h needs std::numeric_limits<>::max() before windows.h defines the max macro

#include "ClientCommandQueue.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObjectExternals.h"
#include "ClientShipObjectTemplate.h"
#include "CellProperty.h"
#include "CreatureBuildingInstall.h"
#include "CreatureObject.h"
#include "Fatal.h"
#include "Game.h"
#include "NetworkIdManager.h"
#include "NetworkScene.h"
#include "ObjectNotification.h"
#include "IffSource.h"
#include "LocalizationManager.h"
#include "MemoryBlockManager.h"
#include "NetworkId.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "Random.h"
#include "ShipObjectExternals.h"
#include "ShipObjectInstall.h"
#include "SlotIdManager.h"
#include "StubGraphicsApi.h"
#include "StringId.h"
#include "TreeFileFactory.h"
#include "Transform.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UILoader.h"
#include "UIPage.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace W2305
{
    typedef Unicode::String UStr;
    inline UStr W(const std::string &s) { return Unicode::narrowToWide(s); }
    inline std::string N(const UStr &s) { return Unicode::wideToNarrow(s); }

    // ---- in-memory string tables: string/en/<table>.stf from a memory file factory -----------------------------------------------------------------------------------------------
    typedef std::map<std::string, std::map<std::string, std::string> > StringTables;
    inline void installLocalization(const StringTables &tables)
    {
        if (LocalizationManager::isInstalled())
            LocalizationManager::remove();
        MemoryFileFactory *f = new MemoryFileFactory;
        for (StringTables::const_iterator t = tables.begin(); t != tables.end(); ++t)
        {
            std::vector<uint8_t> v;
            auto put32 = [&v](uint32_t x) { for (int i = 0; i < 4; ++i) v.push_back(static_cast<uint8_t>(x >> (8 * i))); };
            put32(0xabcd);
            v.push_back(1);
            put32(100);
            put32(static_cast<uint32_t>(t->second.size()));
            uint32_t id = 1;
            for (std::map<std::string, std::string>::const_iterator i = t->second.begin(); i != t->second.end(); ++i, ++id)
            {
                put32(id);
                put32(0);
                put32(static_cast<uint32_t>(i->second.size()));
                for (size_t k = 0; k < i->second.size(); ++k)
                {
                    v.push_back(static_cast<uint8_t>(i->second[k]));
                    v.push_back(0);
                }
            }
            id = 1;
            for (std::map<std::string, std::string>::const_iterator i = t->second.begin(); i != t->second.end(); ++i, ++id)
            {
                put32(id);
                put32(static_cast<uint32_t>(i->first.size()));
                for (size_t k = 0; k < i->first.size(); ++k)
                    v.push_back(static_cast<uint8_t>(i->first[k]));
            }
            f->add("string/en/" + t->first + ".stf", v);
        }
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(f, locales, false);
    }

    // ---- the recording host of the client command queue -------------------------------------------------------------------------------------------------------------------------
    struct QueueHost : ClientCommandQueue::Host
    {
        struct Sent { uint32_t seq, hash; int64_t target; std::string params; };
        std::vector<Sent> sent;
        std::vector<std::string> messages;

        bool hasPlayer() const override { return true; }
        bool hasPlayerCreature() const override { return true; }
        NetworkId getPlayerNetworkId() const override { return NetworkId(77); }
        NetworkId getPlayerIntendedTarget() const override { return NetworkId(555); }
        NetworkId findObjectByName(const UStr &) const override { return NetworkId(0); }
        bool isTestIoWinMode() const override { return false; }
        void sendCommandToServer(uint32_t seq, uint32_t hash, const NetworkId &target, const UStr &params) override
        {
            Sent s = { seq, hash, target.getValue(), N(params) };
            sent.push_back(s);
        }
        void sendRemoveToServer(uint32_t) override {}
        void sendSystemMessage(const UStr &text) override { messages.push_back(N(text)); }
        UStr localizeProse(const StringId &, const UStr &, const UStr &, const UStr &) override { return W("prose"); }
        UStr localizeProseTargetStringId(const StringId &, const StringId &) override { return W("prose"); }
        UStr localize(const StringId &id) override { return W("loc:" + id.getText()); }
        bool tryLocalize(const StringId &, UStr &) override { return false; }
        UStr getLocomotionText(int) override { return UStr(); }
        UStr getStateText(int) override { return UStr(); }
    };

    // ---- the pages ----------------------------------------------------------------------------------------------------------------------------------------------------------------------
    // The page of a synthetic document: the first top level object's child at `pageName` (a path below the root, e.g. "space.hyperspace"); the document uses the tags UILoader and the
    // loaders registered before (UIDataLoaders::registerAll, UIMenuSetup::install, CuiWidgets3dSetup::install).
    inline UIPage *loadPage(const std::string &doc, const char *pageName)
    {
        UILoader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        UIBaseObject *root = tops.front();
        return root ? dynamic_cast<UIPage *>(pageName ? root->GetObjectFromPath(pageName) : root) : nullptr;
    }

    // ---- the engine environment (the recipe of tests/shipObject) and a ShipObject ----------------------------------------------------------------------------------------------
    inline void be32s(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    inline std::string chunkS(const char *tag, const std::string &payload) { std::string s(tag, 4); be32s(s, static_cast<uint32_t>(payload.size())); return s + payload; }
    inline std::string formS(const char *type, const std::string &children)
    {
        std::string s("FORM", 4);
        be32s(s, static_cast<uint32_t>(children.size() + 4));
        return s + std::string(type, 4) + children;
    }
    class MemoryProvider : public IffProvider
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
    inline MemoryProvider &provider() { static MemoryProvider p; return p; }

    inline void addSlot(std::string &data, const char *name)
    {
        data += name; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(1); data += static_cast<char>(1);
        data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(0);
        data += static_cast<char>(0); data += static_cast<char>(0);
    }

    inline void setUpObjectEnvironment()
    {
        PerThreadData::install();
        Transform::install();
        CellProperty::install();
        ObjectExternals::installContainerHooks();
        MemoryBlockManager::install(false);
        Object::install(false);
        FoundationDebug::setThrowOnFatal(true);
        std::string slots;
        addSlot(slots, "ship_pilot");
        addSlot(slots, "ship_droid");
        provider().files["abstract/slot/slot_definition/slot_definitions.iff"] = formS("0006", chunkS("DATA", slots));
        IffSource::setProvider(&provider());
        SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
        Random::install(12345);
        ClientObjectExternals::resetHooks();
        ShipObjectExternals::resetHooks();
        ShipObjectInstall::installShipObject();
    }

    // what a CreatureObject needs to be created and to become the player of a NetworkScene (the recipe of tests/droidCommand/w16_02_droid_host_test)
    struct CountingNotification : public ObjectNotification
    {
        virtual void addToWorld(Object &) const {}
    };
    // `standalone`: the unit tests without a graphics device / object system of their own (a stub graphics API and the NetworkIdManager); the assets tests have both
    inline void installPlayerEnvironment(bool standalone = true)
    {
        if (standalone)
        {
            StubGraphicsApi::install();
            ObjectExternals::hooks().networkIdManagerAddObject = [](Object *o) { NetworkIdManager::addObject(*o); };
            ObjectExternals::hooks().networkIdManagerRemoveObject = [](Object *o) { NetworkIdManager::removeObject(*o); };
            ObjectExternals::hooks().alterSchedulerSchedule = [](Object *) {};
            ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
            ClientObjectExternals::hooks().getObjectById = [](const NetworkId &id) -> Object * { return NetworkIdManager::getObjectById(id); };
        }
        CreatureBuildingInstall::installCreatureBuilding();
        ClientObjectExternals::hooks().getTangibleNotification = []() -> const ObjectNotification * { static CountingNotification n; return &n; };
        ClientObjectExternals::hooks().volumeContainerRecalculate = [](Property *) {};
        ClientObjectExternals::hooks().getPlayer = []() -> Object * { return Game::getPlayer(); };
        ClientObjectExternals::hooks().getSinglePlayer = []() { return Game::getSinglePlayer(); };
    }

    // a player creature in a NetworkScene that is the game's scene; destroy() ends it
    struct PlayerScene
    {
        ClientCreatureObjectTemplate creatureTemplate;
        CreatureObject *creature;
        NetworkScene scene;
        PlayerScene(const char *name, int64_t networkId) : creatureTemplate("object/creature/test/shared_w2305_player.iff"), creature(new CreatureObject(&creatureTemplate)), scene(name)
        {
            creature->setNetworkId(NetworkId(networkId));
            scene.setPlayer(creature);
            Game::setScene(&scene);
        }
        ~PlayerScene()
        {
            Game::setScene(nullptr);
            delete creature;
        }
    };

    inline ShipObject *makeShip(ClientShipObjectTemplate *&t)
    {
        t = new ClientShipObjectTemplate("object/ship/test/shared_ship.iff");
        return dynamic_cast<ShipObject *>(t->createObject());
    }

    // a crash prints the faulting address (the executables are linked with /MAP) instead of ending silently
    inline LONG WINAPI crashFilter(EXCEPTION_POINTERS *info)
    {
        std::printf("CRASH: exception 0x%08lx at 0x%p (module base 0x%p)\n", info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress,
                    static_cast<void *>(GetModuleHandleA(nullptr)));
        std::fflush(stdout);
        return EXCEPTION_EXECUTE_HANDLER;
    }
    inline void installCrashFilter() { SetUnhandledExceptionFilter(&crashFilter); }
}

#endif
