// see WorldReplay.h
#include "WorldReplay.h"
#include "ClientRegionManager.h"
#include "LocalizationManager.h"
#include "MoodManagerClient.h"
#include "ObjectAttributeManager.h"
#include "AwayFromKeyBoardManager.h"
#include "CommunityManager.h"
#include "MatchMakingManager.h"
#include "PlanetMapManagerClient.h"
#include "PlaybackScriptManager.h"
#include "StringId.h"
#include "UnicodeUtils.h"

#include "Appearance.h"
#include "AppearanceTemplateList.h"
#include "Bloom.h"   // --bloom-ab
#include "RuntimeProbe.h"
#include "SharedObjectTemplate.h"
#include "CellProperty.h"
#include "Clock.h"
#include "HighFrameRate.h"
#include "NoRenderAppearance.h"
#include "CoreDiag.h"
#include "DebugHeapCheck.h"
#include "FreeCamera.h"
#include "Game.h"
#include "ClientObjectTerrainModificationNotification.h"
#include "GroundScene.h"
#include "AsynchronousLoader.h"
#include "CachedFileManager.h"
#include "PreloadedAssetManager.h"
#include "GroundSceneMessages.h"
#include "GameMusicManager.h"
#include "CuiLoadingManager.h"
#include "IoWin.h"
#include "IoWinManager.h"
#include "Watcher.h"
#include "OverheadMap.h"
#include "GameNetworkBindings.h"
#include "GameNetwork.h"
#include "GameMessageRouter.h"
#include "GameMessageEnvelope.h"
#include "GameMessages.h"
#include "Emitter.h"
#include "LotManager.h"
#include "Log.h"
#include "MemoryManager.h"
#include "NetworkId.h"
#include "Object.h"
#include "OfflineScene.h"
#include "ConfigClientGame.h"
#include "CollisionProperty.h"
#include "PlayerCreatureController.h"
#include "ReplayConnection.h"
#include "ClientObject.h"
#include "Container.h"
#include "CreatureObject.h"
#include "SlotId.h"
#include "SlottedContainer.h"
#include "SoftwareBlendSkeletalShaderPrimitive.h"
#include "ParticleEffectAppearance.h"
#include "ParticleManager.h"
#include "ShadowBlobManager.h"
#include "ShadowManager.h"
#include "ShadowVolume.h"
#include "ClientDynamicRadialFloraManager.h"
#include "ClientProceduralTerrainAppearance.h"
#include "ClientTerrainLevelOfDetail.h"
#include "ClientRadialFloraManager.h"
#include "ClientStaticRadialFloraManager.h"
#include "ClientTerrainCollaborators.h"
#include "GroundEnvironment.h"
#include "BoxExtent.h"
#include "TerrainObject.h"
#include "TerrainQuadTree.h"
#include "TerrainWiring.h"
#include "TerrainSorterPrimitive.h"
#include "TreeFile.h"
#include "Vector.h"
#include "WalkReplay.h"
#include "WorldReplayStutter.h"
#include "TextureRendererList.h"
#include "World.h"
#include "WorldSnapshot.h"
#include "WorldSnapshotReaderWriter.h"
#include "WorldReplaySoak.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <typeinfo>

namespace
{
    // This opt-in replay probe uses the production router and its real world
    // sink. A first, genuine GroundScene is destroyed with an incomplete
    // server-created installation still in the sink; a late EndBaselines then
    // arrives with no terrain. After connection reset and a second real scene,
    // the same installation must be added to the real World lot manager. The
    // installation has no building portal cells, which would need separate
    // server messages before its EndBaselines.
    bool checkSceneTransition(GroundScene *&scene, GroundSceneMessages &replayMessages,
                              const ReplayConnection::StartScene &start, const TreeFile &files,
                              const std::string &terrainFile)
    {
        GroundSceneMessages *world = GameNetworkBindings::world();
        LotManager *lots = World::getLotManager();
        if (!GameMessageRouter::isInstalled() || !world || !lots || !TerrainObject::getInstance())
        {
            Log::write("WorldReplay: scene transition selftest FAIL (production router, world, terrain or lots missing)");
            return false;
        }
        const int64_t installationId = INT64_C(9876543212345);
        NetTransform transform;
        transform.position.x = start.x;
        transform.position.y = start.y;
        transform.position.z = start.z;
        const SceneCreateObjectByName create(installationId, transform,
            "object/installation/mining_ore/shared_mining_ore_harvester_style_1.iff", false);
        const SceneEndBaselines end(installationId);
        MessageDispatch::Emitter emitter;
        const GameMessageEnvelope createEnvelope(create);
        const GameMessageEnvelope endEnvelope(end);
        emitter.emitMessage(createEnvelope);
        world = GameNetworkBindings::world();
        Object *const oldInstallation = world ? world->realObject(installationId) : nullptr;
        if (!oldInstallation || oldInstallation->isInWorld())
        {
            Log::write("WorldReplay: scene transition selftest FAIL (first installation not created before baselines)");
            return false;
        }
        DebugHeapCheck::beginTeardown("scene transition: first scene");      // SWG_DEBUG_HEAP_CHECK only
        Game::setScene(nullptr);
        delete scene;
        scene = nullptr;
        DebugHeapCheck::endTeardown("scene transition: first scene");
        const uint64_t dropped = GameMessageRouter::getDroppedCount();
        if (TerrainObject::getInstance())
        {
            Log::write("WorldReplay: scene transition selftest FAIL (first terrain survived teardown)");
            return false;
        }
        // Read through the store's Watcher again after scene destruction: a
        // scene could legitimately have deleted an object it owned.
        Object *const pendingInstallation = world->realObject(installationId);
        if (!pendingInstallation)
        {
            Log::write("WorldReplay: scene transition selftest FAIL (pending installation did not survive first scene)");
            return false;
        }
        emitter.emitMessage(endEnvelope);
        if (GameMessageRouter::getDroppedCount() != dropped + 1 || world->realObject(installationId) != pendingInstallation || pendingInstallation->isInWorld())
        {
            Log::write("WorldReplay: scene transition selftest FAIL (stale baselines reached first scene)");
            return false;
        }
        const MessageDispatch::MessageBase opened("ConnectionServerConnectionOpened");
        emitter.emitMessage(opened);
        world = GameNetworkBindings::world();
        if (!world || world->realObject(installationId))
        {
            Log::write("WorldReplay: scene transition selftest FAIL (new connection retained the old object)");
            return false;
        }
        scene = new GroundScene(terrainFile.c_str(), NetworkId(INT64_C(9876543212300)), start.templateName.c_str(),
                                Vector(start.x, start.y, start.z), files, start.disableWorldSnapshot,
                                static_cast<float>(start.timeSeconds));
        if (!scene->isValid() || !TerrainObject::getInstance())
        {
            Log::write("WorldReplay: scene transition selftest FAIL (second scene / terrain invalid)");
            return false;
        }
        scene->setMessageSink(&replayMessages);
        Game::setScene(scene);
        // the first scene took the ClientWorld (and with it the World's lot manager) away when it was deleted, and the second scene installed a new one
        lots = World::getLotManager();
        if (!lots)
        {
            Log::write("WorldReplay: scene transition selftest FAIL (the second scene has no lot manager)");
            return false;
        }
        const int previousLots = lots->getNumberOfStructureFootprintEntries();
        emitter.emitMessage(createEnvelope);
        emitter.emitMessage(endEnvelope);
        world = GameNetworkBindings::world();
        const Object *const newInstallation = world ? world->realObject(installationId) : nullptr;
        const bool added = newInstallation && newInstallation->isInWorld() &&
                           lots->getNumberOfStructureFootprintEntries() == previousLots + 1;
        // Destroy the synthetic installation with terrain still alive; this also
        // exercises its watcher and removes its actual footprint from the grid.
        emitter.emitMessage(opened);
        const bool removed = lots->getNumberOfStructureFootprintEntries() == previousLots;
        Log::write("WorldReplay: scene transition selftest %s (second installation %s; footprint removed %s)",
                   added && removed ? "PASS" : "FAIL", added ? "added" : "missing", removed ? "yes" : "no");
        return added && removed;
    }

    // the player's slotted container (live2 fixes 3: SwgCuiInventory::performActivate reads the "inventory" slot)

    std::string describeObject(const ClientObject *object)
    {
        if (!object)
            return std::string();
        const char *const templateName = object->getObjectTemplateName();
        return object->getNetworkId().getValueString() + " " + (templateName ? templateName : "");
    }

    void gatherPlayerContainerReport(Object *player, WorldReplayReport &report)
    {
        ClientObject *const clientPlayer = player ? player->asClientObject() : nullptr;
        CreatureObject *const creature = clientPlayer ? clientPlayer->asCreatureObject() : nullptr;
        if (!creature)
            return;
        SlottedContainer *const container = static_cast<SlottedContainer *>(creature->getSlottedContainerProperty());
        report.playerSlottedContainer = container != nullptr;
        if (container)
        {
            report.playerContainerContents = container->getNumberOfItems();
            std::vector<SlotId> slots;
            container->getSlotIdList(slots);
            std::set<std::string> placed;
            for (size_t i = 0; i < slots.size(); ++i)
            {
                Container::ContainerErrorCode error = Container::CEC_Success;
                const Container::ContainedItem item = container->getObjectInSlot(slots[i], error);
                if (error == Container::CEC_Success && item.getNetworkId().isValid())
                    placed.insert(item.getNetworkId().getValueString());
            }
            report.playerSlottedItems = static_cast<int>(placed.size());
        }
        report.playerInventory = describeObject(creature->getInventory());
        report.playerDatapad = describeObject(creature->getDatapad());
    }

    // ---- image helpers -----------------------------------------------------------------------------------------------------------------------------

    struct Image
    {
        int width = 0, height = 0;
        std::vector<unsigned char> rgb;      // top-down, 3 bytes per pixel
    };

    bool readTga(const std::string &path, Image &image)
    {
        FILE *f = std::fopen(path.c_str(), "rb");
        if (!f)
            return false;
        unsigned char header[18];
        if (std::fread(header, 1, 18, f) != 18)
        {
            std::fclose(f);
            return false;
        }
        const int idLength = header[0], type = header[2], width = header[12] | (header[13] << 8), height = header[14] | (header[15] << 8), bpp = header[16];
        const bool topDown = (header[17] & 0x20) != 0;
        if (type != 2 || (bpp != 24 && bpp != 32) || width <= 0 || height <= 0)
        {
            std::fclose(f);
            return false;
        }
        std::fseek(f, idLength, SEEK_CUR);
        const int bytes = bpp / 8;
        std::vector<unsigned char> raw(static_cast<size_t>(width) * height * bytes);
        const size_t bytesRead = std::fread(raw.data(), 1, raw.size(), f);
        std::fclose(f);
        if (bytesRead != raw.size())
            return false;
        image.width = width;
        image.height = height;
        image.rgb.resize(static_cast<size_t>(width) * height * 3);
        for (int y = 0; y < height; ++y)
        {
            const int sourceRow = topDown ? y : (height - 1 - y);
            for (int x = 0; x < width; ++x)
            {
                const unsigned char *s = &raw[(static_cast<size_t>(sourceRow) * width + x) * bytes];
                unsigned char *d = &image.rgb[(static_cast<size_t>(y) * width + x) * 3];
                d[0] = s[2];
                d[1] = s[1];
                d[2] = s[0];
            }
        }
        return true;
    }

    unsigned crcTable[256];
    bool crcReady = false;
    unsigned crc32(const unsigned char *data, size_t size, unsigned crc = 0)
    {
        if (!crcReady)
        {
            for (unsigned n = 0; n < 256; ++n)
            {
                unsigned c = n;
                for (int k = 0; k < 8; ++k)
                    c = (c & 1) ? 0xedb88320u ^ (c >> 1) : c >> 1;
                crcTable[n] = c;
            }
            crcReady = true;
        }
        crc = ~crc;
        for (size_t i = 0; i < size; ++i)
            crc = crcTable[(crc ^ data[i]) & 0xff] ^ (crc >> 8);
        return ~crc;
    }

    void put32(std::vector<unsigned char> &v, unsigned value)
    {
        v.push_back(static_cast<unsigned char>(value >> 24));
        v.push_back(static_cast<unsigned char>(value >> 16));
        v.push_back(static_cast<unsigned char>(value >> 8));
        v.push_back(static_cast<unsigned char>(value));
    }

    void chunk(std::vector<unsigned char> &out, const char *type, const std::vector<unsigned char> &data)
    {
        put32(out, static_cast<unsigned>(data.size()));
        std::vector<unsigned char> body(type, type + 4);
        body.insert(body.end(), data.begin(), data.end());
        out.insert(out.end(), body.begin(), body.end());
        put32(out, crc32(body.data(), body.size()));
    }

