// FlowProbe.cpp -- see FlowProbe.h.  TEST-ONLY: no counterpart in the original client.
#include "FlowProbe.h"

#include "Archive.h"
#include "ByteStream.h"
#include "Callback.h"
#include "ClientObject.h"
#include "CreatureObject.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiSocialsManager.h"
#include "Emitter.h"
#include "Game.h"
#include "GameMessageEnvelope.h"
#include "GameMusicManager.h"
#include "GameNetworkMessage.h"
#include "GroundScene.h"
#include "NetworkId.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "PlayerMusicManagerPerformance.h"
#include "CuiWorkspace.h"
#include "SwgCuiChatWindow.h"
#include "SwgCuiPermissionList.h"
#include "SwgCuiStructureHost.h"
#include "SwgCuiTicketPurchase.h"
#include "TravelManager.h"
#include "UIButton.h"
#include "UnicodeUtils.h"
#include "World.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    // ---- Core3 / engine3 BaseMessage: little endian, ascii = u16 length + bytes -----------------------------------------------------------------------------------------
    struct Core3Packet
    {
        std::vector<uint8_t> bytes;
        void insertByte(unsigned v) { bytes.push_back(static_cast<uint8_t>(v)); }
        void insertShort(unsigned v)
        {
            insertByte(v & 0xff);
            insertByte((v >> 8) & 0xff);
        }
        void insertInt(uint32_t v)
        {
            insertShort(v & 0xffff);
            insertShort(v >> 16);
        }
        void insertLong(uint64_t v)
        {
            insertInt(static_cast<uint32_t>(v & 0xffffffffull));
            insertInt(static_cast<uint32_t>(v >> 32));
        }
        void insertFloat(float f)
        {
            uint32_t v;
            std::memcpy(&v, &f, 4);
            insertInt(v);
        }
        void insertAscii(const std::string &s)
        {
            insertShort(static_cast<unsigned>(s.size()));
            bytes.insert(bytes.end(), s.begin(), s.end());
        }
    };

    // a message of the server reaches every receiver connected to its name, the way GameNetwork's connection emits it
    void emit(const std::vector<uint8_t> &bytes)
    {
        uint16_t count = 0;
        uint32_t type = 0;
        if (!GameNetworkMessage::peekHeader(bytes.data(), bytes.size(), count, type))
            return;
        MessageDispatch::Emitter emitter;
        const GameMessageEnvelope envelope(type, Archive::ByteStream(bytes.data(), bytes.size()));
        emitter.emitMessage(envelope);
    }

    void runFrames(int frames)
    {
        for (int i = 0; i < frames && !Game::isDone(); ++i)
        {
            ShaderPrimitiveSorter::resetNumberOfAdds();
            Game::runGameLoopOnce(false, nullptr, 0, 0);
        }
    }

    struct Result
    {
        explicit Result(std::vector<std::string> &l) : lines(l), ok(true) {}
        std::vector<std::string> &lines;
        bool ok;
        void note(const char *name, const std::string &detail) { lines.push_back(std::string("INFO ") + name + ": " + detail); }
        void check(const char *name, bool pass, const std::string &detail = std::string())
        {
            lines.push_back(std::string(pass ? "PASS " : "FAIL ") + name + (detail.empty() ? "" : ": " + detail));
            if (!pass)
                ok = false;
        }
    };

    std::string num(long long v)
    {
        char buffer[48];
        std::snprintf(buffer, sizeof(buffer), "%lld", v);
        return buffer;
    }

    // ---- travel --------------------------------------------------------------------------------------------------------------------------------------------------------
    void travelFlow(Result &r)
    {
        // EnterTicketPurchaseModeMessage(ptp): short 4, crc, zone, point, byte 0
        {
            Core3Packet p;
            p.insertShort(0x04);
            p.insertInt(0x904DAE1A);
            p.insertAscii("naboo");
            p.insertAscii("Theed Spaceport");
            p.insertByte(0);
            emit(p.bytes);
        }
        runFrames(4);
        SwgCuiTicketPurchase *const window = dynamic_cast<SwgCuiTicketPurchase *>(CuiMediatorFactory::get("WS_TicketPurchase", false));
        r.check("travel: the terminal's EnterTicketPurchaseModeMessage opens WS_TicketPurchase through the HUD window manager", window != nullptr && window->isActive());
        if (!window)
            return;
        r.check("travel: the window knows the departure planet and point of the terminal", window->getDepartPlanet() == "naboo" && window->getDepartLocation() == "Theed Spaceport",
                window->getDepartPlanet() + " / " + window->getDepartLocation());
        const int planets = TravelManager::getNumberOfPlanets();
        r.check("travel: one PlanetTravelPointListRequest per planet of the travel table is outstanding", planets > 1 && window->getRequestsOutstanding() == planets,
                "outstanding " + num(window->getRequestsOutstanding()) + " of " + num(planets));

        // PlanetTravelPointListResponse for naboo: three travel points, the way PlanetManager::sendPlanetTravelPointListResponse writes them
        {
            struct Point { const char *name; float x, z, y; uint32_t tax; uint8_t starport; };
            const Point points[] = { { "Theed Spaceport", -4858.0f, 6.0f, 4161.0f, 100, 1 }, { "Moenia Starport", 4807.0f, 3.5f, -4693.0f, 100, 1 }, { "Keren Starport", 1360.0f, 25.0f, 2750.0f, 50, 0 } };
            Core3Packet p;
            p.insertShort(0x06);
            p.insertInt(0x4D32541F);
            p.insertAscii("naboo");
            p.insertInt(3);
            for (const Point &pt : points) p.insertAscii(pt.name);
            p.insertInt(3);
            for (const Point &pt : points) { p.insertFloat(pt.x); p.insertFloat(pt.z); p.insertFloat(pt.y); }
            p.insertInt(3);
            for (const Point &pt : points) p.insertInt(pt.tax);
            p.insertInt(3);
            for (const Point &pt : points) p.insertByte(pt.starport);
            emit(p.bytes);
        }
        runFrames(2);
        const SwgCuiTicketPurchase::PlanetMap::const_iterator naboo = window->getPlanets().find("naboo");
        r.check("travel: the answer fills the planet map of the window", naboo != window->getPlanets().end() && naboo->second.points.size() == 3,
                naboo == window->getPlanets().end() ? std::string("no naboo entry") : num(static_cast<long long>(naboo->second.points.size())) + " points");
        r.check("travel: the answer counts one request off", window->getRequestsOutstanding() == planets - 1, "outstanding " + num(window->getRequestsOutstanding()));

        // "Purchase": the purchaseTicket command goes out and the button is locked for two seconds
        UIButton *const purchase = window->getButtonPurchase();
        if (purchase)
        {
            purchase->SetEnabled(true);
            window->OnButtonPressed(purchase);
            r.check("travel: Purchase locks the button for two seconds (the server may be slow to answer)", !purchase->IsEnabled() && window->getTimer() > 1.5f, "timer " + num(static_cast<long long>(window->getTimer() * 10.0f)) + "/10");
        }
        else
            r.check("travel: the window has a Purchase button", false);
        CuiMediatorFactory::deactivateInWorkspace("WS_TicketPurchase");
        runFrames(3);

        // a second terminal, a second EnterTicketPurchaseModeMessage: the window that exists already gets the new departure (the first message of a session created the window)
        {
            Core3Packet p;
            p.insertShort(0x04);
            p.insertInt(0x904DAE1A);
            p.insertAscii("corellia");
            p.insertAscii("Coronet Starport");
            p.insertByte(0);
            emit(p.bytes);
        }
        runFrames(4);
        SwgCuiTicketPurchase *const again = dynamic_cast<SwgCuiTicketPurchase *>(CuiMediatorFactory::get("WS_TicketPurchase", false));
        r.check("travel: a second terminal's message opens the window again with its departure", again != nullptr && again->isActive() && again->getDepartPlanet() == "corellia" &&
                again->getDepartLocation() == "Coronet Starport", again ? again->getDepartPlanet() + " / " + again->getDepartLocation() : std::string("no window"));
        CuiMediatorFactory::deactivateInWorkspace("WS_TicketPurchase");
        runFrames(2);
    }

    // ---- structures ----------------------------------------------------------------------------------------------------------------------------------------------------
    void structureFlow(Result &r, GroundScene &scene)
    {
        // EnterStructurePlacementModeMessage(deedid, crcpath): short 3, crc, the deed, the template of the structure
        {
            Core3Packet p;
            p.insertShort(0x03);
            p.insertInt(0xE8A54DC1);
            p.insertLong(0x0000000300000077ull);
            p.insertAscii("object/building/player/shared_player_house_corellia_small_style_01.iff");
            emit(p.bytes);
        }
        runFrames(3);
        CuiMediator *const placement = CuiMediatorFactory::get("StructurePlacement", false);
        r.check("structure: the deed's EnterStructurePlacementModeMessage opens the placement window through the HUD window manager", placement != nullptr && placement->isActive());
        r.check("structure: the placement camera (camera 6) is the scene's camera", scene.getCurrentCameraIndex() == GroundScene::CI_6, "camera " + num(scene.getCurrentCameraIndex()));
        CuiMediatorFactory::deactivate("StructurePlacement", true);
        runFrames(3);
        r.check("structure: closing the placement window gives the camera back", scene.getCurrentCameraIndex() != GroundScene::CI_6, "camera " + num(scene.getCurrentCameraIndex()));

        // PermissionListCreateMessage (/setpermission, the structure's ADMIN / ENTRY list): short 4, crc, the names, an empty second list, the list name
        {
            Core3Packet p;
            p.insertShort(0x04);
            p.insertInt(0x52F364B8);
            p.insertInt(2);
            const char *const names[] = { "Crafter", "Owner" };
            for (const char *name : names)
            {
                p.insertInt(static_cast<uint32_t>(std::strlen(name)));
                for (const char *c = name; *c; ++c)
                    p.insertShort(static_cast<unsigned char>(*c));
            }
            p.insertInt(0);
            const char *const list = "ADMIN";
            p.insertInt(static_cast<uint32_t>(std::strlen(list)));
            for (const char *c = list; *c; ++c)
                p.insertShort(static_cast<unsigned char>(*c));
            emit(p.bytes);
        }
        runFrames(3);
        CuiWorkspace *const workspace = SwgCuiStructureHost::getGameWorkspace();
        SwgCuiPermissionList *const permissions = workspace ? dynamic_cast<SwgCuiPermissionList *>(workspace->findMediatorByType(typeid(SwgCuiPermissionList))) : nullptr;
        r.check("structure: the PermissionListCreateMessage opens the permission list in the game workspace", permissions != nullptr && permissions->isActive());
        if (permissions)
            permissions->deactivate();
        runFrames(1);
    }

    // ---- dance ---------------------------------------------------------------------------------------------------------------------------------------------------------
    // DeltaMessage(oid, tag, package): short 5, crc 0x12862153, the object, the tag, the package, the size of what follows, the update count and the updates
    std::vector<uint8_t> core3Delta(uint64_t objectId, uint32_t tag, unsigned package, const std::vector<uint8_t> &updates, unsigned updateCount)
    {
        Core3Packet p;
        p.insertShort(0x05);
        p.insertInt(0x12862153);
        p.insertLong(objectId);
        p.insertInt(tag);
        p.insertByte(package);
        p.insertInt(static_cast<uint32_t>(updates.size() + 2));
        p.insertShort(updateCount);
        p.bytes.insert(p.bytes.end(), updates.begin(), updates.end());
        return p.bytes;
    }

    void danceFlow(Result &r, GroundScene &scene)
    {
        Object *const player = scene.getPlayer();
        ClientObject *const clientObject = player ? player->asClientObject() : nullptr;
        CreatureObject *const creature = clientObject ? clientObject->asCreatureObject() : nullptr;
        r.check("dance: the scene's player is a creature", creature != nullptr);
        if (!creature)
            return;
        const uint64_t id = static_cast<uint64_t>(creature->getNetworkId().getValue());
        const uint32_t creo = 0x4352454F;                       // 'CREO'

        // /startmusic: the performance type (operand 0x0C of CreatureObjectDeltaMessage6) and the performance start time (0x0B)
        {
            Core3Packet u;
            u.insertShort(0x0B);
            u.insertInt(4242);
            u.insertShort(0x0C);
            u.insertInt(1);
            emit(core3Delta(id, creo, 6, u.bytes, 2));
        }
        runFrames(2);
        r.check("dance: a CreatureObjectDeltaMessage6 from the server reaches the player through the router's object store", creature->getPerformanceType() == 1 && creature->getPerformanceCounter() == 4242,
                "type " + num(creature->getPerformanceType()) + " counter " + num(creature->getPerformanceCounter()));
        const int effects = PlayerMusicManagerPerformance::getState().performanceParticleSystemCount;
        // informational only (a count is never negative: this is not a check of startPerformance; the performance type check above is)
        r.note("dance: PlayerMusicManager performance particle systems after the start", num(effects));

        // /stopmusic
        {
            Core3Packet u;
            u.insertShort(0x0C);
            u.insertInt(0);
            emit(core3Delta(id, creo, 6, u.bytes, 1));
        }
        runFrames(2);
        r.check("dance: the performance type 0 ends it", creature->getPerformanceType() == 0, "type " + num(creature->getPerformanceType()));
    }

    // ---- social --------------------------------------------------------------------------------------------------------------------------------------------------------
    struct SocialTap
    {
        void onSocial(const Unicode::String &text) { texts.push_back(text); }
        std::vector<Unicode::String> texts;
    };

    bool chatTabsContain(const Unicode::String &text)
    {
        for (int sceneType = 0; sceneType < SwgCuiChatWindow::kSceneTypeCount; ++sceneType)
        {
            const std::vector<SwgCuiChatWindow *> windows = SwgCuiChatWindow::getWindows(sceneType);
            for (size_t i = 0; i < windows.size(); ++i)
                for (int tab = 0; tab < windows[i]->getTabCount(); ++tab)
                    if (const SwgCuiChatWindow::Tab *const t = windows[i]->getTab(tab))
                        if (t->getText().find(text) != Unicode::String::npos)
                            return true;
        }
        return false;
    }

    void socialFlow(Result &r, GroundScene &scene)
    {
        Object *const player = scene.getPlayer();
        r.check("social: the scene has a player", player != nullptr);
        if (!player)
            return;
        // the performer: another creature of the world (an NPC of the stream)
        Object *performer = nullptr;
        for (int list = 0; list < static_cast<int>(WOL_Count) && !performer; ++list)
            for (int i = 0; i < World::getNumberOfObjects(list) && !performer; ++i)
            {
                Object *const object = World::getObject(list, i);
                ClientObject *const client = object && object != player ? object->asClientObject() : nullptr;
                if (client && client->asCreatureObject() && object->isInWorld())
                    performer = object;
            }
        r.check("social: the world has a creature that can perform the social", performer != nullptr);
        const uint32_t smile = CuiSocialsManager::getSocialIdForCommandName("smile");
        r.check("social: the socials table knows 'smile'", smile != 0, num(smile));
        if (!performer || smile == 0)
            return;

        SocialTap tap;
        MessageDispatch::Callback callback;
        callback.connect(tap, &SocialTap::onSocial, static_cast<CuiSocialsManager::Messages::SocialReceived *>(nullptr));

        // Emote(senderID, targetID, emoteTargetID, emoteID): ObjectControllerMessage(targetID = the observer, 0x0B, 0x12E) + the performer, the target of the emote, the id, flags 3
        {
            Core3Packet p;
            p.insertShort(0x05);
            p.insertInt(0x80CE5E46);
            p.insertInt(0x0B);
            p.insertInt(0x12E);
            p.insertLong(static_cast<uint64_t>(player->getNetworkId().getValue()));      // the controller of this object gets the message
            p.insertInt(0x00);
            p.insertLong(static_cast<uint64_t>(performer->getNetworkId().getValue()));   // the performer
            p.insertLong(static_cast<uint64_t>(player->getNetworkId().getValue()));      // the emote is aimed at the player
            p.insertInt(smile);
            p.insertByte(0x01 | 0x02);
            emit(p.bytes);
        }
        runFrames(4);
        callback.disconnect(tap, &SocialTap::onSocial, static_cast<CuiSocialsManager::Messages::SocialReceived *>(nullptr));
        r.check("social: the Emote controller message reaches CuiSocialsManager (the text of the social is emitted)", !tap.texts.empty(), num(static_cast<long long>(tap.texts.size())) + " text(s)");
        if (!tap.texts.empty())
        {
            r.check("social: the text is not an error line of CuiSocialsManager", Unicode::wideToNarrow(tap.texts.back()).find("ERROR") == std::string::npos &&
                    Unicode::wideToNarrow(tap.texts.back()).find("UNABLE") == std::string::npos, Unicode::wideToNarrow(tap.texts.back()));
            r.check("social: the chat window shows the social", chatTabsContain(tap.texts.back()), Unicode::wideToNarrow(tap.texts.back()));
        }
    }
}

bool FlowProbe::run(GroundScene &scene, std::vector<std::string> &lines)
{
    Result r(lines);
    travelFlow(r);
    structureFlow(r, scene);
    danceFlow(r, scene);
    socialFlow(r, scene);
    // the zone's music state after the planet change (GameMusicManager over the production world): informational, what the manager chose is data of the install and the audio device
    {
        const GameMusicManager::State state = GameMusicManager::getState();
        r.note("music: the game music manager after the planet change",
               std::string("ambient1=") + (state.currentAmbient1SoundTemplateName ? state.currentAmbient1SoundTemplateName : "-") + " music=" +
               (state.currentMusicSoundTemplateName ? state.currentMusicSoundTemplateName : "-") + " enter sounds " + num(state.numberOfEnterSounds) + " environment blocks played " +
               num(state.numberOfEnvironmentBlocksPlayed));
    }
    return r.ok;
}