    // PNG with stored (uncompressed) deflate blocks: no zlib needed, readable by every decoder
    bool writePng(const std::string &path, const Image &image)
    {
        std::vector<unsigned char> raw;
        raw.reserve(static_cast<size_t>(image.height) * (image.width * 3 + 1));
        for (int y = 0; y < image.height; ++y)
        {
            raw.push_back(0);   // filter none
            raw.insert(raw.end(), image.rgb.begin() + static_cast<size_t>(y) * image.width * 3, image.rgb.begin() + static_cast<size_t>(y + 1) * image.width * 3);
        }
        std::vector<unsigned char> z;
        z.push_back(0x78);
        z.push_back(0x01);
        size_t pos = 0;
        unsigned a = 1, b = 0;
        for (size_t i = 0; i < raw.size(); ++i)
        {
            a = (a + raw[i]) % 65521;
            b = (b + a) % 65521;
        }
        while (pos < raw.size() || raw.empty())
        {
            const size_t n = std::min<size_t>(65535, raw.size() - pos);
            const bool last = pos + n >= raw.size();
            z.push_back(last ? 1 : 0);
            z.push_back(static_cast<unsigned char>(n & 0xff));
            z.push_back(static_cast<unsigned char>(n >> 8));
            z.push_back(static_cast<unsigned char>(~n & 0xff));
            z.push_back(static_cast<unsigned char>((~n >> 8) & 0xff));
            z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n);
            pos += n;
            if (last)
                break;
        }
        put32(z, (b << 16) | a);
        std::vector<unsigned char> png;
        static const unsigned char signature[8] = { 0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a };
        png.insert(png.end(), signature, signature + 8);
        std::vector<unsigned char> ihdr;
        put32(ihdr, static_cast<unsigned>(image.width));
        put32(ihdr, static_cast<unsigned>(image.height));
        ihdr.push_back(8);   // bit depth
        ihdr.push_back(2);   // truecolour
        ihdr.push_back(0);
        ihdr.push_back(0);
        ihdr.push_back(0);
        chunk(png, "IHDR", ihdr);
        chunk(png, "IDAT", z);
        chunk(png, "IEND", std::vector<unsigned char>());
        FILE *f = std::fopen(path.c_str(), "wb");
        if (!f)
            return false;
        const bool ok = std::fwrite(png.data(), 1, png.size(), f) == png.size();
        std::fclose(f);
        return ok;
    }

    struct Metrics
    {
        double coverage;
        int distinct;
    };

    Metrics measure(const Image &image, const unsigned char clear[3])
    {
        Metrics m = { 0.0, 0 };
        std::set<unsigned> colors;
        size_t different = 0;
        const size_t pixels = static_cast<size_t>(image.width) * image.height;
        for (size_t i = 0; i < pixels; ++i)
        {
            const unsigned char *p = &image.rgb[i * 3];
            const int dr = std::abs(static_cast<int>(p[0]) - clear[0]), dg = std::abs(static_cast<int>(p[1]) - clear[1]), db = std::abs(static_cast<int>(p[2]) - clear[2]);
            if (dr > 8 || dg > 8 || db > 8)
                ++different;
            colors.insert((static_cast<unsigned>(p[0] >> 4) << 8) | (static_cast<unsigned>(p[1] >> 4) << 4) | (p[2] >> 4));
        }
        m.coverage = pixels ? static_cast<double>(different) / static_cast<double>(pixels) : 0.0;
        m.distinct = static_cast<int>(colors.size());
        return m;
    }

    double meanAbsoluteDifference(const Image &a, const Image &b)
    {
        if (a.width != b.width || a.height != b.height || a.rgb.empty())
            return 0.0;
        double total = 0.0;
        for (size_t i = 0; i < a.rgb.size(); ++i)
            total += std::abs(static_cast<int>(a.rgb[i]) - static_cast<int>(b.rgb[i]));
        return total / static_cast<double>(a.rgb.size());
    }

    // ---- the run -------------------------------------------------------------------------------------------------------------------------------------

    struct RunState
    {
        ReplayConnection *connection = nullptr;
        GroundScene *scene = nullptr;
        const WorldReplayOptions *options = nullptr;
        WorldReplayReport *report = nullptr;
        int messagesPerFrame = 250;
        int captureRequest = 0;            // 1: first shot at the next afterDraw, 2: second shot
        std::string base1, base2, base3, base4, base5, baseAb[3];
        bool captured1 = false, captured2 = false, captured3 = false;
        int abShotDone = 0;                // 6 / 7 / 8 once the A/B shot was written
        int walkShotDone = 0;              // 4 / 5 once the follow camera / interior shot was written (or failed)
        bool walkShotOk = false;
    };
    RunState *s_state = nullptr;

    void feedMessages(float)
    {
        RunState &st = *s_state;
        for (int i = 0; i < st.messagesPerFrame; ++i)
        {
            const uint8_t *data = nullptr;
            size_t size = 0;
            if (!st.connection->next(data, size))
                break;
            st.scene->receiveMessage(data, size);
            ++st.report->messagesFed;
        }
    }

    // objects in the world that carry a PortalProperty (buildings with their .pob) and objects with a CellProperty of their own (the cells of those buildings)
    void countPortalObjects(int &buildings, int &cells)
    {
        buildings = cells = 0;
        for (int list = WOL_MarkerObjectsStart; list < WOL_MarkerObjectsEnd; ++list)
        {
            const int n = World::getNumberOfObjects(list);
            for (int i = 0; i < n; ++i)
            {
                const Object *object = World::getConstObject(list, i);
                if (!object)
                    continue;
                if (object->getPortalProperty())
                    ++buildings;
                if (object->getCellProperty())
                    ++cells;
            }
        }
    }

    int countRenderedObjects()
    {
        int rendered = 0;
        for (int list = WOL_MarkerObjectsStart; list < WOL_MarkerObjectsEnd; ++list)
        {
            const int n = World::getNumberOfObjects(list);
            for (int i = 0; i < n; ++i)
            {
                const Object *object = World::getConstObject(list, i);
                const Appearance *appearance = object ? object->getAppearance() : nullptr;
                if (appearance && appearance->getRenderedThisFrame())
                    ++rendered;
            }
        }
        return rendered;
    }

    // objects with something to draw inside the horizontal view cone and the far plane of the camera (a count from positions only: no DPVS, no frustum planes)
    int countObjectsInCone(const Vector &origin, float yaw, float halfFov, float maxDistance, const Object *player,
                           std::map<std::string, std::pair<int, int> > *perClass = nullptr)
    {
        const double forwardX = std::sin(static_cast<double>(yaw)), forwardZ = std::cos(static_cast<double>(yaw));
        int count = 0;
        // the per appearance class tally (class name -> in the cone, rendered this frame)
        auto tally = [perClass](const Object *object)
        {
            if (!perClass)
                return;
            const Appearance *const appearance = object->getAppearance();
            std::pair<int, int> &entry = (*perClass)[typeid(*appearance).name()];
            ++entry.first;
            if (appearance->getRenderedThisFrame())
                ++entry.second;
        };
        for (int list = WOL_MarkerObjectsStart; list < WOL_MarkerObjectsEnd; ++list)
        {
            const int n = World::getNumberOfObjects(list);
            for (int i = 0; i < n; ++i)
            {
                const Object *object = World::getConstObject(list, i);
                if (!object || object == player || !object->getAppearance() || dynamic_cast<const NoRenderAppearance *>(object->getAppearance()))
                    continue;
                if (object->getParentCell() != CellProperty::getWorldCellProperty())
                    continue;
                const Vector p = object->getPosition_w();
                const double dx = static_cast<double>(p.x) - origin.x, dz = static_cast<double>(p.z) - origin.z;
                const double distance = std::sqrt(dx * dx + dz * dz);
                if (distance > maxDistance)
                    continue;
                const double radius = static_cast<double>(object->getAppearanceSphereRadius());
                if (distance <= radius)
                {
                    ++count;
                    tally(object);
                    continue;
                }
                const double cosine = (dx * forwardX + dz * forwardZ) / distance;
                const double angle = std::acos(cosine < -1.0 ? -1.0 : (cosine > 1.0 ? 1.0 : cosine));
                if (angle <= static_cast<double>(halfFov) + std::asin(radius / distance < 1.0 ? radius / distance : 1.0))
                {
                    ++count;
                    tally(object);
                }
            }
        }
        return count;
    }

    // objects with something to draw inside the frustum of a camera at `origin` looking along yaw / pitch (positive pitch looks down, as FreeCamera has it): a count from
    // positions and radii only (no DPVS, no frustum planes).  `margin` +1: an object counts when any part may be inside (conservative), -1: only when it lies completely inside.
    int countObjectsInFrustum(const Vector &origin, float yaw, float pitch, float horizontalFov, float verticalFov, float farPlane, float nearPlane, double margin,
                              const Object *player)
    {
        const double sy = std::sin(static_cast<double>(yaw)), cy = std::cos(static_cast<double>(yaw));
        const double sp = std::sin(static_cast<double>(pitch)), cp = std::cos(static_cast<double>(pitch));
        const double forward[3] = { sy * cp, -sp, cy * cp };
        const double right[3] = { cy, 0.0, -sy };
        const double up[3] = { sy * sp, cp, cy * sp };
        const double tanH = std::tan(static_cast<double>(horizontalFov) * 0.5), tanV = std::tan(static_cast<double>(verticalFov) * 0.5);
        int count = 0;
        for (int list = WOL_MarkerObjectsStart; list < WOL_MarkerObjectsEnd; ++list)
        {
            const int n = World::getNumberOfObjects(list);
            for (int i = 0; i < n; ++i)
            {
                const Object *object = World::getConstObject(list, i);
                if (!object || object == player || !object->getAppearance() || dynamic_cast<const NoRenderAppearance *>(object->getAppearance()))
                    continue;
                if (object->getParentCell() != CellProperty::getWorldCellProperty())
                    continue;
                const Vector p = object->getPosition_w();
                const double d[3] = { static_cast<double>(p.x) - origin.x, static_cast<double>(p.y) - origin.y, static_cast<double>(p.z) - origin.z };
                const double radius = static_cast<double>(object->getAppearanceSphereRadius()) * margin;
                const double z = d[0] * forward[0] + d[1] * forward[1] + d[2] * forward[2];
                const double x = d[0] * right[0] + d[1] * right[1] + d[2] * right[2];
                const double y = d[0] * up[0] + d[1] * up[1] + d[2] * up[2];
                if (z + radius < nearPlane || z - radius > farPlane)
                    continue;
                if (margin > 0)
                {
                    // the sphere of the object against the four side planes of the pyramid (a plane at angle a from the axis: |x| cos a <= z sin a + r)
                    const double rx = radius * std::sqrt(1.0 + tanH * tanH), ry = radius * std::sqrt(1.0 + tanV * tanV);
                    if (std::fabs(x) > z * tanH + rx || std::fabs(y) > z * tanV + ry)
                        continue;
                }
                else
                {
                    const double rx = -radius * std::sqrt(1.0 + tanH * tanH), ry = -radius * std::sqrt(1.0 + tanV * tanV);
                    if (z < rx * 0.0 || std::fabs(x) + rx > z * tanH || std::fabs(y) + ry > z * tanV)
                        continue;
                }
                ++count;
            }
        }
        return count;
    }

    // the objects drawn with the default appearance (the box with the question mark), world objects and their child objects (hardpoint attachments, the
    // interesting object disks ...), grouped by object template: "<object template> objects=<n> nearest=<distance from origin> appearanceFilename=<the template's>"
    // (the template's appearance name tells the reason: a file the install does not have, a skeletal template with missing assets ...)
    void gatherDefaultAppearanceReport(const Vector &origin, WorldReplayReport &report)
    {
        struct Entry { int objects = 0; double nearest = 1.0e30; std::string appearanceFilename; };
        std::map<std::string, Entry> perTemplate;
        int total = 0;
        const char *withoutTemplate = "(no template)";
        std::function<void(const Object &)> visit = [&](const Object &object)
        {
            const Appearance *const appearance = object.getAppearance();
            if (appearance && AppearanceTemplateList::isDefaultAppearanceTemplate(appearance->getAppearanceTemplate()))
            {
                ++total;
                const char *const templateName = object.getObjectTemplateName();
                Entry &entry = perTemplate[templateName ? templateName : withoutTemplate];
                ++entry.objects;
                const Vector p = object.getPosition_w();
                const double dx = static_cast<double>(p.x) - origin.x, dz = static_cast<double>(p.z) - origin.z;
                entry.nearest = (std::min)(entry.nearest, std::sqrt(dx * dx + dz * dz));
                if (const SharedObjectTemplate *const shared = dynamic_cast<const SharedObjectTemplate *>(object.getObjectTemplate()))
                    entry.appearanceFilename = shared->getAppearanceFilename();
            }
            for (int i = 0; i < object.getNumberOfChildObjects(); ++i)
                if (const Object *const child = object.getChildObject(i))
                    visit(*child);
        };
        for (int list = WOL_MarkerObjectsStart; list < WOL_MarkerObjectsEnd; ++list)
        {
            const int n = World::getNumberOfObjects(list);
            for (int i = 0; i < n; ++i)
                if (const Object *const object = World::getConstObject(list, i))
                    visit(*object);
        }
        // the static collidable flora of the terrain (ProceduralTerrainAppearance::createFlora): plain Objects in the world through Object::addToWorld, not in
        // the World's object lists
        report.collidableFloraObjects = 0;
        report.collidableFloraCached = 0;
        report.collidableFloraDefault = 0;
        if (const TerrainObject *const terrain = TerrainObject::getConstInstance())
            if (const ProceduralTerrainAppearance *const pta = dynamic_cast<const ProceduralTerrainAppearance *>(terrain->getAppearance()))
            {
                const int before = total;
                withoutTemplate = "(terrain collidable flora)";
                for (const auto &entry : pta->getFloraMap())
                    if (entry.second)
                    {
                        ++report.collidableFloraObjects;
                        visit(*entry.second);
                    }
                // the parked objects of the chunks the level of detail dropped keep their appearance (createFlora revives them): counted as well
                for (const auto &entry : pta->getCachedFloraMap())
                    if (entry.second)
                    {
                        ++report.collidableFloraCached;
                        visit(*entry.second);
                    }
                report.collidableFloraDefault = total - before;
            }
        {
            const ProceduralTerrainAppearance::CreateFloraStatistics &c = ProceduralTerrainAppearance::getCreateFloraStatistics();
            char line[256];
            std::snprintf(line, sizeof(line), "calls=%d alreadyThere=%d cleared=%d outsideChunk=%d noHeight=%d noFlora=%d revived=%d created=%d", c.calls, c.alreadyThere, c.cleared,
                          c.outsideChunk, c.noHeight, c.noFlora, c.revived, c.created);
            report.collidableFloraCalls = line;
        }
        report.defaultAppearanceObjects = total;
        report.defaultAppearanceTemplates.clear();
        for (std::map<std::string, Entry>::const_iterator it = perTemplate.begin(); it != perTemplate.end(); ++it)
        {
            char line[1024];
            std::snprintf(line, sizeof(line), "%s objects=%d nearest=%.1f appearanceFilename=%s", it->first.c_str(), it->second.objects, it->second.nearest,
                          it->second.appearanceFilename.c_str());
            report.defaultAppearanceTemplates.push_back(line);
        }
        report.defaultAppearanceRequests = AppearanceTemplateList::getDefaultFallbackCount();
        report.defaultAppearanceFallbacks.clear();
        for (std::map<std::string, int>::const_iterator it = AppearanceTemplateList::getDefaultFallbacks().begin(); it != AppearanceTemplateList::getDefaultFallbacks().end(); ++it)
            report.defaultAppearanceFallbacks.push_back(it->first + " x" + std::to_string(it->second));
    }

    // ---- the terrain half of the report ----
    const ClientProceduralTerrainAppearance *terrainAppearance(const TerrainObject &terrain)
    {
        return dynamic_cast<const ClientProceduralTerrainAppearance *>(terrain.getAppearance());
    }

    // the nodes of the quad tree that are selected for rendering (the leaves of the last level of detail pass)
    template <class F> void forEachSelectedLeaf(const TerrainObject &terrain, F function)
    {
        ClientProceduralTerrainAppearance *const appearance = const_cast<ClientProceduralTerrainAppearance *>(terrainAppearance(terrain));
        if (!appearance)
            return;
        TerrainQuadTree::Iterator it = appearance->getQuadTree().getIterator();
        for (TerrainQuadTree::Node *node = it.getCurNode(); node; node = it.descend())
            if (node->isSelectedForRender() && node->getChunk())
                function(*node, terrain.getChunkWidthInMeters());
    }

    // the number of selected leaves whose centre lies in the horizontal view cone (independent geometry: the angular size of the chunk widens the cone)
    int countSelectedLeavesInCone(const TerrainObject &terrain, const Vector &origin, float yaw, float halfFovRadians, float maxDistance)
    {
        const double forwardX = std::sin(static_cast<double>(yaw)), forwardZ = std::cos(static_cast<double>(yaw));
        int count = 0;
        forEachSelectedLeaf(terrain, [&](const TerrainQuadTree::Node &node, float chunkWidth)
        {
            const BoxExtent &extent = node.getChunk()->getBoxExtent();
            const double centerX = (static_cast<double>(extent.getMin().x) + extent.getMax().x) * 0.5;
            const double centerZ = (static_cast<double>(extent.getMin().z) + extent.getMax().z) * 0.5;
            const double width = static_cast<double>(node.getSize()) * chunkWidth;
            const double dx = centerX - origin.x, dz = centerZ - origin.z;
            const double distance = std::sqrt(dx * dx + dz * dz);
            const double radius = width * 0.7072;
            if (distance - radius > maxDistance)
                return;
            if (distance <= radius)
            {
                ++count;
                return;
            }
            const double cosine = (dx * forwardX + dz * forwardZ) / distance;
            const double angle = std::acos(cosine < -1.0 ? -1.0 : (cosine > 1.0 ? 1.0 : cosine));
            if (angle <= static_cast<double>(halfFovRadians) + std::asin(radius / distance))
                ++count;
        });
        return count;
    }

    void gatherTerrainReport(const TerrainObject &terrain, WorldReplayReport &report)
    {
        report.terrainLeaves = 0;
        forEachSelectedLeaf(terrain, [&](const TerrainQuadTree::Node &, float) { ++report.terrainLeaves; });
        if (const ClientProceduralTerrainAppearance *const appearance = terrainAppearance(terrain))
        {
            report.terrainChunksAlive = appearance->getNumberOfChunks();
            report.terrainChunksSubmitted = appearance->getRenderedChunkCount();
            report.terrainChunksCreated = appearance->getChunksBuilt();
            report.terrainGenerateSeconds = appearance->getChunkGenerateSeconds();
            report.terrainCreateSeconds = appearance->getChunkBuildSeconds();
        }
        report.terrainTilesSubmitted = TerrainSorterPrimitive::getLastFlushTiles();
        report.terrainModificationLayers = ClientObjectTerrainModificationNotification::getNumberOfInstances();
        ClientTerrainCollaborators &collaborators = ClientTerrainCollaborators::getInstance();
        report.floraManagers = collaborators.getNumberOfFloraManagers();
        report.waterManagers = collaborators.getNumberOfWaterManagers();
        report.waterObjects = collaborators.getNumberOfWaterObjects();
        for (int i = 0; i < 2; ++i)
        {
            ClientRadialFloraManager *const manager = i == 0 ? collaborators.getDynamicNearFloraManager() : collaborators.getDynamicFarFloraManager();
            if (ClientDynamicRadialFloraManager *const dynamic = dynamic_cast<ClientDynamicRadialFloraManager *>(manager))
            {
                report.dynamicFloraNodes += static_cast<int>(dynamic->getNumberOfRadialNodes());
                report.dynamicFloraQueued += dynamic->getNumberOfQueuedNodes();
                report.dynamicFloraPrimitives += dynamic->getNumberOfPrimitives();
            }
        }
        if (ClientStaticRadialFloraManager *const staticManager = dynamic_cast<ClientStaticRadialFloraManager *>(collaborators.getStaticNonCollidableFloraManager()))
        {
            report.staticFloraNodes = static_cast<int>(staticManager->getNumberOfRadialNodes());
            report.staticFloraFloraNodes = staticManager->getNumberOfFloraNodes();
        }
        if (const GroundEnvironment *const environment = collaborators.getEnvironment())
        {
            report.timeHour = environment->getHour();
            report.timeMinute = environment->getMinute();
            report.timeOfDayFraction = environment->getTimeRatio();
            report.fogEnabled = environment->getFogEnabled();
            report.fogDensity = environment->getFogDensity();
            const Object *const skyObjects[] = { environment->getCurrentSkyObject(), environment->getPreviousSkyObject(), environment->getStarsObject(),
                                                 environment->getCurrentBottomCloudsObject(), environment->getCurrentTopCloudsObject() };
            for (size_t i = 0; i < sizeof(skyObjects) / sizeof(skyObjects[0]); ++i)
                if (skyObjects[i] && skyObjects[i]->getAppearance())
                    ++report.skyObjects;
        }
    }

    void afterDraw()
    {
        RunState &st = *s_state;
        if (st.captureRequest == 0)
            return;
        WorldReplayReport &report = *st.report;
        TerrainObject *const terrain = TerrainObject::getInstance();
        if (st.captureRequest >= 4)
        {
            // the follow camera (4) and the interior (5) shots of the walk
            Graphics::setScreenShotFormat(GSSF_tga);
            const std::string &name = st.captureRequest == 4 ? st.base4 : (st.captureRequest == 5 ? st.base5 : st.baseAb[st.captureRequest - 6]);
            const bool written = Graphics::screenShot(name.c_str());
            Log::write("WorldReplay: %s screenshot %d %s", st.captureRequest >= 6 ? "shadow A/B" : "walk", st.captureRequest, written ? "written" : "FAILED");
            if (st.captureRequest >= 6)
                st.abShotDone = st.captureRequest;
            else
                st.walkShotDone = st.captureRequest;
            st.walkShotOk = written;
            st.captureRequest = 0;
            return;
        }
        if (st.captureRequest == 1)
        {
            report.objectsRendered = countRenderedObjects();
            report.skinnedPrimitiveDraws = SoftwareBlendSkeletalShaderPrimitive::getNumberOfDraws();
            {
                const ShadowBlobManager::DrawStatistics &blob = ShadowBlobManager::getDrawStatistics();
                report.blobPrimitivesSubmitted = blob.primitivesSubmitted;
                report.blobVerticesSubmitted = blob.verticesSubmitted;
                report.blobPrimitivesDrawn = blob.primitivesDrawn;
                report.blobObjects = blob.lastObjectCount;
                const ShadowVolume::DrawStatistics &volume = ShadowVolume::getDrawStatistics();
                report.shadowVolumesSubmitted = volume.volumesSubmitted;
                report.shadowVolumesAnimating = volume.animatingSubmitted;
                report.shadowScreenAlphaDrawn = volume.screenAlphaDrawn;
                const ParticleManager::DrawStatistics &particles = ParticleManager::getDrawStatistics();
                report.particleEffectsRendered = particles.effectsRendered;
                report.particleEmitterPrimitivesSubmitted = particles.emitterPrimitivesSubmitted;
                report.particleEmitterPrimitivesDrawn = particles.emitterPrimitivesDrawn;
                report.particlesDrawn = particles.particlesDrawn;
                report.particleEffectAppearances = ParticleEffectAppearance::getGlobalCount();
                report.particleEffects.clear();
                for (size_t i = 0; i < ParticleManager::getRecentEffects().size(); ++i)
                {
                    const ParticleManager::EffectInfo &effect = ParticleManager::getRecentEffects()[i];
                    char line[512];
                    std::snprintf(line, sizeof(line), "%s %.2f %.2f %.2f %d", effect.name.c_str(), effect.x, effect.y, effect.z, effect.particles);
                    report.particleEffects.push_back(line);
                }
            }
            report.localizationInstalled = LocalizationManager::isInstalled();
            if (ClientRegionManager::isInstalled())
            {
                report.clientRegionPlanet = ClientRegionManager::getCurrentPlanet();
                report.clientRegionCount = static_cast<int>(ClientRegionManager::getRegionCount());
                if (st.scene && st.scene->getPlayer())
                {
                    const StringId region = ClientRegionManager::getRegionOnCurrentPlanetAtPoint(st.scene->getPlayer()->getPosition_w());
                    if (!region.isInvalid())
                    {
                        report.regionAtPlayer = region.getCanonicalRepresentation();
                        if (report.localizationInstalled)
                            report.regionAtPlayerText = Unicode::wideToNarrow(region.localize());
                    }
                }
            }
            if (MoodManagerClient::isInstalled())
            {
                int moods = 0;
                Unicode::String name;
                for (uint32_t mood = 1; mood < 256; ++mood)
                    if (MoodManagerClient::getMoodName(mood, name))
                        ++moods;
                report.moodCount = moods;
            }
            if (PlanetMapManagerClient::isInstalled())
                report.planetMapLocations = static_cast<int>(PlanetMapManagerClient::getStoredStatic().size() + PlanetMapManagerClient::getStoredDynamic().size() +
                                                             PlanetMapManagerClient::getStoredPersist().size());
            report.playbackScriptUpdates = PlaybackScriptManager::getUpdateCount();
            report.communityManagerInstalled = CommunityManager::isInstalled();
            report.matchMakingManagerInstalled = MatchMakingManager::getHost() != nullptr;
            report.awayFromKeyBoardManagerInstalled = AwayFromKeyBoardManager::isInstalled();
            if (st.scene)
                gatherPlayerContainerReport(st.scene->getPlayer(), report);
            if (ObjectAttributeManager::isInstalled())
                report.attributeListsCached = static_cast<int>(ObjectAttributeManager::getCachedCount());
            if (WorldSnapshot::isInstalled())
            {
                report.snapshotNodes = WorldSnapshot::getReader().getNumberOfNodes();
                report.snapshotLoadedNodes = static_cast<int>(WorldSnapshot::getLoadedList().size());
                report.snapshotObjectsCreated = WorldSnapshot::getCounters().created;
                report.snapshotObjectsRefused = WorldSnapshot::getCounters().refused;
                countPortalObjects(report.snapshotBuildings, report.snapshotCells);
            }
            report.textureRendererTemplates = static_cast<int>(TextureRendererList::getNamedTemplateCount());
            report.sorterObjectPrimitives = ShaderPrimitiveSorter::getNumberOfAdds() - TerrainSorterPrimitive::getLastFlushNodes();
            if (terrain)
                gatherTerrainReport(*terrain, report);
            report.terrainNodes = TerrainSorterPrimitive::getLastFlushNodes();
            FreeCamera *camera = st.scene->getFreeCamera();
            const Vector position = camera->getPosition_w();
            report.farPlane = camera->getFarPlane();
            report.horizontalFov = camera->getHorizontalFieldOfView();
            std::map<std::string, std::pair<int, int> > perClass;
            report.objectsInViewCone = countObjectsInCone(position, camera->getYaw(), report.horizontalFov * 0.5f, report.farPlane, st.scene->getPlayer(), &perClass);
            report.appearanceClassesInCone.clear();
            for (std::map<std::string, std::pair<int, int> >::const_iterator it = perClass.begin(); it != perClass.end(); ++it)
            {
                char line[256];
                std::snprintf(line, sizeof(line), "%s inCone=%d rendered=%d", it->first.c_str(), it->second.first, it->second.second);
                report.appearanceClassesInCone.push_back(line);
            }
            if (terrain)
                report.terrainLeavesInCone = countSelectedLeavesInCone(*terrain, position, camera->getYaw(), report.horizontalFov * 0.5f, report.farPlane);
            report.cameraX = position.x;
            report.cameraY = position.y;
            report.cameraZ = position.z;
            report.cameraYaw = camera->getYaw();
            gatherDefaultAppearanceReport(position, report);   // the overview shot gathers again
            { const Vector k = camera->getObjectFrameK_w(), j = camera->getObjectFrameJ_w(); Log::write("WorldReplay: camera frame k (%.3f %.3f %.3f) j (%.3f %.3f %.3f) pitch %.3f mode %d", k.x, k.y, k.z, j.x, j.y, j.z, camera->getPitch(), camera->getMode()); }
        }
        else if (st.captureRequest == 2)
        {
            FreeCamera *camera = st.scene->getFreeCamera();
            const Vector position = camera->getPosition_w();
            report.rotatedCameraX = position.x;
            report.rotatedCameraY = position.y;
            report.rotatedCameraZ = position.z;
            report.rotatedCameraYaw = camera->getYaw();
        }
        else
        {
            FreeCamera *camera = st.scene->getFreeCamera();
            const Vector position = camera->getPosition_w();
            report.overviewX = position.x;
            report.overviewY = position.y;
            report.overviewZ = position.z;
            report.overviewYaw = camera->getYaw();
            report.overviewPitch = camera->getPitch();
            const float verticalFov = camera->getVerticalFieldOfView();
            report.objectsInOverviewFrustum = countObjectsInFrustum(position, report.overviewYaw, report.overviewPitch, report.horizontalFov, verticalFov, report.farPlane,
                                                                    camera->getNearPlane(), 1.0, st.scene->getPlayer());
            report.objectsInsideOverviewFrustum = countObjectsInFrustum(position, report.overviewYaw, report.overviewPitch, report.horizontalFov, verticalFov, report.farPlane,
                                                                        camera->getNearPlane(), -1.0, st.scene->getPlayer());
            report.objectsRenderedOverview = countRenderedObjects();
            if (st.scene && st.scene->getPlayer())
                gatherDefaultAppearanceReport(st.scene->getPlayer()->getPosition_w(), report);   // again, with the objects of the later messages
            report.sorterObjectPrimitivesOverview = ShaderPrimitiveSorter::getNumberOfAdds() - TerrainSorterPrimitive::getLastFlushNodes();
            if (terrain)
            {
                if (const ClientProceduralTerrainAppearance *const appearance = dynamic_cast<const ClientProceduralTerrainAppearance *>(terrain->getAppearance()))
                    report.terrainChunksSubmittedOverview = appearance->getRenderedChunkCount();
                report.terrainTilesSubmittedOverview = TerrainSorterPrimitive::getLastFlushTiles();
            }
        }
        Graphics::setScreenShotFormat(GSSF_tga);
        const bool written = Graphics::screenShot((st.captureRequest == 1 ? st.base1 : (st.captureRequest == 2 ? st.base2 : st.base3)).c_str());
        Log::write("WorldReplay: screenshot %d %s", st.captureRequest, written ? "written" : "FAILED");
        if (st.captureRequest == 1)
            st.captured1 = written;
        else if (st.captureRequest == 2)
            st.captured2 = written;
        else
            st.captured3 = written;
        st.captureRequest = 0;
    }

    // ---- the scene change probe -------------------------------------------------------------------------------------------------------------------
    // A planet change while a scene runs (a shuttle, a ticket): the server sends CmdStartScene, the client leaves its GroundScene (GameNetwork::startScene), builds the
    // scene of the new planet and the object stream of the new planet follows.  The probe sends the captured CmdStartScene again through MessageDispatch (so GameNetwork's listener
    // and the application's leave / create hooks run exactly as in the live client) and then routes the captured object stream through the production GameMessageRouter.

    // ---- the crowd (SWG_REPLAY_CROWD=<copies>) -----------------------------------------------------------------------------------------------------
    // A long session in a city leaves far more objects in the world than one capture holds.  The capture's object stream (creates, baselines, deltas, end of baselines,
    // containment) is fed <copies> more times with every object id moved by copy * 10^12 (the container ids too; the player's own objects and anything put into the
    // player stay out), so the world holds copies of the capture's real creatures, wearables, buildings, cells and items.  No original counterpart: a load for the
    // per frame paths and for the scene teardown the soak measures.
    int feedCrowd(ReplayConnection &connection, const ReplayConnection::StartScene &start, GroundScene &scene)
    {
        const char *const value = std::getenv("SWG_REPLAY_CROWD");
        const int copies = value ? std::atoi(value) : 0;
        if (copies <= 0)
            return 0;
        enum Kind { CreateByCrc, CreateByName, Baselines, Deltas, EndBaselines, Containment, KindCount };
        static const char *const names[KindCount] = { "SceneCreateObjectByCrc", "SceneCreateObjectByName", "BaselinesMessage", "DeltasMessage", "SceneEndBaselines",
                                                      "UpdateContainmentMessage" };
        uint32_t types[KindCount];
        for (int k = 0; k < KindCount; ++k)
            types[k] = GameNetworkMessage::calculateType(names[k]);
        int fed = 0;
        std::vector<uint8_t> bytes;
        for (int copy = 1; copy <= copies && copy <= 64; ++copy)
        {
            const int64_t offset = static_cast<int64_t>(copy) * INT64_C(1000000000000);
            connection.rewind();
            const uint8_t *data = nullptr;
            size_t size = 0;
            while (connection.next(data, size))
            {
                uint16_t count = 0;
                uint32_t type = 0;
                if (size < 14 || !GameNetworkMessage::peekHeader(data, size, count, type))
                    continue;
                int kind = 0;
                while (kind < KindCount && types[kind] != type)
                    ++kind;
                if (kind == KindCount)
                    continue;
                int64_t id = 0;
                std::memcpy(&id, data + 6, sizeof(id));                          // u16 member count, u32 type, then the object id of every one of these messages
                if (id == 0 || id == start.objectId)
                    continue;
                bytes.assign(data, data + size);
                id += offset;
                std::memcpy(&bytes[6], &id, sizeof(id));
                if (kind == Containment && size >= 22)
                {
                    int64_t container = 0;
                    std::memcpy(&container, data + 14, sizeof(container));
                    if (container == start.objectId)
                        continue;
                    if (container != 0)
                    {
                        container += offset;
                        std::memcpy(&bytes[14], &container, sizeof(container));
                    }
                }
                scene.receiveMessage(bytes.data(), bytes.size());
                ++fed;
            }
        }
        return fed;
    }

    struct SceneChangeFeed
    {
        ReplayConnection *connection = nullptr;
        MessageDispatch::Emitter *emitter = nullptr;
        int perFrame = 250;
        int fed = 0;
    };
    SceneChangeFeed *s_changeFeed = nullptr;

    // what the network pump of the original does for a session: every application message goes out by name through MessageDispatch
    void feedSceneChange(float)
    {
        if (!s_changeFeed)
            return;
        SceneChangeFeed &feed = *s_changeFeed;
        for (int i = 0; i < feed.perFrame; ++i)
        {
            const uint8_t *data = nullptr;
            size_t size = 0;
            if (!feed.connection->next(data, size))
                break;
            uint16_t count = 0;
            uint32_t type = 0;
            if (!GameNetworkMessage::peekHeader(data, size, count, type))
                continue;
            const GameMessageEnvelope envelope(type, Archive::ByteStream(data, size));
            feed.emitter->emitMessage(envelope);
            ++feed.fed;
        }
    }

    int countWorldObjects()
    {
        if (!World::isInstalled())
            return 0;
        int total = 0;
        for (int list = 0; list < static_cast<int>(WOL_Count); ++list)
            total += World::getNumberOfObjects(list);
        return total;
    }

    int countFootprints()
    {
        const LotManager *const lots = World::getLotManager();
        return lots ? lots->getNumberOfStructureFootprintEntries() : 0;
    }

    int countGroundScenesOnTheIoWinStack()
    {
        int count = 0;
        for (const IoWin *window = IoWinManager::top; window; window = window->getNext())
            if (dynamic_cast<const GroundScene *>(window))
                ++count;
        return count;
    }

    bool runSceneChangeProbe(RunState &state, GroundScene *&scene, ReplayConnection &connection, const ReplayConnection::StartScene &start, const WorldReplayOptions &options,
                             const std::string &base)
    {
        WorldReplayReport &report = *state.report;
        SceneChangeReport &sc = report.sceneChange;
        sc.ran = true;
        const auto fail = [&sc](const char *text) -> bool
        {
            sc.failure = text;
            Log::write("WorldReplay: scene change probe FAIL (%s)", text);
            return false;
        };
        if (!GameNetwork::isInstalled() || !GameMessageRouter::isInstalled() || !GameNetworkBindings::isInstalled() || !World::isInstalled() || !scene)
            return fail("the probe needs the production client (--cui): GameNetwork, the message router or the world is not installed");

        // the CmdStartScene of the capture; the connection stays positioned right behind it: the stream of the new scene
        std::vector<uint8_t> startBytes;
        connection.rewind();
        for (size_t i = 0; i <= start.messageIndex; ++i)
        {
            const uint8_t *data = nullptr;
            size_t size = 0;
            if (!connection.next(data, size))
                return fail("the capture ends before its CmdStartScene");
            if (i == start.messageIndex)
                startBytes.assign(data, data + size);
        }

        // the first scene, as the shots left it
        sc.worldObjectsBefore = countWorldObjects();
        sc.footprintsBefore = countFootprints();
        Object *const firstPlayer = scene->getPlayer();
        TerrainObject *const firstTerrain = TerrainObject::getInstance();
        Watcher<Object> oldPlayer(firstPlayer);
        Watcher<Object> oldTerrain(firstTerrain);
        std::vector<Watcher<Object> > oldObjects;
        for (int list = 0; list < static_cast<int>(WOL_Count); ++list)
            for (int i = 0; i < World::getNumberOfObjects(list); ++i)
            {
                Object *const object = World::getObject(list, i);
                if (object && object != firstPlayer && object != firstTerrain)
                    oldObjects.push_back(Watcher<Object>(object));
            }
        sc.oldObjectsWatched = static_cast<int>(oldObjects.size());
        const int announcementsBefore = Game::getSceneChangedCount();
        const uint64_t routedBefore = GameMessageRouter::getRoutedCount();
        if (!firstTerrain || !firstPlayer || sc.worldObjectsBefore <= 0)
            return fail("the first scene has no terrain, player or world objects");

        // the server sends CmdStartScene (the user picked a character earlier: the scene command is accepted)
        GameNetwork::setAcceptSceneCommand(true);
        MessageDispatch::Emitter emitter;
        {
            uint16_t count = 0;
            uint32_t type = 0;
            if (!GameNetworkMessage::peekHeader(startBytes.data(), startBytes.size(), count, type))
                return fail("the captured CmdStartScene has no header");
            const GameMessageEnvelope envelope(type, Archive::ByteStream(startBytes.data(), startBytes.size()));
            // the stall the player sees between the server's CmdStartScene and the loading page: the delivery leaves the old scene and constructs the new one
            const double changeStart = RuntimeProbe::wallClockMilliseconds();
            emitter.emitMessage(envelope);
            sc.changeMs = RuntimeProbe::wallClockMilliseconds() - changeStart;
            sc.leaveMs = GameNetworkBindings::getLastLeaveMilliseconds();
            sc.resetWorldMs = GameNetworkBindings::getLastResetWorldMilliseconds();
            sc.constructMs = sc.changeMs - sc.leaveMs;
            const GroundScene::TeardownStatistics &teardown = GroundScene::getLastTeardownStatistics();
            sc.teardownMs = teardown.totalMs;
            sc.teardownWorldMs = teardown.worldMs;
            sc.teardownTerrainMs = teardown.terrainMs;
            sc.teardownSceneChangedMs = teardown.sceneChangedMs;
            sc.teardownChunks = teardown.terrainChunks;
            sc.teardownObjects = teardown.worldObjects;
            Log::write("WorldReplay: scene change stall %.0f ms: leave %.0f ms (~GroundScene %.0f ms: world %.0f ms of %d objects, terrain %.0f ms of %d chunks, SCENE_CHANGED %.0f ms; "
                       "store reset %.0f ms), new scene %.0f ms", sc.changeMs, sc.leaveMs, sc.teardownMs, sc.teardownWorldMs, sc.teardownObjects, sc.teardownTerrainMs,
                       sc.teardownChunks, sc.teardownSceneChangedMs, sc.resetWorldMs, sc.constructMs);
        }
        GroundScene *const changed = dynamic_cast<GroundScene *>(Game::getScene());
        sc.sceneChangedAnnouncements = Game::getSceneChangedCount() - announcementsBefore;
        sc.newSceneIsGameScene = changed != nullptr;
        if (!changed)
            return fail("CmdStartScene did not make a new ground scene the game's scene");
        sc.loadingPageUp = CuiLoadingManager::getFullscreenLoadingEnabled();       // the new scene (GroundScene::init(1)) put the loading page up
        scene = changed;
        state.scene = changed;
        sc.oldSceneGone = countGroundScenesOnTheIoWinStack() == 1;
        sc.oldPlayerGone = oldPlayer.getPointer() == nullptr;
        sc.oldTerrainGone = oldTerrain.getPointer() == nullptr;
        sc.worldInstalled = World::isInstalled();
        if (!sc.oldSceneGone)
            return fail("the first ground scene is still on the IoWinManager stack after the scene change");

        // the stream of the new planet: through the production router, in frames
        SceneChangeFeed feed;
        feed.connection = &connection;
        feed.emitter = &emitter;
        s_changeFeed = &feed;
        struct FeedReset { ~FeedReset() { s_changeFeed = nullptr; } } feedReset;       // the feed lives in this function; the frames after it feed nothing
        Game::Hooks hooks = { nullptr, &feedSceneChange, &afterDraw };
        hooks.uiUpdate = options.uiUpdate;
        Game::setHooks(hooks);
        GroundScene::setLoadingScreenRender(false);        // the replay ends the intro spin of a new scene at once (see runWorldReplay)
        int frames = 0;
        int settle = -1;
        for (; frames < options.maxFrames && !Game::isDone(); ++frames)
        {
            ShaderPrimitiveSorter::resetNumberOfAdds();
            Game::runGameLoopOnce(false, nullptr, 0, 0);
            ++report.framesRun;
            if (dynamic_cast<GroundScene *>(Game::getScene()) != changed)
                return fail("the game's scene changed again while the new planet loaded");
            if (connection.atEnd() && !changed->isLoading())
            {
                if (settle < 0)
                    settle = 30;                           // the terrain refines a few levels per frame, the HUD and the objects settle
                else if (--settle <= 0)
                    break;
            }
        }
        sc.framesToReady = frames;
        sc.messagesFed = feed.fed;
        feed.perFrame = 0;                                 // the shot frame and the frames after it feed nothing
        sc.newSceneReady = !changed->isLoading();

        // the shot of the new scene (the walk phase's follow shot slot)
        state.base4 = base + "_scene_change";
        state.captureRequest = 4;
        state.walkShotDone = 0;
        ShaderPrimitiveSorter::resetNumberOfAdds();
        Game::runGameLoopOnce(false, nullptr, 0, 0);
        ++report.framesRun;
        TerrainObject *const terrain = TerrainObject::getInstance();
        if (state.walkShotDone == 4 && state.walkShotOk)
        {
            unsigned char clear[3] = { 0, 0, 0 };
            if (terrain)
            {
                const swg::terrain::PackedRgb clearColor = terrain->getClearColor();
                clear[0] = clearColor.r;
                clear[1] = clearColor.g;
                clear[2] = clearColor.b;
            }
            Image image;
            if (readTga(state.base4 + ".tga", image))
            {
                const Metrics m = measure(image, clear);
                sc.coverage = m.coverage;
                sc.distinctColors = m.distinct;
                if (writePng(state.base4 + ".png", image))
                    sc.shot = state.base4 + ".png";
            }
        }

        // what is left of the first planet, what the second has
        sc.oldPlayerGone = oldPlayer.getPointer() == nullptr;
        sc.oldTerrainGone = oldTerrain.getPointer() == nullptr;
        sc.oldObjectsAlive = 0;
        for (size_t i = 0; i < oldObjects.size(); ++i)
            if (oldObjects[i].getPointer())
                ++sc.oldObjectsAlive;
        sc.worldObjectsAfter = countWorldObjects();
        sc.footprintsAfter = countFootprints();
        sc.newTerrain = terrain != nullptr;
        if (terrain)
            if (const ClientProceduralTerrainAppearance *const appearance = terrainAppearance(*terrain))
                sc.terrainChunksAfter = appearance->getNumberOfChunks();
        Object *const newPlayer = changed->getPlayer();
        // a new player object can be allocated at the address of the first scene's (deleted) one: once the watcher says that one is gone, any player is a new one
        sc.newPlayer = newPlayer != nullptr && (newPlayer != firstPlayer || oldPlayer.getPointer() == nullptr);
        sc.newPlayerInWorld = newPlayer && newPlayer->isInWorld();
        if (newPlayer)
        {
            const Vector p = newPlayer->getPosition_w();
            sc.playerX = p.x;
            sc.playerY = p.y;
            sc.playerZ = p.z;
        }
        sc.musicInstalled = GameMusicManager::getState().numberOfEnterSounds > 0;
        sc.loadingPageDown = !CuiLoadingManager::getFullscreenLoadingEnabled();    // the end of loading took it down again
        sc.routerGateOpen = GameMessageRouter::getRoutedCount() > routedBefore;
        sc.objectsRenderedAfter = countRenderedObjects();
        Log::write("WorldReplay: scene change: world objects %d -> %d, footprints %d -> %d, old objects alive %d of %d, old player gone %d, old terrain gone %d, %d ground scene(s) on the IoWin stack, "
                   "%d frames, %d messages through the router, announcements %d",
                   sc.worldObjectsBefore, sc.worldObjectsAfter, sc.footprintsBefore, sc.footprintsAfter, sc.oldObjectsAlive, sc.oldObjectsWatched, sc.oldPlayerGone ? 1 : 0,
                   sc.oldTerrainGone ? 1 : 0, countGroundScenesOnTheIoWinStack(), sc.framesToReady, sc.messagesFed, sc.sceneChangedAnnouncements);

        if (sc.sceneChangedAnnouncements < 2)
            return fail("the scene change did not announce both the old scene's end and the new scene");
        if (!sc.oldPlayerGone)
            return fail("the first scene's player survived the scene change");
        if (!sc.oldTerrainGone)
            return fail("the first scene's terrain survived the scene change");
        if (sc.oldObjectsAlive != 0)
            return fail("objects of the first planet survived the scene change");
        if (!sc.newTerrain || sc.terrainChunksAfter <= 0)
            return fail("the new scene has no terrain (the old scene's destructor destroyed it?)");
        if (!sc.musicInstalled)
            return fail("the game music manager is not installed in the new scene");
        if (!sc.newPlayer)
            return fail("the new scene has no new player object");
        if (!sc.routerGateOpen)
            return fail("no message of the new planet's stream reached the production router");
        if (!sc.newSceneReady)
            return fail("the new scene did not finish loading");
        if (!sc.loadingPageUp)
            return fail("the new scene did not put the full screen loading page up");
        if (!sc.loadingPageDown)
            return fail("the loading page is still up after the new scene finished loading");
        if (options.afterSceneChange)
        {
            // the travel / dance / social messages of the Core3 server through the production dispatch, in the scene the change made (the application's FlowProbe)
            sc.flowsRan = true;
            sc.flowsOk = options.afterSceneChange(*changed, sc.flowLines);
            for (size_t i = 0; i < sc.flowLines.size(); ++i)
                Log::write("WorldReplay: flow %s", sc.flowLines[i].c_str());
            if (!sc.flowsOk)
                return fail("a flow check of the production client failed (see the flow lines of the report)");
        }
        sc.ok = true;
        Log::write("WorldReplay: scene change probe PASS");
        return true;
    }

    // ---- the single player probe (SWG_TEST_OFFLINE_SCENE) ----------------------------------------------------------------------------------------

    // frames until the scene is ready (+0xa3 down) and the terrain refined a little; false when the frame budget ran out or the game's scene changed under it
    bool runUntilReady(GroundScene *scene, int maxFrames, int &frames, WorldReplayReport &report)
    {
        int settle = -1;
        for (frames = 0; frames < maxFrames && !Game::isDone(); ++frames)
        {
            ShaderPrimitiveSorter::resetNumberOfAdds();
            Game::runGameLoopOnce(false, nullptr, 0, 0);
            ++report.framesRun;
            if (dynamic_cast<GroundScene *>(Game::getScene()) != scene)
                return false;
            if (!scene->isLoading())
            {
                if (settle < 0)
                    settle = 30;
                else if (--settle <= 0)
                    return true;
            }
        }
        return !scene->isLoading();
    }

    // frames until `seconds` of game time passed (GroundEnvironment blends a new environment block in over 5 s: the sky of a new scene fades in)
    void runForSeconds(float seconds, int maxFrames, WorldReplayReport &report)
    {
        const float start = Game::getElapsedTime();
        for (int i = 0; i < maxFrames && !Game::isDone() && Game::getElapsedTime() - start < seconds; ++i)
        {
            ShaderPrimitiveSorter::resetNumberOfAdds();
            Game::runGameLoopOnce(false, nullptr, 0, 0);
            ++report.framesRun;
        }
    }

    void runFrames(int count, WorldReplayReport &report)
    {
        for (int i = 0; i < count && !Game::isDone(); ++i)
        {
            ShaderPrimitiveSorter::resetNumberOfAdds();
            Game::runGameLoopOnce(false, nullptr, 0, 0);
            ++report.framesRun;
        }
    }

    int terrainChunkCount()
    {
        TerrainObject *const terrain = TerrainObject::getInstance();
        const ClientProceduralTerrainAppearance *const appearance = terrain ? terrainAppearance(*terrain) : nullptr;
        return appearance ? appearance->getNumberOfChunks() : 0;
    }

    // one frame drawn into "<base>.tga" (the walk's shot slot 4), converted to "<base>.png"; the coverage and colour count against the terrain's clear colour
    void offlineShot(RunState &state, const std::string &base, WorldReplayReport &report, std::string &shot, double &coverage, int &colors)
    {
        state.base4 = base;
        state.captureRequest = 4;
        state.walkShotDone = 0;
        ShaderPrimitiveSorter::resetNumberOfAdds();
        Game::runGameLoopOnce(false, nullptr, 0, 0);
        ++report.framesRun;
        if (state.walkShotDone != 4 || !state.walkShotOk)
            return;
        unsigned char clear[3] = { 0, 0, 0 };
        if (TerrainObject *const terrain = TerrainObject::getInstance())
        {
            const swg::terrain::PackedRgb clearColor = terrain->getClearColor();
            clear[0] = clearColor.r;
            clear[1] = clearColor.g;
            clear[2] = clearColor.b;
        }
        Image image;
        if (readTga(base + ".tga", image))
        {
            const Metrics m = measure(image, clear);
            coverage = m.coverage;
            colors = m.distinct;
            if (writePng(base + ".png", image))
                shot = base + ".png";
        }
    }

    bool runOfflineSceneProbe(RunState &state, GroundScene *&scene, const WorldReplayOptions &options, const std::string &base)
    {
        WorldReplayReport &report = *state.report;
        OfflineSceneReport &o = report.offlineScene;
        o.ran = true;
        const auto fail = [&o](const char *text) -> bool
        {
            o.failure = text;
            Log::write("WorldReplay: single player probe FAIL (%s)", text);
            return false;
        };
        if (!scene || !OfflineScene::getFiles())
            return fail("no scene or no TreeFile (SetupClientGame::installFileAccess) for the single player scene");
        // no server stream in single player: the frames of the probe feed nothing (the screenshots still go through afterDraw)
        Game::Hooks hooks = { nullptr, nullptr, &afterDraw };
        hooks.uiUpdate = options.uiUpdate;
        Game::setHooks(hooks);
        const std::string terrainFile = scene->getTerrainFileName();
        Object *const firstPlayer = scene->getPlayer();
        ClientObject *const firstClientPlayer = firstPlayer ? firstPlayer->asClientObject() : nullptr;
        const char *const firstTemplate = firstClientPlayer ? firstClientPlayer->getTemplateName() : nullptr;
        o.expectedTemplate = firstTemplate ? firstTemplate : "object/creature/player/shared_human_male.iff";
        Watcher<Object> oldPlayer(firstPlayer);

        // the login screen's "local" button and the scene selection: no scene runs there, so the replay's network scene is left first, the way
        // GameNetwork::startScene leaves one (IoWin::close, the deleting destructor)
        Game::setSinglePlayer(true);
        o.singlePlayer = Game::getSinglePlayer();
        state.scene = nullptr;
        DebugHeapCheck::beginTeardown("single player probe: replay scene");      // SWG_DEBUG_HEAP_CHECK only
        scene->close();
        delete scene;
        scene = nullptr;
        DebugHeapCheck::endTeardown("single player probe: replay scene");
        o.oldPlayerGone = oldPlayer.getPointer() == nullptr;
        if (!OfflineScene::startScene(terrainFile, o.expectedTemplate, nullptr))
            return fail("OfflineScene::startScene refused the capture's terrain");
        GroundScene *const offline = dynamic_cast<GroundScene *>(Game::getScene());
        o.started = offline != nullptr;
        if (!offline)
            return fail("the single player scene is not the game's scene");
        scene = offline;
        state.scene = offline;
        o.isGameScene = true;
        o.oldSceneGone = countGroundScenesOnTheIoWinStack() == 1;
        o.serverSceneReadyAtStart = offline->getServerSceneReady();
        o.loadingAtStart = offline->isLoading();
        GroundScene::setLoadingScreenRender(false);        // the replay ends the intro spin at once (see runWorldReplay)

        o.expectedX = ConfigClientGame::getSinglePlayerStartLocationX();
        o.expectedY = ConfigClientGame::getSinglePlayerStartLocationY();
        o.expectedZ = ConfigClientGame::getSinglePlayerStartLocationZ();
        o.expectedName = ConfigClientGame::getPlayerName();
        if (!runUntilReady(offline, 3000, o.framesToReady, report))
            return fail("the single player scene did not finish loading");
        o.sceneReady = !offline->isLoading();
        Object *const player = offline->getPlayer();
        if (!player)
            return fail("the single player scene has no player");
        ClientObject *const clientPlayer = player->asClientObject();
        o.playerName = clientPlayer ? Unicode::wideToNarrow(clientPlayer->getObjectName()) : std::string();
        o.playerDebugName = player->getDebugName() ? player->getDebugName() : "";
        o.playerTemplate = clientPlayer && clientPlayer->getTemplateName() ? clientPlayer->getTemplateName() : "";
        const Vector position = player->getPosition_w();
        o.playerX = position.x;
        o.playerY = position.y;
        o.playerZ = position.z;
        o.playerInWorld = player->isInWorld();
        o.playerAuthoritative = player->isAuthoritative();
        o.collisionPlayer = player->getCollisionProperty() && player->getCollisionProperty()->isPlayer();
        o.playerControllerIsPlayer = dynamic_cast<PlayerCreatureController *>(player->getController()) != nullptr;
        o.terrainChunks = terrainChunkCount();
        runForSeconds(6.0f, 4000, report);                // the environment block of the new scene blends in over 5 s (the sky)
        offlineShot(state, base + "_offline", report, o.shot, o.coverage, o.distinctColors);
        Log::write("WorldReplay: single player scene ready after %d frames: player '%s' (%s) at (%.2f, %.2f, %.2f), in world %d, authoritative %d, chunks %d",
                   o.framesToReady, o.playerName.c_str(), o.playerTemplate.c_str(), o.playerX, o.playerY, o.playerZ, o.playerInWorld ? 1 : 0, o.playerAuthoritative ? 1 : 0,
                   o.terrainChunks);

        // the Locations dialog inside the planet: the same terrain, no camera path
        {
            o.localRan = true;
            o.localTargetX = o.playerX + 48.0f;
            o.localTargetZ = o.playerZ + 36.0f;
            o.localResult = OfflineScene::teleport(terrainFile, std::string(), false, Vector(o.localTargetX, o.playerY, o.localTargetZ));
            o.localTransformSent = OfflineScene::getLastTeleport().transformSent;
            runFrames(60, report);
            o.localSceneKept = dynamic_cast<GroundScene *>(Game::getScene()) == offline && !OfflineScene::getLastTeleport().sceneReplaced;
            if (Object *const p = offline->getPlayer())
            {
                o.localEndX = p->getPosition_w().x;
                o.localEndZ = p->getPosition_w().z;
            }
        }

        // a terrain file that does not exist: Warning, the dialog stays, the scene is kept
        {
            o.missingRan = true;
            o.missingResult = OfflineScene::teleport("terrain/w21_01_no_such_planet.trn", std::string(), false, Vector(0.0f, 0.0f, 0.0f));
            o.missingReported = OfflineScene::getLastTeleport().terrainMissing;
            o.missingSceneKept = dynamic_cast<GroundScene *>(Game::getScene()) == offline;
        }

        // another planet: a new single player scene of the player's template, the portal camera gets the location's camera path
        {
            o.otherRan = true;
            o.otherTerrain = terrainFile.find("tatooine") != std::string::npos ? "terrain/naboo.trn" : "terrain/tatooine.trn";
            o.otherCurrentTerrain = terrainFile;
            o.otherTargetX = 100.0f;
            o.otherTargetZ = -150.0f;
            Watcher<Object> previousPlayer(offline->getPlayer());
            o.otherResult = OfflineScene::teleport(o.otherTerrain, "camera/w21_01_probe_path.iff", true, Vector(o.otherTargetX, 0.0f, o.otherTargetZ));
            const OfflineScene::TeleportReport &t = OfflineScene::getLastTeleport();
            o.otherSceneReplaced = t.sceneReplaced;
            o.otherTransformSent = t.transformSent;
            o.otherCameraPathLoaded = t.cameraPathLoaded;
            o.otherOldPlayerGone = previousPlayer.getPointer() == nullptr;
            // the old scene is deleted before the new one is made, so the heap can hand the new scene the old one's address; the teleport's own report
            // (the scene was replaced) decides, not a comparison with the dangling pointer (a Release full run failed on exactly that address reuse)
            GroundScene *const other = dynamic_cast<GroundScene *>(Game::getScene());
            if (!other || !o.otherSceneReplaced)
                return fail("the teleport to another planet did not build a new single player scene");
            scene = other;
            state.scene = other;
            GroundScene::setLoadingScreenRender(false);
            Object *const newPlayer = other->getPlayer();
            o.otherNewPlayer = newPlayer != nullptr;
            ClientObject *const newClientPlayer = newPlayer ? newPlayer->asClientObject() : nullptr;
            o.otherPlayerTemplate = newClientPlayer && newClientPlayer->getTemplateName() ? newClientPlayer->getTemplateName() : "";
            if (!runUntilReady(other, 3000, o.otherFramesToReady, report))
                return fail("the scene of the other planet did not finish loading");
            o.otherSceneReady = !other->isLoading();
            if (Object *const p = other->getPlayer())
            {
                o.otherEndX = p->getPosition_w().x;
                o.otherEndZ = p->getPosition_w().z;
            }
            o.otherTerrainChunks = terrainChunkCount();
            runForSeconds(6.0f, 4000, report);
            offlineShot(state, base + "_offline_other", report, o.otherShot, o.otherCoverage, o.otherColors);
        }

        const float localError = std::fabs(o.localEndX - o.localTargetX) + std::fabs(o.localEndZ - o.localTargetZ);
        const float otherError = std::fabs(o.otherEndX - o.otherTargetX) + std::fabs(o.otherEndZ - o.otherTargetZ);
        Log::write("WorldReplay: single player teleports: local (%.2f, %.2f) -> (%.2f, %.2f), other planet %s (%.2f, %.2f) -> (%.2f, %.2f)", o.localTargetX, o.localTargetZ,
                   o.localEndX, o.localEndZ, o.otherTerrain.c_str(), o.otherTargetX, o.otherTargetZ, o.otherEndX, o.otherEndZ);
        if (!o.singlePlayer || !o.oldSceneGone || !o.oldPlayerGone)
            return fail("the replay's network scene was not left (single player flag, IoWin stack, old player)");
        if (!o.serverSceneReadyAtStart || !o.loadingAtStart)
            return fail("the single player constructor did not set +0xa5 / +0xa3");
        if (o.playerName != o.expectedName || o.playerDebugName != o.expectedName || o.playerTemplate != o.expectedTemplate)
            return fail("the single player is not named after [ClientGame] playerName or has another template");
        if (std::fabs(o.playerX - o.expectedX) > 0.001f || std::fabs(o.playerZ - o.expectedZ) > 0.001f)
            return fail("the single player does not stand at [ClientGame] singlePlayerStartLocation");
        if (!o.playerInWorld || !o.playerAuthoritative || !o.collisionPlayer || !o.playerControllerIsPlayer)
            return fail("the single player is not in the world, not authoritative, not the collision player or has no PlayerCreatureController");
        if (o.terrainChunks <= 0 || o.shot.empty())
            return fail("the single player scene has no terrain chunks or no picture");
        if (!o.localResult || !o.localTransformSent || !o.localSceneKept || localError > 0.5f)
            return fail("the teleport inside the planet did not move the player in the same scene");
        if (o.missingResult || !o.missingReported || !o.missingSceneKept)
            return fail("the teleport to a missing terrain file did not leave the scene alone");
        if (!o.otherResult || !o.otherSceneReplaced || !o.otherOldPlayerGone || !o.otherNewPlayer || !o.otherSceneReady || !o.otherTransformSent || !o.otherCameraPathLoaded)
            return fail("the teleport to another planet did not replace the scene, the player or the camera path");
        if (o.otherPlayerTemplate != o.expectedTemplate || otherError > 0.5f)
            return fail("the player of the other planet has another template or is not at the location");
        o.ok = true;
        Log::write("WorldReplay: single player probe PASS");
        return true;
    }
}

void SceneChangeReport::clear()
{
    ran = ok = false;
    failure.clear();
    sceneChangedAnnouncements = 0;
    worldObjectsBefore = worldObjectsAfter = footprintsBefore = footprintsAfter = 0;
    oldObjectsWatched = oldObjectsAlive = 0;
    oldPlayerGone = oldTerrainGone = oldSceneGone = false;
    newTerrain = newPlayer = newPlayerInWorld = newSceneReady = newSceneIsGameScene = false;
    worldInstalled = musicInstalled = routerGateOpen = false;
    loadingPageUp = loadingPageDown = false;
    flowsRan = flowsOk = false;
    flowLines.clear();
    framesToReady = messagesFed = terrainChunksAfter = objectsRenderedAfter = 0;
    playerX = playerY = playerZ = 0.0f;
    shot.clear();
    coverage = 0.0;
    distinctColors = 0;
    changeMs = leaveMs = teardownMs = resetWorldMs = teardownWorldMs = teardownTerrainMs = teardownSceneChangedMs = constructMs = 0.0;
    teardownChunks = teardownObjects = 0;
}

void OfflineSceneReport::clear()
{
    ran = ok = false;
    failure.clear();
    singlePlayer = started = isGameScene = oldSceneGone = oldPlayerGone = false;
    serverSceneReadyAtStart = loadingAtStart = sceneReady = false;
    framesToReady = 0;
    playerName.clear();
    playerDebugName.clear();
    playerTemplate.clear();
    expectedName.clear();
    expectedTemplate.clear();
    playerX = playerY = playerZ = expectedX = expectedY = expectedZ = 0.0f;
    playerInWorld = playerAuthoritative = collisionPlayer = playerControllerIsPlayer = false;
    terrainChunks = 0;
    shot.clear();
    coverage = 0.0;
    distinctColors = 0;
    localRan = localResult = localSceneKept = localTransformSent = false;
    localTargetX = localTargetZ = localEndX = localEndZ = 0.0f;
    otherRan = otherResult = otherSceneReplaced = otherOldPlayerGone = otherNewPlayer = otherSceneReady = otherTransformSent = otherCameraPathLoaded = false;
    otherTerrain.clear();
    otherCurrentTerrain.clear();
    otherPlayerTemplate.clear();
    otherTargetX = otherTargetZ = otherEndX = otherEndZ = 0.0f;
    otherFramesToReady = otherTerrainChunks = 0;
    otherShot.clear();
    otherCoverage = 0.0;
    otherColors = 0;
    missingRan = missingResult = missingReported = missingSceneKept = false;
}

void WorldReplayReport::clear()
{
    sceneChange.clear();
    offlineScene.clear();
    ok = false;
    failure.clear();
    sceneName.clear();
    terrainFile.clear();
    playerId = 0;
    startX = startY = startZ = 0.0f;
    cameraX = cameraY = cameraZ = cameraYaw = 0.0f;
    rotatedCameraYaw = rotatedCameraX = rotatedCameraY = rotatedCameraZ = 0.0f;
    eyeHeight = 0.0f;
    messagesTotal = messagesFed = framesRun = framesWhileLoading = realObjects = objectsRendered = 0;
    terrainLeaves = terrainChunksAlive = terrainChunksSubmitted = terrainTilesSubmitted = terrainNodes = terrainChunksCreated = 0;
    terrainModificationLayers = 0;
    sceneReadySent = serverSceneReady = false;
    loaderInstalled = loaderIdleAtReady = loaderIdleAtEnd = fileCachingDoneAtReady = false;
    loaderExtensions = loaderExtensionsBound = loaderFileRecordLists = 0;
    loaderRequestsAtReady = loaderCallbacksAtReady = loaderCancelledAtReady = loaderRequests = loaderCallbacks = loaderCancelled = loaderFilesRead = 0;
    searchCacheFiles = 0;
    searchCacheBytes = 0;
    preloadedAssets = 0;
    memoryBytesAllocated = 0;
    memoryMaximumBytesAllocated = 0;
    memoryAllocations = 0;
    memoryLimitMegabytes = 0;
    memoryCounting = false;
    garbageCollections = 0;
    preloadSeconds = 0.0;
    preloadMegabytes = 0.0;
    terrainLeavesInCone = objectsInViewCone = 0;
    farPlane = horizontalFov = 0.0f;
    terrainGenerateSeconds = terrainCreateSeconds = 0.0;
    sorterObjectPrimitives = 0;
    shot1.clear();
    shot2.clear();
    shot3.clear();
    overviewX = overviewY = overviewZ = overviewYaw = overviewPitch = 0.0f;
    objectsInOverviewFrustum = objectsInsideOverviewFrustum = objectsRenderedOverview = sorterObjectPrimitivesOverview = 0;
    terrainChunksSubmittedOverview = terrainTilesSubmittedOverview = 0;
    coverage3 = difference13 = 0.0;
    distinctColors3 = 0;
    coverage1 = coverage2 = difference12 = 0.0;
    distinctColors1 = distinctColors2 = 0;
    clearR = clearG = clearB = 0;
    width = height = 0;
    unimplemented.clear();
    appearanceClassesInCone.clear();
    skinnedPrimitiveDraws = 0;
    abTaken = false;
    abNoiseDarker = abNoiseLighter = abDarker = abLighter = 0;
    abOn.clear();
    abOn2.clear();
    abOff.clear();
    blobPrimitivesSubmitted = blobVerticesSubmitted = blobPrimitivesDrawn = blobObjects = 0;
    shadowVolumesSubmitted = shadowVolumesAnimating = shadowScreenAlphaDrawn = 0;
    particleEffects.clear();
    particleEffectsRendered = particleEmitterPrimitivesSubmitted = particleEmitterPrimitivesDrawn = particlesDrawn = particleEffectAppearances = 0;
    localizationInstalled = false;
    clientRegionPlanet.clear();
    clientRegionCount = 0;
    regionAtPlayer.clear();
    regionAtPlayerText.clear();
    moodCount = 0;
    planetMapLocations = 0;
    attributeListsCached = 0;
    playbackScriptUpdates = 0;
    communityManagerInstalled = matchMakingManagerInstalled = awayFromKeyBoardManagerInstalled = false;
    snapshotNodes = snapshotLoadedNodes = snapshotObjectsCreated = snapshotObjectsRefused = snapshotBuildings = snapshotCells = 0;
    timeHour = timeMinute = 0;
    timeOfDayFraction = 0.0f;
    fogEnabled = false;
    fogDensity = 0.0f;
    floraManagers = waterManagers = waterObjects = 0;
    dynamicFloraNodes = dynamicFloraQueued = dynamicFloraPrimitives = staticFloraNodes = staticFloraFloraNodes = skyObjects = 0;
    belowWater = false;
    textureRendererTemplates = 0;
    playerSlottedContainer = false;
    playerContainerContents = playerSlottedItems = 0;
    defaultAppearanceObjects = defaultAppearanceRequests = 0;
    collidableFloraObjects = collidableFloraCached = collidableFloraDefault = 0;
    collidableFloraCalls.clear();
    defaultAppearanceTemplates.clear();
    defaultAppearanceFallbacks.clear();
    playerInventory.clear();
    playerDatapad.clear();
}

// the shot of another host (the offline space flight): "<base>.tga" (what Graphics::screenShot wrote) as "<base>.png", measured against `clear`
bool convertWorldReplayShot(const std::string &base, const unsigned char clear[3], std::string &png, double &coverage, int &distinctColors, int &width, int &height)
{
    Image image;
    if (!readTga(base + ".tga", image))
        return false;
    const Metrics m = measure(image, clear);
    coverage = m.coverage;
    distinctColors = m.distinct;
    width = image.width;
    height = image.height;
    if (!writePng(base + ".png", image))
        return false;
    png = base + ".png";
    return true;
}

double worldReplayShotDifference(const std::string &baseA, const std::string &baseB)
{
    Image a, b;
    if (!readTga(baseA + ".tga", a) || !readTga(baseB + ".tga", b))
        return -1.0;
    return meanAbsoluteDifference(a, b);
}

std::string terrainFileNameForScene(const std::string &sceneName)
{
    std::string file = sceneName;
    if (file.find('/') == std::string::npos)
        file = "terrain/" + file;
    if (file.size() < 4 || file.compare(file.size() - 4, 4, ".trn") != 0)
        file += ".trn";
    return file;
}

bool runWorldReplay(const WorldReplayOptions &options, const TreeFile &files, WorldReplayReport &report)
{
    report.clear();
    ReplayConnection connection;
    std::string error;
    if (!connection.open(options.capturePath, &error))
    {
        report.failure = error;
        return false;
    }
    const ReplayConnection::StartScene &start = connection.getStartScene();
    report.sceneName = start.sceneName;
    report.playerId = start.objectId;
    report.startX = start.x;
    report.startY = start.y;
    report.startZ = start.z;
    report.messagesTotal = static_cast<int>(connection.getMessageCount());
    report.eyeHeight = options.eyeHeight;
    report.terrainFile = terrainFileNameForScene(start.sceneName);
    Log::write("WorldReplay: capture with %d server messages, scene '%s' (terrain %s), start (%.1f, %.1f, %.1f)", report.messagesTotal, start.sceneName.c_str(),
               report.terrainFile.c_str(), start.x, start.y, start.z);

    Game::Data gameData;
    gameData.config = options.config;
    Game::install(gameData);
    if (options.afterGameInstall)
        options.afterGameInstall();
    const bool sceneTransitionProbe = std::getenv("SWG_TEST_SCENE_TRANSITION") != nullptr;
    // Never select or depend on a user's profile: the probe has a synthetic
    // account and player ID, and does not connect to either server.
    const std::string savedUser = sceneTransitionProbe ? GameNetwork::getUserName() : std::string();
    if (sceneTransitionProbe)
        GameNetwork::setUserName("offline_scene_lifecycle");
    // The object store is deliberately never destroyed: the process ends right after the replay and tearing the world down object by object (containers delete
    // their contents, GroundSceneMessages deletes what it created) is not part of what is verified here.
    GroundSceneMessages &messages = *new GroundSceneMessages;
    // the scene loads snapshot/<scene>.ws itself (in GroundScene::init)
    GroundScene *scene = new GroundScene(report.terrainFile.c_str(), NetworkId(sceneTransitionProbe ? INT64_C(9876543212300) : start.objectId), start.templateName.c_str(), Vector(start.x, start.y, start.z), files,
                                         start.disableWorldSnapshot, static_cast<float>(start.timeSeconds));
    if (!scene->isValid())
    {
        report.failure = "the ground scene could not be set up (terrain or camera)";
        delete scene;
        return false;
    }
    scene->setMessageSink(&messages);
    Game::setScene(scene);
    if (sceneTransitionProbe)
    {
        const bool passed = checkSceneTransition(scene, messages, start, files, report.terrainFile);
        DebugHeapCheck::beginTeardown("scene transition: second scene");         // SWG_DEBUG_HEAP_CHECK only
        Game::setScene(nullptr);
        delete scene;
        DebugHeapCheck::endTeardown("scene transition: second scene");
        GameNetwork::setUserName(savedUser);
        report.ok = passed;
        if (!passed) report.failure = "real scene transition selftest failed";
        return passed;
    }
    // Opt-in replay-only integration probe: exercise the same setters that the
    // real options sliders use against an initialized GroundScene and its
    // cameras. This runs only under the dedicated regression test and restores
    // the original values before the replay proceeds.
    if (std::getenv("SWG_TEST_ACTIVE_CAMERA_OPTIONS"))
    {
        const float oldField = GroundScene::getFieldOfViewDegrees();
        const float oldFar = GroundScene::getFarPlane();
        const float oldSpaceFar = GroundScene::getFarPlaneSpace();
        const float oldShadowDistance = ShadowManager::getVolumetricShadowDistanceLevel();
        const bool oldSpace = Game::isSpace();
        // Use a value independent of either far plane to check that restoring
        // the cameras does not silently substitute a derived shadow setting.
        ShadowManager::setVolumetricShadowDistanceLevel(0.37f);
        const float probeShadowDistance = ShadowManager::getVolumetricShadowDistanceLevel();
        struct CameraValues { Camera *camera; float fov; float farPlane; };
        std::vector<CameraValues> oldCameras;
        for (int i = 0; i < scene->getNumberOfCameras(); ++i)
        {
            Camera *const camera = dynamic_cast<Camera *>(scene->getCamera(i));
            if (camera) oldCameras.push_back({camera, camera->getHorizontalFieldOfView(), camera->getFarPlane()});
        }
        Game::setSpace(false);
        GroundScene::setFieldOfViewDegrees(96.0f);
        GroundScene::setFarPlane(1536.0f);
        bool passed = true;
        int cameras = 0;
        for (int i = 0; i < scene->getNumberOfCameras(); ++i)
        {
            const Camera *const camera = dynamic_cast<const Camera *>(scene->getCamera(i));
            if (!camera) continue;
            ++cameras;
            passed = passed && std::fabs(camera->getHorizontalFieldOfView() - 96.0f * 0.017453292f) < 0.00001f;
            passed = passed && std::fabs(camera->getFarPlane() - 1536.0f) < 0.001f;
        }
        Game::setSpace(true);
        GroundScene::setFarPlaneSpace(4096.0f);
        for (int i = 0; i < scene->getNumberOfCameras(); ++i)
        {
            const Camera *const camera = dynamic_cast<const Camera *>(scene->getCamera(i));
            if (camera) passed = passed && std::fabs(camera->getFarPlane() - 4096.0f) < 0.001f;
        }
        passed = passed && cameras > 0;
        Game::setSpace(false);
        GroundScene::setFarPlane(oldFar);
        GroundScene::setFieldOfViewDegrees(oldField);
        Game::setSpace(true);
        GroundScene::setFarPlaneSpace(oldSpaceFar);
        Game::setSpace(oldSpace);
        // The setters affect every camera and the separately persisted shadow
        // option; restore the captured individual values, including overrides.
        for (const CameraValues &saved : oldCameras)
        {
            saved.camera->setHorizontalFieldOfView(saved.fov);
            saved.camera->setFarPlane(saved.farPlane);
            passed = passed && saved.camera->getHorizontalFieldOfView() == saved.fov;
            passed = passed && saved.camera->getFarPlane() == saved.farPlane;
        }
        ShadowManager::setVolumetricShadowDistanceLevel(probeShadowDistance);
        passed = passed && ShadowManager::getVolumetricShadowDistanceLevel() == probeShadowDistance;
        ShadowManager::setVolumetricShadowDistanceLevel(oldShadowDistance);
        passed = passed && ShadowManager::getVolumetricShadowDistanceLevel() == oldShadowDistance;
        Log::write("WorldReplay: active camera option selftest %s (%d cameras)", passed ? "PASS" : "FAIL", cameras);
        if (!passed)
        {
            report.failure = "active camera option selftest failed";
            return false;
        }
    }
    if (options.forcedTimeOfDay >= 0.0f)
    {
        TerrainWiring::forceTimeOfDay(options.forcedTimeOfDay);                       // the environment keeps that time of day: paused
        if (TerrainObject *const terrain = TerrainObject::getInstance())
            terrain->setPauseEnvironment(true);
    }
    const auto placeCamera = [&]() {
        if (options.hasCamera)
        {
            TerrainObject *const terrain = TerrainObject::getInstance();
            float height = 0.0f;
            const Vector ground(options.cameraX, 0.0f, options.cameraZ);
            if (terrain)
                (void)terrain->getHeightForceChunkCreation(ground, height);                    // the chunk under the camera is created at once
            scene->placeFreeCamera(Vector(options.cameraX, height + options.eyeHeight, options.cameraZ), options.cameraYawDegrees * 0.017453292f);
            Log::write("WorldReplay: camera placed at (%.1f, %.1f, %.1f) heading %.1f degrees", options.cameraX, height + options.eyeHeight, options.cameraZ, options.cameraYawDegrees);
        }
        else
            scene->placeFreeCameraAtPlayer(options.eyeHeight);
    };
    placeCamera();
    // GroundScene's intro camera spin (camera 5 circles the player while the scene loads and the chase camera is selected at its end) would take the free camera away
    // from the shots; the replay ends it at once unless asked for it (the spin itself is checked by the tests and by SWG_REPLAY_INTRO_SPIN=1 runs, where the free camera
    // is placed again when the scene is ready)
    const char *const introEnvironment = std::getenv("SWG_REPLAY_INTRO_SPIN");
    const bool introSpin = options.introSpin || (introEnvironment && introEnvironment[0] == '1');
    if (!introSpin)
        GroundScene::setLoadingScreenRender(false);
    const char *const overheadEnvironment = std::getenv("SWG_REPLAY_OVERHEAD_MAP");
    const bool overheadMap = options.overheadMap || (overheadEnvironment && overheadEnvironment[0] == '1');

    RunState state;
    state.connection = &connection;
    state.scene = scene;
    state.options = &options;
    state.report = &report;
    state.messagesPerFrame = options.messagesPerFrame;
    std::string base = options.screenshotPath;
    if (base.size() > 4 && base.compare(base.size() - 4, 4, ".png") == 0)
        base.resize(base.size() - 4);
    state.base1 = base;
    state.base2 = base + "_rotated";
    state.base3 = base + "_overview";
    state.base4 = base + "_follow";
    state.base5 = base + "_interior";
    state.baseAb[0] = base + "_ab_on";
    state.baseAb[1] = base + "_ab_on2";
    state.baseAb[2] = base + "_ab_off";
    s_state = &state;

    Game::Hooks hooks = { nullptr, &feedMessages, &afterDraw };
    hooks.uiUpdate = options.uiUpdate;
    Game::setHooks(hooks);

    // messages up to and including the CmdStartScene go in before the first frame (the original has them before the scene exists)
    for (size_t i = 0; i <= start.messageIndex; ++i)
    {
        const uint8_t *bytes = nullptr;
        size_t size = 0;
        if (!connection.next(bytes, size))
            break;
        scene->receiveMessage(bytes, size);
        ++report.messagesFed;
    }

    enum Stage { Loading, Settling, Shot1, Rotating, Shot2, Rising, Shot3, Done };
    Stage stage = Loading;
    int settle = 0;
    int extraSettle = 0;
    int frame = 0;
    // the game time of the last frame in which the asynchronous loader had a request in flight (the shots wait for quiet, see Settling)
    float loaderLastBusy = 0.0f;
    bool loaderSettling = false;
    int loaderSettleFrames = 0;
    // a --walk run goes on a fixed frame time from its first frame (WalkReplay.h): the state the walk starts from (the creatures' animation phase, the
    // chase camera) then no longer depends on how long the frames of the shots took
    // SWG_REPLAY_FIXED_STEP=1 (test harness) gives every world replay the same frame lock (WalkReplay::fixedStepRequested)
    // SWG_REPLAY_NO_PARTICLES=1 (test only, by hand): the particle emitters' draw calls are suppressed for the whole run (as --particle-ab's last frame does; an --*-ab
    // triplet turns them on again after its third frame)
    if (const char *const noParticles = std::getenv("SWG_REPLAY_NO_PARTICLES"))
        if (noParticles[0] == '1')
            ParticleManager::setSkipDrawForTesting(true);
    // under SWG_REPLAY_FIXED_STEP=1 the world snapshot makes the objects of a frame in network id order, not in the order of the nodes' addresses
    // (WorldSnapshot::setStableCreateOrderForTesting): that order decided which object drew which numbers of the shared random generator
    if (WalkReplay::fixedStepRequested())
        WorldSnapshot::setStableCreateOrderForTesting(true);
    const bool fixedStep = options.walk || WalkReplay::fixedStepRequested();
    const float maxFrameTimeBeforeWalkRun = fixedStep ? WalkReplay::beginFixedFrameTime() : 0.0f;
    for (; frame < options.maxFrames && stage != Done && !Game::isDone(); ++frame)
    {
        if (fixedStep)
            WalkReplay::waitForFixedFrame();
        if (stage == Shot1)
        {
            state.captureRequest = 1;
            ParticleManager::clearRecentEffects();
        }
        else if (stage == Shot2)
            state.captureRequest = 2;
        else if (stage == Shot3)
            state.captureRequest = 3;
        ShaderPrimitiveSorter::resetNumberOfAdds();
        Game::runGameLoopOnce(false, nullptr, 0, 0);
        ++report.framesRun;
        if (!AsynchronousLoader::isIdle())
            loaderLastBusy = Game::getElapsedTime();
        switch (stage)
        {
        case Loading:
            ++report.framesWhileLoading;
            if (connection.atEnd() && !scene->isLoading())
            {
                report.sceneReadySent = scene->isReadySent();
                report.serverSceneReady = scene->getServerSceneReady();
                report.loaderIdleAtReady = AsynchronousLoader::isIdle();                   // the ready test waited for it
                report.loaderRequestsAtReady = AsynchronousLoader::getNumberOfRequestsSubmitted();
                report.loaderCallbacksAtReady = AsynchronousLoader::getNumberOfCallbacksRun();
                report.loaderCancelledAtReady = AsynchronousLoader::getNumberOfRequestsCancelled();
                report.fileCachingDoneAtReady = CachedFileManager::donePreloading();
                if (introSpin)
                    placeCamera();                                           // the spin ended with the camera of the player's posture: back to the free camera
                if (overheadMap && scene->getOverheadMap() && !scene->getOverheadMap()->getRenderMap())
                    scene->getOverheadMap()->toggle();                       // the map is drawn over the world from now on
                stage = Settling;
                settle = options.settleFrames;
                // test harness: when the loading ends the terrain's reference changes from the player to the replay's free camera (GroundScene::
                // setTerrainReferences: the camera once the scene is no longer loading and the camera is not the chase camera).  The level of detail runs
                // again only when the camera moves or its last pass was incomplete.  With the original's worker thread the pass of the last loading frame
                // is complete, and the replay's camera does not move, so the terrain under a camera placed away from the player would keep the loading's detail.
                // The live client's chase camera keeps the player as the reference.  One forced pass (the flag purgeChunks sets) starts the refinement
                // around the camera.
                if (TerrainObject *const loadedTerrain = TerrainObject::getInstance())
                    if (ClientProceduralTerrainAppearance *const appearance = const_cast<ClientProceduralTerrainAppearance *>(terrainAppearance(*loadedTerrain)))
                        appearance->getLevelOfDetail().setForceUpdate(true);
            }
            break;
        case Settling:
            // the environment blends from its default block to the block of the terrain family over 5 seconds (GroundEnvironment::alter); the replay
            // does not run that long, so every settle frame advances the environment by 6 seconds (the first starts the blend, the second completes it)
            if (!loaderSettling)
                ClientTerrainCollaborators::getInstance().alterEnvironment(6.0f);
            if (--settle <= 0)
            {
                // the quad tree refines a few levels per frame: the flora needs the 16 m chunks (ClientChunk::findDynamicFlora), so the shots wait for them under the camera
                // (the original client simply keeps running; at most 600 extra frames)
                const TerrainObject *const settleTerrain = TerrainObject::getInstance();
                const BoxExtent *const extent = settleTerrain ? settleTerrain->getChunkExtent(scene->getFreeCamera()->getPosition_w()) : nullptr;
                if (extent && (extent->getMax().x - extent->getMin().x) > 16.0f && options.waitForFineTerrain && ++extraSettle < 600)
                    settle = 1;
                // the appearances asked for after the end of loading (the objects of later messages, a change of detail level) arrive through the asynchronous
                // loader, and a skeletal appearance fades in for a second once its first complete detail level is there (SkeletalAppearance2::handleFade)
                // the shots wait until the loader has been idle for 1.25 s of game time (the original client simply keeps running; at most 600 extra frames, the
                // environment is not advanced further meanwhile)
                else if (Game::getElapsedTime() - loaderLastBusy < 1.25f && ++loaderSettleFrames < 600)
                {
                    loaderSettling = true;
                    settle = 1;
                }
                else
                    stage = Shot1;
            }
            break;
        case Shot1:
            if (options.shadowAb || options.particleAb || options.bloomAb)
            {
                // the same camera, three consecutive frames: shadows as set, the same again (the noise of the frame to frame animation / particles), shadows off
                // (--bloom-ab: the bloom as the machine options set it, again, then off)
                const bool shadowsWere = ShadowManager::getEnabled();
                const bool bloomWas = Bloom::getEnabled();
                bool bloomActiveOn = false;
                // shadow-ab: the frame time of the nine A/B frames is capped at 1 ms (Clock::setMinFrameRate, the engine's own maxFrameTime clamp in
                // Clock::update), so the characters' idle animation between the captures does not scale with the wall-clock frame time.  On a loaded
                // machine the frames otherwise take long enough for the legs of the NPCs to move by many pixels between "_ab_on" and "_ab_off" (six frames apart),
                // which buries the few hundred pixels of the blob shadows at their feet.
                // The shadows themselves do not depend on the frame time; the previous cap is restored after the triplet.
                const float maxFrameTimeWas = Clock::getMaxFrameTime();
                if (options.shadowAb || options.bloomAb)
                    Clock::setMinFrameRate(1000.0f);
                for (int ab = 0; ab < 3 && !Game::isDone(); ++ab)
                {
                    if (ab == 2)
                    {
                        bloomActiveOn = Bloom::isActive();
                        if (options.bloomAb)
                            Bloom::setEnabled(false);   // the next Bloom::preSceneRender disables it: the two settle frames below run without it
                        else if (options.particleAb)
                            ParticleManager::setSkipDrawForTesting(true);
                        else
                            ShadowManager::setEnabled(false);
                    }
                    for (int settleFrame = 0; settleFrame < 2; ++settleFrame)
                    {
                        ShaderPrimitiveSorter::resetNumberOfAdds();
                        Game::runGameLoopOnce(false, nullptr, 0, 0);
                        ++report.framesRun;
                    }
                    state.captureRequest = 6 + ab;
                    state.abShotDone = 0;
                    ShaderPrimitiveSorter::resetNumberOfAdds();
                    Game::runGameLoopOnce(false, nullptr, 0, 0);
                    ++report.framesRun;
                    if (state.abShotDone == 6 + ab && state.walkShotOk)
                        report.abTaken = (ab == 2);
                }
                if (options.bloomAb)
                {
                    Log::write("WorldReplay: --bloom-ab: the bloom option %d, active in the two 'on' frames %d, in the 'off' frame %d (Bloom::isActive)", bloomWas ? 1 : 0,
                               bloomActiveOn ? 1 : 0, Bloom::isActive() ? 1 : 0);
                    Bloom::setEnabled(bloomWas);
                }
                ShadowManager::setEnabled(shadowsWere);
                ParticleManager::setSkipDrawForTesting(false);
                if (options.shadowAb || options.bloomAb)
                    Clock::setMinFrameRate(maxFrameTimeWas >= FLT_MAX ? 0.0f : 1.0f / maxFrameTimeWas);
            }
            stage = options.secondShot ? Rotating : Done;
            settle = 3;
            if (options.secondShot)
                scene->lookAround(options.rotateYawRadians, 0.0f);
            break;
        case Rotating:
            if (--settle <= 0)
            {
                // the objects that came into view asked for their detail levels: the shot waits for the loader too (see Settling)
                if (Game::getElapsedTime() - loaderLastBusy < 1.25f && ++loaderSettleFrames < 600)
                    settle = 1;
                else
                    stage = Shot2;
            }
            break;
        case Shot2:
            if (options.overviewShot)
            {
                // the overview: up above the player, the yaw back to the first shot's, looking down
                FreeCamera *camera = scene->getFreeCamera();
                Vector position = camera->getPosition_w();
                position.y += options.overviewHeight;
                camera->setPosition_w(position);
                scene->lookAround(-options.rotateYawRadians, options.overviewPitchRadians - camera->getPitch());
                settle = 4;
                stage = Rising;
            }
            else
                stage = Done;
            break;
        case Rising:
            if (--settle <= 0)
            {
                if (Game::getElapsedTime() - loaderLastBusy < 1.25f && ++loaderSettleFrames < 600)   // as Rotating
                    settle = 1;
                else
                    stage = Shot3;
            }
            break;
        case Shot3:
            stage = Done;
            break;
        case Done:
            break;
        }
    }
    // the walk phase -- the player walks with scripted key events (WalkReplay.h) while the stream is finished and the shots are done
    if (options.walk && stage == Done)
    {
        WalkReplay walk(*scene, report.walk);
        const int walkLimit = frame + 30000;   // a generous bound: the walk's phases end on game time (WalkReplay kMaxPhaseFrames)
        for (; frame < walkLimit && !walk.isDone() && !Game::isDone(); ++frame)
        {
            walk.beforeFrame();
            if (const int shot = walk.takeShotRequest())
                state.captureRequest = shot;
            state.walkShotDone = 0;
            ShaderPrimitiveSorter::resetNumberOfAdds();
            Game::runGameLoopOnce(false, nullptr, 0, 0);
            ++report.framesRun;
            if (state.walkShotDone)
                walk.shotWritten(state.walkShotDone, state.walkShotOk);
            walk.afterFrame();
        }
        if (!walk.isDone() && report.walk.failure.empty())
            report.walk.failure = "the walk did not finish within its frame budget";
        Log::write("WorldReplay: walk ended after %d frames: %s", frame, report.walk.failure.empty() ? "ok" : report.walk.failure.c_str());
    }
    if (fixedStep)
        WalkReplay::endFixedFrameTime(maxFrameTimeBeforeWalkRun);
    // the scripted input phase (no original counterpart)
    // The scripts (CuiInputScript, CuiTargetScript) count their steps in frames of the game.  While HighFrameRate emulates the original's
    // 30 frames a second (an automated run draws without a limit), the per-frame systems the steps wait for -- the UI clock (the HUD's hover pick, the radial menu's
    // hold, the effectors), the chase camera's smoothing, the network pump -- advance once per frame of the original's pacing, not once per drawn frame, so a step
    // of N drawn frames could be over before the camera had settled or the UI had updated once.  The
    // script is therefore asked once per frame of the original's pacing (HighFrameRate::originalFrameEnded after the drawn frame) and the drawn frames between run
    // the game alone: a step of N frames is N frames of the game, as on the v1.0 path, where every drawn frame is one (and nothing here changes).
    if (options.scriptedInput && stage == Done)
    {
        const bool paced = HighFrameRate::isActive();
        const int scriptLimit = 6000;
        const int frameLimit = frame + (paced ? scriptLimit * 200 : scriptLimit);   // paced: a bound on the drawn frames too (200 a frame of the original's pacing)
        int scriptFrame = 0;
        bool scriptDue = true;
        for (; scriptFrame < scriptLimit && frame < frameLimit && !Game::isDone(); ++frame)
        {
            if (scriptDue)
            {
                if (!options.scriptedInput(scriptFrame, *scene))
                    break;
                ++scriptFrame;
            }
            ShaderPrimitiveSorter::resetNumberOfAdds();
            Game::runGameLoopOnce(false, nullptr, 0, 0);
            ++report.framesRun;
            scriptDue = !paced || HighFrameRate::originalFrameEnded();
        }
        Log::write("WorldReplay: the scripted input ended after %d frames (%d script frames%s)", frame, scriptFrame,
                   paced ? ", one per frame of the original's 30 frames a second pacing" : "");
    }
    // the crowd of SWG_REPLAY_CROWD (see feedCrowd), then a few frames for the copies to settle (end of baselines, containment, the alter of the new objects)
    if (stage == Done)
    {
        const double crowdStart = RuntimeProbe::wallClockMilliseconds();
        const int crowdMessages = feedCrowd(connection, start, *scene);
        if (crowdMessages > 0)
        {
            const double fedMs = RuntimeProbe::wallClockMilliseconds() - crowdStart;
            for (int settleFrame = 0; settleFrame < 60 && !Game::isDone(); ++settleFrame, ++frame)
            {
                ShaderPrimitiveSorter::resetNumberOfAdds();
                Game::runGameLoopOnce(false, nullptr, 0, 0);
                ++report.framesRun;
            }
            Log::write("WorldReplay: the crowd: %d messages fed again in %.0f ms; %d objects in the world, %d in the object stream store", crowdMessages, fedMs,
                       World::getNumberOfObjectsInAllLists(), static_cast<int>(messages.realObjectCount()));
        }
    }
    // the stutter replay (SWG_W33_04_STUTTER=1, WorldReplayStutter.h): windows, chat, a crowd, new creature types and buildings, a ride; the long
    // frames of each phase are counted (no original counterpart: a test drive of the real per frame paths)
    if (stage == Done && WorldReplayStutter::isEnabled())
    {
        std::string stutterFailure;
        if (!WorldReplayStutter::run(*scene, connection, start.objectId, base, report.framesRun, stutterFailure))
            report.failure = "the stutter replay failed: " + stutterFailure;
    }
    // --hold-seconds, the scene keeps running for that much game time after the shots (no original counterpart: the original client simply keeps running).  The HUD
    // keeps updating meanwhile; the radar, for one, makes a new texture every 3 seconds (SwgCuiGroundRadar::update), so a hold of more than 3 seconds gives a
    // texture of the loaded terrain whatever the loading took.  At most 30000 frames.
    if (options.holdSeconds > 0.0f && stage == Done)
    {
        // SWG_REPLAY_FLY="<radius>,<speed>" (the soak): meanwhile the player and the free camera travel around a circle of <radius> m through the start
        // at <speed> m/s of game time, so the terrain makes and drops chunks, the flora follows and the world snapshot loads and unloads its objects as on a long ride
        // (no original counterpart: a test drive of the real per frame paths)
        float flyRadius = 0.0f, flySpeed = 0.0f;
        if (const char *const fly = std::getenv("SWG_REPLAY_FLY"))
        {
            if (std::sscanf(fly, "%f,%f", &flyRadius, &flySpeed) != 2 || flyRadius < 10.0f || flySpeed <= 0.0f)
                flyRadius = flySpeed = 0.0f;
        }
        Object *const flyPlayer = scene->getPlayer();
        const Vector flyCenter(start.x - flyRadius, start.y, start.z);
        float flyHeight = start.y;
        if (flyRadius > 0.0f)
            Log::write("WorldReplay: the player and the camera travel a circle of %.0f m at %.1f m/s during the hold", flyRadius, flySpeed);
        const float holdStart = Game::getElapsedTime();
        const int holdLimit = frame + 30000;
        int heldFrames = 0;
        for (; frame < holdLimit && Game::getElapsedTime() - holdStart < options.holdSeconds && !Game::isDone(); ++frame, ++heldFrames)
        {
            if (flyRadius > 0.0f)
            {
                const float angle = (Game::getElapsedTime() - holdStart) * flySpeed / flyRadius;
                Vector position(flyCenter.x + flyRadius * std::cos(angle), flyHeight, flyCenter.z + flyRadius * std::sin(angle));
                if (const TerrainObject *const flyTerrain = TerrainObject::getInstance())
                {
                    float height = 0.0f;
                    if (flyTerrain->getHeight(position, height))
                        flyHeight = position.y = height;
                }
                if (flyPlayer)
                    flyPlayer->setPosition_w(position);
                // heading along the circle: the derivative of the position (-sin, cos); the camera's yaw counts from +z towards +x
                scene->placeFreeCamera(Vector(position.x, position.y + options.eyeHeight, position.z), std::atan2(-std::sin(angle), std::cos(angle)));
            }
            ShaderPrimitiveSorter::resetNumberOfAdds();
            Game::runGameLoopOnce(false, nullptr, 0, 0);
            ++report.framesRun;
        }
        Log::write("WorldReplay: held the scene for %d frames (%.2f s of game time)", heldFrames, static_cast<double>(Game::getElapsedTime() - holdStart));
        // the default appearance census once more, with what the hold created (the terrain chunks of 8 m and their collidable flora)
        if (FreeCamera *const camera = scene ? scene->getFreeCamera() : nullptr)
            gatherDefaultAppearanceReport(camera->getPosition_w(), report);
    }
    // a planet change while the scene runs (no original counterpart: the probe only drives the real path)
    if (stage == Done && std::getenv("SWG_TEST_SCENE_CHANGE"))
    {
        if (!runSceneChangeProbe(state, scene, connection, start, options, base))
            report.failure = "the scene change probe failed: " + report.sceneChange.failure;
        // the long session soak (SWG_W31_05_SOAK=<cycles>, WorldReplaySoak.h): windows, chat and a scene change, over and over, with a census after each cycle
        const int soakCycles = WorldReplaySoak::getCycles();
        if (soakCycles > 0 && report.failure.empty() && scene)
        {
            WorldReplayOptions repeat = options;
            repeat.afterSceneChange = nullptr;             // the flow probe ran in the first change
            WorldReplaySoak::recordCycle(WorldReplaySoak::census("start", 0));
            for (int cycle = 1; cycle <= soakCycles && !Game::isDone(); ++cycle)
            {
                WorldReplaySoak::exerciseUi(*scene, cycle);
                report.sceneChange.clear();
                if (!runSceneChangeProbe(state, scene, connection, start, repeat, base))
                {
                    WorldReplaySoak::recordFailure("cycle " + std::to_string(cycle) + ": the scene change failed: " + report.sceneChange.failure);
                    report.failure = "the soak's scene change failed: " + report.sceneChange.failure;
                    break;
                }
                char label[32];
                std::snprintf(label, sizeof(label), "cycle%d", cycle);
                WorldReplaySoak::recordCycle(WorldReplaySoak::census(label, cycle));
            }
            Log::write("soak ended: %s", report.failure.empty() ? "ok" : report.failure.c_str());
        }
    }
    // the single player scene and the offline teleports of the Locations dialog (no original counterpart: the probe only drives the real path)
    if (stage == Done && std::getenv("SWG_TEST_OFFLINE_SCENE"))
    {
        if (!runOfflineSceneProbe(state, scene, options, base))
            report.failure = "the single player probe failed: " + report.offlineScene.failure;
    }
    s_state = nullptr;
    Game::setHooks(Game::Hooks{ nullptr, nullptr, nullptr });
    Log::write("WorldReplay: loop ended after %d frames (stage %d)", report.framesRun, static_cast<int>(stage));

    report.realObjects = static_cast<int>(messages.realObjectCount());
    if (stage != Done)
        report.failure = "the replay did not reach the screenshots within the frame budget";

    // ---- images ----
    Image image1, image2;
    TerrainObject *const terrain = TerrainObject::getInstance();
    unsigned char clear[3] = { 0, 0, 0 };
    if (terrain)
    {
        const swg::terrain::PackedRgb clearColor = terrain->getClearColor();
        clear[0] = clearColor.r;
        clear[1] = clearColor.g;
        clear[2] = clearColor.b;
    }
    report.clearR = clear[0];
    report.clearG = clear[1];
    report.clearB = clear[2];
    if (state.captured1 && readTga(state.base1 + ".tga", image1))
    {
        report.width = image1.width;
        report.height = image1.height;
        const Metrics m = measure(image1, clear);
        report.coverage1 = m.coverage;
        report.distinctColors1 = m.distinct;
        if (writePng(state.base1 + ".png", image1))
            report.shot1 = state.base1 + ".png";
    }
    Image image3;
    if (state.captured3 && readTga(state.base3 + ".tga", image3))
    {
        const Metrics m = measure(image3, clear);
        report.coverage3 = m.coverage;
        report.distinctColors3 = m.distinct;
        if (writePng(state.base3 + ".png", image3))
            report.shot3 = state.base3 + ".png";
        report.difference13 = meanAbsoluteDifference(image1, image3);
    }
    if (state.captured2 && readTga(state.base2 + ".tga", image2))
    {
        const Metrics m = measure(image2, clear);
        report.coverage2 = m.coverage;
        report.distinctColors2 = m.distinct;
        if (writePng(state.base2 + ".png", image2))
            report.shot2 = state.base2 + ".png";
        report.difference12 = meanAbsoluteDifference(image1, image2);
    }
    if (report.abTaken)
    {
        Image on, on2, off;
        if (readTga(state.baseAb[0] + ".tga", on) && readTga(state.baseAb[1] + ".tga", on2) && readTga(state.baseAb[2] + ".tga", off) && on.rgb.size() == off.rgb.size() &&
            on.rgb.size() == on2.rgb.size())
        {
            auto count = [](const Image &a, const Image &b, int &darker, int &lighter)
            {
                darker = lighter = 0;
                for (size_t i = 0; i + 2 < a.rgb.size(); i += 3)
                {
                    const int d = (static_cast<int>(b.rgb[i]) + b.rgb[i + 1] + b.rgb[i + 2]) - (static_cast<int>(a.rgb[i]) + a.rgb[i + 1] + a.rgb[i + 2]);
                    if (d < -12)
                        ++darker;
                    else if (d > 12)
                        ++lighter;
                }
            };
            count(on, on2, report.abNoiseDarker, report.abNoiseLighter);
            count(off, on, report.abDarker, report.abLighter);   // how much darker the frame with shadows is than the one without
            if (writePng(state.baseAb[0] + ".png", on))
                report.abOn = state.baseAb[0] + ".png";
            if (writePng(state.baseAb[1] + ".png", on2))
                report.abOn2 = state.baseAb[1] + ".png";
            if (writePng(state.baseAb[2] + ".png", off))
                report.abOff = state.baseAb[2] + ".png";
        }
        else
            report.abTaken = false;
    }
    if (options.walk)
    {
        Image follow, interior;
        if (report.walk.followShotTaken && readTga(state.base4 + ".tga", follow))
        {
            const Metrics m = measure(follow, clear);
            report.walk.followCoverage = m.coverage;
            report.walk.followColors = m.distinct;
            if (writePng(state.base4 + ".png", follow))
                report.walk.followShot = state.base4 + ".png";
        }
        if (report.walk.interiorShotTaken && readTga(state.base5 + ".tga", interior))
        {
            const Metrics m = measure(interior, clear);
            report.walk.interiorCoverage = m.coverage;
            report.walk.interiorColors = m.distinct;
            if (writePng(state.base5 + ".png", interior))
                report.walk.interiorShot = state.base5 + ".png";
        }
    }
    Log::write("WorldReplay: images processed");
    // the asynchronous loader and the TreeFile caches at the end of the replay
    report.loaderInstalled = AsynchronousLoader::isInstalled();
    report.loaderIdleAtEnd = AsynchronousLoader::isIdle();
    report.loaderExtensions = AsynchronousLoader::getNumberOfExtensions();
    {
        static const char *const kBound[] = { "mgn", "pal", "dds", "vsh", "psh", "eft", "sht" };
        for (size_t i = 0; i < sizeof(kBound) / sizeof(kBound[0]); ++i)
            if (AsynchronousLoader::isExtensionBound(kBound[i]))
                ++report.loaderExtensionsBound;
    }
    report.loaderFileRecordLists = AsynchronousLoader::getNumberOfFileRecordLists();
    report.loaderRequests = AsynchronousLoader::getNumberOfRequestsSubmitted();
    report.loaderCallbacks = AsynchronousLoader::getNumberOfCallbacksRun();
    report.loaderCancelled = AsynchronousLoader::getNumberOfRequestsCancelled();
    report.loaderFilesRead = AsynchronousLoader::getNumberOfFilesRead();
    report.searchCacheFiles = static_cast<int>(files.getNumberOfSearchCacheFiles());
    report.searchCacheBytes = static_cast<long long>(files.getSearchCacheBytes());
    for (int list = 0; list < PreloadedAssetManager::L_count; ++list)
        report.preloadedAssets += PreloadedAssetManager::getCount(static_cast<PreloadedAssetManager::List>(list));
    report.memoryBytesAllocated = MemoryManager::getCurrentNumberOfBytesAllocated();
    report.memoryMaximumBytesAllocated = MemoryManager::getMaximumNumberOfBytesAllocated();
    report.memoryAllocations = MemoryManager::getCurrentNumberOfAllocations();
    report.memoryLimitMegabytes = MemoryManager::getLimit();
    report.memoryCounting = MemoryManager::isCounting();
    report.garbageCollections = Game::getGarbageCollectionCount();
    report.preloadSeconds = Game::getLastPreloadSeconds();
    report.preloadMegabytes = Game::getLastPreloadMegabytes();
    report.unimplemented = CoreDiag::getUnimplemented();
    report.ok = report.failure.empty() && !report.shot1.empty() && (!options.secondShot || !report.shot2.empty()) && (!options.overviewShot || !report.shot3.empty());

    if (options.beforeTeardown)
        options.beforeTeardown();
    DebugHeapCheck::beginTeardown("world replay scene");                         // SWG_DEBUG_HEAP_CHECK only
    Game::setScene(nullptr);
    Log::write("WorldReplay: scene detached");
    delete scene;
    Log::write("WorldReplay: scene deleted");
    DebugHeapCheck::endTeardown("world replay scene");
    return report.ok;
}

bool writeWorldReplayReport(const std::string &path, const WorldReplayOptions &options, const WorldReplayReport &r)
{
    FILE *f = std::fopen(path.c_str(), "w");
    if (!f)
        return false;
    std::fprintf(f, "ok=%d\n", r.ok ? 1 : 0);
    std::fprintf(f, "failure=%s\n", r.failure.c_str());
    std::fprintf(f, "capture=%s\n", options.capturePath.c_str());
    std::fprintf(f, "sceneName=%s\n", r.sceneName.c_str());
    std::fprintf(f, "terrainFile=%s\n", r.terrainFile.c_str());
    std::fprintf(f, "playerId=%lld\n", r.playerId);
    std::fprintf(f, "start=%.4f %.4f %.4f\n", r.startX, r.startY, r.startZ);
    std::fprintf(f, "eyeHeight=%.4f\n", r.eyeHeight);
    std::fprintf(f, "camera=%.4f %.4f %.4f\n", r.cameraX, r.cameraY, r.cameraZ);
    std::fprintf(f, "cameraYaw=%.6f\n", r.cameraYaw);
    std::fprintf(f, "rotatedCamera=%.4f %.4f %.4f\n", r.rotatedCameraX, r.rotatedCameraY, r.rotatedCameraZ);
    std::fprintf(f, "rotatedCameraYaw=%.6f\n", r.rotatedCameraYaw);
    std::fprintf(f, "messagesTotal=%d\nmessagesFed=%d\n", r.messagesTotal, r.messagesFed);
    std::fprintf(f, "frames=%d\nframesWhileLoading=%d\n", r.framesRun, r.framesWhileLoading);
    std::fprintf(f, "realObjects=%d\nobjectsRendered=%d\nsorterObjectPrimitives=%d\n", r.realObjects, r.objectsRendered, r.sorterObjectPrimitives);
    std::fprintf(f, "farPlane=%.2f\nhorizontalFov=%.6f\nobjectsInViewCone=%d\nterrainLeavesInCone=%d\n", r.farPlane, r.horizontalFov, r.objectsInViewCone, r.terrainLeavesInCone);
    std::fprintf(f, "terrainLeaves=%d\nterrainChunksAlive=%d\nterrainChunksCreated=%d\nterrainChunksSubmitted=%d\nterrainTilesSubmitted=%d\nterrainNodes=%d\n", r.terrainLeaves,
                 r.terrainChunksAlive, r.terrainChunksCreated, r.terrainChunksSubmitted, r.terrainTilesSubmitted, r.terrainNodes);
    std::fprintf(f, "terrainGenerateSeconds=%.3f\nterrainCreateSeconds=%.3f\n", r.terrainGenerateSeconds, r.terrainCreateSeconds);
    std::fprintf(f, "terrainModificationLayers=%d\nsceneReadySent=%d\nserverSceneReady=%d\n", r.terrainModificationLayers, r.sceneReadySent ? 1 : 0, r.serverSceneReady ? 1 : 0);
    std::fprintf(f, "loaderInstalled=%d\nloaderExtensions=%d\nloaderExtensionsBound=%d\nloaderFileRecordLists=%d\n", r.loaderInstalled ? 1 : 0, r.loaderExtensions,
                 r.loaderExtensionsBound, r.loaderFileRecordLists);
    std::fprintf(f, "loaderIdleAtReady=%d\nloaderRequestsAtReady=%d\nloaderCallbacksAtReady=%d\nloaderCancelledAtReady=%d\nfileCachingDoneAtReady=%d\n", r.loaderIdleAtReady ? 1 : 0,
                 r.loaderRequestsAtReady, r.loaderCallbacksAtReady, r.loaderCancelledAtReady, r.fileCachingDoneAtReady ? 1 : 0);
    std::fprintf(f, "loaderIdleAtEnd=%d\nloaderRequests=%d\nloaderCallbacks=%d\nloaderCancelled=%d\nloaderFilesRead=%d\n", r.loaderIdleAtEnd ? 1 : 0, r.loaderRequests,
                 r.loaderCallbacks, r.loaderCancelled, r.loaderFilesRead);
    std::fprintf(f, "searchCacheFiles=%d\nsearchCacheBytes=%lld\npreloadedAssets=%d\n", r.searchCacheFiles, r.searchCacheBytes, r.preloadedAssets);
    std::fprintf(f, "memoryCounting=%d\nmemoryBytesAllocated=%lu\nmemoryMaximumBytesAllocated=%lu\nmemoryAllocations=%d\nmemoryLimitMegabytes=%d\ngarbageCollections=%d\n",
                 r.memoryCounting ? 1 : 0, r.memoryBytesAllocated, r.memoryMaximumBytesAllocated, r.memoryAllocations, r.memoryLimitMegabytes, r.garbageCollections);
    std::fprintf(f, "preloadSeconds=%.6f\npreloadMegabytes=%.6f\n", r.preloadSeconds, r.preloadMegabytes);
    std::fprintf(f, "size=%d %d\n", r.width, r.height);
    std::fprintf(f, "clear=%d %d %d\n", r.clearR, r.clearG, r.clearB);
    std::fprintf(f, "shot1=%s\nshot2=%s\n", r.shot1.c_str(), r.shot2.c_str());
    std::fprintf(f, "coverage1=%.5f\ncoverage2=%.5f\ndistinctColors1=%d\ndistinctColors2=%d\ndifference12=%.4f\n", r.coverage1, r.coverage2, r.distinctColors1, r.distinctColors2,
                 r.difference12);
    std::fprintf(f, "overviewCamera=%.4f %.4f %.4f\noverviewYaw=%.6f\noverviewPitch=%.6f\n", r.overviewX, r.overviewY, r.overviewZ, r.overviewYaw, r.overviewPitch);
    std::fprintf(f, "objectsInOverviewFrustum=%d\nobjectsInsideOverviewFrustum=%d\nobjectsRenderedOverview=%d\nsorterObjectPrimitivesOverview=%d\n", r.objectsInOverviewFrustum,
                 r.objectsInsideOverviewFrustum, r.objectsRenderedOverview, r.sorterObjectPrimitivesOverview);
    std::fprintf(f, "terrainChunksSubmittedOverview=%d\nterrainTilesSubmittedOverview=%d\n", r.terrainChunksSubmittedOverview, r.terrainTilesSubmittedOverview);
    std::fprintf(f, "shot3=%s\ncoverage3=%.5f\ndistinctColors3=%d\ndifference13=%.4f\n", r.shot3.c_str(), r.coverage3, r.distinctColors3, r.difference13);
    std::fprintf(f, "unimplementedCount=%d\n", static_cast<int>(r.unimplemented.size()));
    for (size_t i = 0; i < r.unimplemented.size(); ++i)
        std::fprintf(f, "unimplemented[%d]=%s\n", static_cast<int>(i), r.unimplemented[i].c_str());
    if (r.walk.ran)
    {
        const WalkReport &w = r.walk;
        std::fprintf(f, "walkRan=1\nwalkFailure=%s\nwalkForwardCommand=%s\nwalkForwardKey=%d\nwalkKeyboard=%d\n", w.failure.c_str(), w.forwardCommand.c_str(), w.forwardKey, w.keyboard);
        std::fprintf(f, "walkGroundFrames=%d\nwalkGroundSeconds=%.4f\nwalkGroundDistance=%.4f\nwalkGroundSpeed=%.4f\nwalkGroundMaxHeightError=%.5f\n", w.groundFrames, w.groundSeconds,
                     w.groundDistance, w.groundSpeed, w.groundMaxHeightError);
        std::fprintf(f, "walkGroundSamples=%d\nwalkGroundSamplesOnTerrain=%d\nwalkGroundSamplesOnFloor=%d\nwalkGroundMaxFloorRise=%.4f\nwalkGroundMaxFloorMismatch=%.5f\nwalkGroundStart=%.3f %.3f\nwalkGroundEnd=%.3f %.3f\nwalkGroundHeading=%.5f\nwalkChaseCameraDistance=%.4f\nwalkMouse=%.1f %.1f\nwalkMouseExpected=%.5f %.5f\nwalkMouseChange=%.5f %.5f\n",
                     w.groundSamples, w.groundSamplesOnTerrain, w.groundSamplesOnFloor, w.groundMaxFloorRise, w.groundMaxFloorMismatch, w.groundStartX, w.groundStartZ, w.groundEndX, w.groundEndZ, w.groundHeading, w.chaseCameraDistance, w.mouseDx, w.mouseDy, w.mouseExpectedYaw, w.mouseExpectedPitch, w.mouseYawChange, w.mousePitchChange);
        std::fprintf(f, "walkObstacleFound=%d\nwalkObstaclesTried=%d\nwalkObstacleTemplate=%s\nwalkObstacleCenter=%.3f %.3f\nwalkObstacleRadius=%.3f\nwalkObstacleStartDistance=%.3f\n",
                     w.obstacleFound ? 1 : 0, w.obstaclesTried, w.obstacleTemplate.c_str(), w.obstacleX, w.obstacleZ, w.obstacleRadius, w.obstacleStartDistance);
        std::fprintf(f, "walkFixedFrameTime=%.9g\nwalkObstacleParts=%d\nwalkCandidatesWithFloor=%d\n", w.fixedFrameTime, w.obstacleParts, w.candidatesWithFloor);
        std::fprintf(f, "walkBlockedTravel=%.4f\nwalkBlockedClosest=%.4f\nwalkBlockedMinClearance=%.4f\nwalkBlockedFramesTouching=%d\nwalkFreeTravel=%.4f\nwalkFreeClosest=%.4f\nwalkFreeMinClearance=%.4f\n", w.blockedTravel,
                     w.blockedClosest, w.blockedMinClearance, w.blockedFramesTouching, w.freeTravel, w.freeClosest, w.freeMinClearance);
        std::fprintf(f, "walkCellsTotal=%d\nwalkCellsWithLights=%d\nwalkCellLights=%d\nwalkCellLightsExpected=%d\nwalkCellLightsAmbient=%d\nwalkCellLightsParallel=%d\nwalkCellLightsPoint=%d\n", w.cellsTotal,
                     w.cellsWithLights, w.cellLightObjects, w.cellLightsExpected, w.cellLightAmbient, w.cellLightParallel, w.cellLightPoint);
        std::fprintf(f, "walkFollowShot=%s\nwalkFollowCoverage=%.5f\nwalkFollowColors=%d\nwalkInteriorShot=%s\nwalkInteriorCoverage=%.5f\nwalkInteriorColors=%d\n", w.followShot.c_str(),
                     w.followCoverage, w.followColors, w.interiorShot.c_str(), w.interiorCoverage, w.interiorColors);
        std::fprintf(f, "walkInteriorCell=%s\nwalkInteriorWalkFrames=%d\nwalkInteriorFramesInCell=%d\nwalkInteriorFramesAttached=%d\nwalkInteriorMaxFloorMismatch=%.5f\nwalkInteriorTravel=%.4f\nwalkInteriorLeftToWorld=%d\n",
                     w.interiorCellName.c_str(), w.interiorWalkFrames, w.interiorFramesInCell, w.interiorFramesAttached, w.interiorMaxFloorMismatch, w.interiorTravel, w.interiorLeftToWorld ? 1 : 0);
    }
    std::fprintf(f, "skinnedPrimitiveDraws=%d\n", r.skinnedPrimitiveDraws);
    std::fprintf(f, "abTaken=%d\nabNoiseDarker=%d\nabNoiseLighter=%d\nabDarker=%d\nabLighter=%d\nabOn=%s\nabOn2=%s\nabOff=%s\n", r.abTaken ? 1 : 0, r.abNoiseDarker, r.abNoiseLighter, r.abDarker, r.abLighter, r.abOn.c_str(), r.abOn2.c_str(), r.abOff.c_str());
    std::fprintf(f, "blobObjects=%d\nblobPrimitivesSubmitted=%d\nblobVerticesSubmitted=%d\nblobPrimitivesDrawn=%d\n", r.blobObjects, r.blobPrimitivesSubmitted, r.blobVerticesSubmitted, r.blobPrimitivesDrawn);
    std::fprintf(f, "shadowVolumesSubmitted=%d\nshadowVolumesAnimating=%d\nshadowScreenAlphaDrawn=%d\n", r.shadowVolumesSubmitted, r.shadowVolumesAnimating, r.shadowScreenAlphaDrawn);
    std::fprintf(f, "particleEffectAppearances=%d\nparticleEffectsRendered=%d\nparticleEmitterPrimitivesSubmitted=%d\nparticleEmitterPrimitivesDrawn=%d\nparticlesDrawn=%d\n", r.particleEffectAppearances,
                 r.particleEffectsRendered, r.particleEmitterPrimitivesSubmitted, r.particleEmitterPrimitivesDrawn, r.particlesDrawn);
    for (size_t i = 0; i < r.particleEffects.size(); ++i)
        std::fprintf(f, "particleEffect[%d]=%s\n", static_cast<int>(i), r.particleEffects[i].c_str());
    std::fprintf(f, "localizationInstalled=%d\n", r.localizationInstalled ? 1 : 0);
    std::fprintf(f, "clientRegionPlanet=%s\n", r.clientRegionPlanet.c_str());
    std::fprintf(f, "clientRegionCount=%d\n", r.clientRegionCount);
    std::fprintf(f, "regionAtPlayer=%s\n", r.regionAtPlayer.c_str());
    std::fprintf(f, "regionAtPlayerText=%s\n", r.regionAtPlayerText.c_str());
    std::fprintf(f, "moodCount=%d\n", r.moodCount);
    std::fprintf(f, "planetMapLocations=%d\n", r.planetMapLocations);
    std::fprintf(f, "attributeListsCached=%d\n", r.attributeListsCached);
    std::fprintf(f, "playbackScriptUpdates=%lu\ncommunityManagerInstalled=%d\nmatchMakingManagerInstalled=%d\nawayFromKeyBoardManagerInstalled=%d\n", r.playbackScriptUpdates,
                 r.communityManagerInstalled ? 1 : 0, r.matchMakingManagerInstalled ? 1 : 0, r.awayFromKeyBoardManagerInstalled ? 1 : 0);
    std::fprintf(f, "playerSlottedContainer=%d\nplayerContainerContents=%d\nplayerSlottedItems=%d\nplayerInventory=%s\nplayerDatapad=%s\n", r.playerSlottedContainer ? 1 : 0,
                 r.playerContainerContents, r.playerSlottedItems, r.playerInventory.c_str(), r.playerDatapad.c_str());
    std::fprintf(f, "snapshotNodes=%d\nsnapshotLoadedNodes=%d\nsnapshotObjectsCreated=%d\nsnapshotObjectsRefused=%d\nsnapshotBuildings=%d\nsnapshotCells=%d\n",
                 r.snapshotNodes, r.snapshotLoadedNodes, r.snapshotObjectsCreated, r.snapshotObjectsRefused, r.snapshotBuildings, r.snapshotCells);
    std::fprintf(f, "textureRendererTemplates=%d\n", r.textureRendererTemplates);
    std::fprintf(f, "timeOfDay=%02d:%02d fraction=%.5f\nfogEnabled=%d\nfogDensity=%.6f\nbelowWater=%d\n", r.timeHour, r.timeMinute, r.timeOfDayFraction, r.fogEnabled ? 1 : 0, r.fogDensity,
                 r.belowWater ? 1 : 0);
    std::fprintf(f, "floraManagers=%d\nwaterManagers=%d\nwaterObjects=%d\n", r.floraManagers, r.waterManagers, r.waterObjects);
    std::fprintf(f, "dynamicFloraNodes=%d\ndynamicFloraQueued=%d\ndynamicFloraPrimitives=%d\nstaticFloraNodes=%d\nstaticFloraFloraNodes=%d\nskyObjects=%d\n", r.dynamicFloraNodes,
                 r.dynamicFloraQueued, r.dynamicFloraPrimitives, r.staticFloraNodes, r.staticFloraFloraNodes, r.skyObjects);
    for (size_t i = 0; i < r.appearanceClassesInCone.size(); ++i)
        std::fprintf(f, "appearanceClassInCone[%d]=%s\n", static_cast<int>(i), r.appearanceClassesInCone[i].c_str());
    std::fprintf(f, "defaultAppearanceObjects=%d\ndefaultAppearanceRequests=%d\n", r.defaultAppearanceObjects, r.defaultAppearanceRequests);
    std::fprintf(f, "collidableFloraObjects=%d\ncollidableFloraCached=%d\ncollidableFloraDefault=%d\ncollidableFloraCalls=%s\n", r.collidableFloraObjects,
                 r.collidableFloraCached, r.collidableFloraDefault, r.collidableFloraCalls.c_str());
    for (size_t i = 0; i < r.defaultAppearanceTemplates.size(); ++i)
        std::fprintf(f, "defaultAppearanceTemplate[%d]=%s\n", static_cast<int>(i), r.defaultAppearanceTemplates[i].c_str());
    for (size_t i = 0; i < r.defaultAppearanceFallbacks.size(); ++i)
        std::fprintf(f, "defaultAppearanceFallback[%d]=%s\n", static_cast<int>(i), r.defaultAppearanceFallbacks[i].c_str());
    if (r.sceneChange.ran)
    {
        const SceneChangeReport &s = r.sceneChange;
        std::fprintf(f, "sceneChangeRan=1\nsceneChangeOk=%d\nsceneChangeFailure=%s\nsceneChangeAnnouncements=%d\n", s.ok ? 1 : 0, s.failure.c_str(), s.sceneChangedAnnouncements);
        std::fprintf(f, "sceneChangeWorldObjects=%d %d\nsceneChangeFootprints=%d %d\nsceneChangeOldObjects=%d %d\n", s.worldObjectsBefore, s.worldObjectsAfter, s.footprintsBefore,
                     s.footprintsAfter, s.oldObjectsAlive, s.oldObjectsWatched);
        std::fprintf(f, "sceneChangeOldPlayerGone=%d\nsceneChangeOldTerrainGone=%d\nsceneChangeOldSceneGone=%d\n", s.oldPlayerGone ? 1 : 0, s.oldTerrainGone ? 1 : 0, s.oldSceneGone ? 1 : 0);
        std::fprintf(f, "sceneChangeNewTerrain=%d\nsceneChangeNewPlayer=%d\nsceneChangeNewPlayerInWorld=%d\nsceneChangeNewSceneReady=%d\nsceneChangeNewSceneIsGameScene=%d\n", s.newTerrain ? 1 : 0,
                     s.newPlayer ? 1 : 0, s.newPlayerInWorld ? 1 : 0, s.newSceneReady ? 1 : 0, s.newSceneIsGameScene ? 1 : 0);
        std::fprintf(f, "sceneChangeWorldInstalled=%d\nsceneChangeMusicInstalled=%d\nsceneChangeRouterGateOpen=%d\n", s.worldInstalled ? 1 : 0, s.musicInstalled ? 1 : 0, s.routerGateOpen ? 1 : 0);
        std::fprintf(f, "sceneChangeLoadingPageUp=%d\nsceneChangeLoadingPageDown=%d\n", s.loadingPageUp ? 1 : 0, s.loadingPageDown ? 1 : 0);
        std::fprintf(f, "flowsRan=%d\nflowsOk=%d\n", s.flowsRan ? 1 : 0, s.flowsOk ? 1 : 0);
        for (size_t i = 0; i < s.flowLines.size(); ++i)
            std::fprintf(f, "flow[%d]=%s\n", static_cast<int>(i), s.flowLines[i].c_str());
        if (WorldReplaySoak::getCycles() > 0)
        {
            std::vector<std::string> soak;
            WorldReplaySoak::appendReport(soak);
            for (size_t i = 0; i < soak.size(); ++i)
                std::fprintf(f, "%s\n", soak[i].c_str());
        }
        std::fprintf(f, "sceneChangeFrames=%d\nsceneChangeMessagesFed=%d\nsceneChangeTerrainChunks=%d\nsceneChangeObjectsRendered=%d\n", s.framesToReady, s.messagesFed, s.terrainChunksAfter,
                     s.objectsRenderedAfter);
        std::fprintf(f, "sceneChangePlayer=%.3f %.3f %.3f\nsceneChangeShot=%s\nsceneChangeCoverage=%.5f\nsceneChangeColors=%d\n", s.playerX, s.playerY, s.playerZ, s.shot.c_str(), s.coverage,
                     s.distinctColors);
        std::fprintf(f, "sceneChangeStallMs=%.1f\nsceneChangeLeaveMs=%.1f\nsceneChangeTeardownMs=%.1f\nsceneChangeResetWorldMs=%.1f\nsceneChangeConstructMs=%.1f\n", s.changeMs, s.leaveMs,
                     s.teardownMs, s.resetWorldMs, s.constructMs);
        std::fprintf(f, "sceneChangeTeardownWorldMs=%.1f\nsceneChangeTeardownTerrainMs=%.1f\nsceneChangeTeardownSceneChangedMs=%.1f\nsceneChangeTeardownChunks=%d\nsceneChangeTeardownObjects=%d\n",
                     s.teardownWorldMs, s.teardownTerrainMs, s.teardownSceneChangedMs, s.teardownChunks, s.teardownObjects);
    }
    if (r.offlineScene.ran)
    {
        const OfflineSceneReport &o = r.offlineScene;
        std::fprintf(f, "offlineRan=1\nofflineOk=%d\nofflineFailure=%s\nofflineSinglePlayer=%d\n", o.ok ? 1 : 0, o.failure.c_str(), o.singlePlayer ? 1 : 0);
        std::fprintf(f, "offlineStarted=%d\nofflineIsGameScene=%d\nofflineOldSceneGone=%d\nofflineOldPlayerGone=%d\n", o.started ? 1 : 0, o.isGameScene ? 1 : 0, o.oldSceneGone ? 1 : 0,
                     o.oldPlayerGone ? 1 : 0);
        std::fprintf(f, "offlineServerSceneReadyAtStart=%d\nofflineLoadingAtStart=%d\nofflineSceneReady=%d\nofflineFramesToReady=%d\n", o.serverSceneReadyAtStart ? 1 : 0,
                     o.loadingAtStart ? 1 : 0, o.sceneReady ? 1 : 0, o.framesToReady);
        std::fprintf(f, "offlinePlayerName=%s\nofflinePlayerDebugName=%s\nofflineExpectedName=%s\nofflinePlayerTemplate=%s\nofflineExpectedTemplate=%s\n", o.playerName.c_str(),
                     o.playerDebugName.c_str(), o.expectedName.c_str(), o.playerTemplate.c_str(), o.expectedTemplate.c_str());
        std::fprintf(f, "offlinePlayer=%.4f %.4f %.4f\nofflineExpected=%.4f %.4f %.4f\n", o.playerX, o.playerY, o.playerZ, o.expectedX, o.expectedY, o.expectedZ);
        std::fprintf(f, "offlinePlayerInWorld=%d\nofflinePlayerAuthoritative=%d\nofflineCollisionPlayer=%d\nofflinePlayerController=%d\nofflineTerrainChunks=%d\n", o.playerInWorld ? 1 : 0,
                     o.playerAuthoritative ? 1 : 0, o.collisionPlayer ? 1 : 0, o.playerControllerIsPlayer ? 1 : 0, o.terrainChunks);
        std::fprintf(f, "offlineShot=%s\nofflineCoverage=%.5f\nofflineColors=%d\n", o.shot.c_str(), o.coverage, o.distinctColors);
        std::fprintf(f, "offlineLocal=%d %d %d %d\nofflineLocalTarget=%.4f %.4f\nofflineLocalEnd=%.4f %.4f\n", o.localRan ? 1 : 0, o.localResult ? 1 : 0, o.localSceneKept ? 1 : 0,
                     o.localTransformSent ? 1 : 0, o.localTargetX, o.localTargetZ, o.localEndX, o.localEndZ);
        std::fprintf(f, "offlineMissing=%d %d %d %d\n", o.missingRan ? 1 : 0, o.missingResult ? 1 : 0, o.missingReported ? 1 : 0, o.missingSceneKept ? 1 : 0);
        std::fprintf(f, "offlineOther=%d %d %d %d %d %d %d %d\nofflineOtherTerrain=%s\nofflineOtherFrom=%s\nofflineOtherPlayerTemplate=%s\n", o.otherRan ? 1 : 0, o.otherResult ? 1 : 0,
                     o.otherSceneReplaced ? 1 : 0, o.otherOldPlayerGone ? 1 : 0, o.otherNewPlayer ? 1 : 0, o.otherSceneReady ? 1 : 0, o.otherTransformSent ? 1 : 0,
                     o.otherCameraPathLoaded ? 1 : 0, o.otherTerrain.c_str(), o.otherCurrentTerrain.c_str(), o.otherPlayerTemplate.c_str());
        std::fprintf(f, "offlineOtherTarget=%.4f %.4f\nofflineOtherEnd=%.4f %.4f\nofflineOtherFrames=%d\nofflineOtherTerrainChunks=%d\n", o.otherTargetX, o.otherTargetZ, o.otherEndX,
                     o.otherEndZ, o.otherFramesToReady, o.otherTerrainChunks);
        std::fprintf(f, "offlineOtherShot=%s\nofflineOtherCoverage=%.5f\nofflineOtherColors=%d\n", o.otherShot.c_str(), o.otherCoverage, o.otherColors);
    }
    // the stutter replay (SWG_W33_04_STUTTER, WorldReplayStutter.h)
    if (WorldReplayStutter::isEnabled())
    {
        std::vector<std::string> stutter;
        WorldReplayStutter::appendReport(stutter);
        for (size_t i = 0; i < stutter.size(); ++i)
            std::fprintf(f, "%s\n", stutter[i].c_str());
    }
    std::fclose(f);
    return true;
}
