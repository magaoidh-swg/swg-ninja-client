// see WorldReplayStutter.h
#include "WorldReplayStutter.h"

#include "AsynchronousLoader.h"
#include "CuiMediatorFactory.h"
#include "Emitter.h"
#include "FrameStutter.h"
#include "Game.h"
#include "GameMessageEnvelope.h"
#include "GameMessages.h"
#include "GameNetworkMessage.h"
#include "GroundScene.h"
#include "GroundSceneMessages.h"
#include "Log.h"
#include "Object.h"
#include "ObjectTemplateList.h"
#include "ReplayConnection.h"
#include "RuntimeProbe.h"
#include "TerrainObject.h"
#include "TerrainWiring.h"
#include "Vector.h"
#include "World.h"
#include "WorldReplay.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>

namespace
{
    const char *const kDefaultWindows = "WS_DataStorage,WS_Skills2,WS_PlanetMap,WS_CommandBrowser,WS_QuestJournal,WS_PersistentMessageBrowser,WS_Holocron,"
                                        "WS_Opt,WS_ChatRooms,WS_ExpMonitorBox,WS_NetStatus,WS_ControlsMenu";

    struct PhaseResult
    {
        std::string name;
        FrameStutter::Totals totals;
    };

    struct WindowResult
    {
        std::string name;
        double firstMs = 0.0;
        double againMs = 0.0;
        double firstCpuMs = 0.0;
        double againCpuMs = 0.0;
    };

    std::vector<PhaseResult> s_phases;
    std::vector<WindowResult> s_windows;
    std::vector<std::string> s_notes;
    std::string s_failure;
    int s_framesRun = 0;
    int s_newTypesCreated = 0;
    int s_newBuildingsCreated = 0;
    int s_crowdMessages = 0;
    double s_probeSampleMs[2] = { 0.0, 0.0 };
    std::string s_probeParts;
    int s_worldObjectsAtEnd = 0;
    int s_streamObjectsAtEnd = 0;
    std::string s_shotBase;
    std::string s_shotPng;
    bool s_shotWritten = false;

    void stutterAfterDraw()
    {
        Graphics::setScreenShotFormat(GSSF_tga);
        s_shotWritten = Graphics::screenShot(s_shotBase.c_str());
    }

    double environmentNumber(const char *name, double fallback)
    {
        const char *const value = std::getenv(name);
        return value && *value ? std::atof(value) : fallback;
    }

    // one frame of the game, as the replay runs them; the longest frame of the frames run (FrameStutter: the frame that ended at the next one's start) and
    // the most CPU time of the main thread in one of them
    double s_lastLongestCpuMs = 0.0;
    double runFrames(int count)
    {
        double longest = 0.0;
        double longestCpu = 0.0;
        for (int i = 0; i < count && !Game::isDone(); ++i)
        {
            ShaderPrimitiveSorter::resetNumberOfAdds();
            Game::runGameLoopOnce(false, nullptr, 0, 0);
            ++s_framesRun;
            longest = std::max(longest, FrameStutter::getLastFrameMs());
            longestCpu = std::max(longestCpu, FrameStutter::getLastFrameCpuMs());
        }
        s_lastLongestCpuMs = longestCpu;
        return longest;
    }

    void runGameSeconds(float seconds, int frameLimit)
    {
        const float start = Game::getElapsedTime();
        for (int frame = 0; frame < frameLimit && !Game::isDone() && Game::getElapsedTime() - start < seconds; ++frame)
            runFrames(1);
    }

    // the frames until the asynchronous loader was idle for 1.25 s of game time (at most 600), as the replay's shots wait (WorldReplay.cpp, Settling)
    void runUntilLoaderQuiet()
    {
        float lastBusy = Game::getElapsedTime();
        for (int frame = 0; frame < 600 && !Game::isDone(); ++frame)
        {
            runFrames(1);
            if (!AsynchronousLoader::isIdle())
                lastBusy = Game::getElapsedTime();
            else if (Game::getElapsedTime() - lastBusy >= 1.25f)
                break;
        }
    }

    void beginPhase(const char *name)
    {
        FrameStutter::resetTotals();
        Log::write("phase %s begins (frame %lld, game time %.2f s)", name, FrameStutter::getFrameIndex(), static_cast<double>(Game::getElapsedTime()));
    }

    void endPhase(const char *name)
    {
        runFrames(1);                                                     // the phase's last frame ends at the start of this one
        PhaseResult result;
        result.name = name;
        result.totals = FrameStutter::getPlayTotals();
        const FrameStutter::Totals &t = result.totals;
        Log::write("phase %s: %lld frames, over 50 ms %lld, over 100 ms %lld, over 250 ms %lld, worst %.1f ms (frame %lld), mean %.2f ms; the main thread's CPU: over "
                   "50 ms %lld, over 100 ms %lld, over 250 ms %lld, worst %.1f ms (frame %lld), mean %.2f ms", name, t.frames, t.over50, t.over100, t.over250, t.worstMs,
                   t.worstFrame, t.frames > 0 ? t.totalMs / static_cast<double>(t.frames) : 0.0, t.cpuOver50, t.cpuOver100, t.cpuOver250, t.cpuWorstMs, t.cpuWorstFrame,
                   t.frames > 0 ? t.cpuTotalMs / static_cast<double>(t.frames) : 0.0);
        if (!t.worstLine.empty())
            Log::write("phase %s worst: %s", name, t.worstLine.c_str());
        if (!t.cpuWorstLine.empty())
            Log::write("phase %s worst CPU: %s", name, t.cpuWorstLine.c_str());
        s_phases.push_back(result);
    }

    std::vector<std::string> splitList(const std::string &list)
    {
        std::vector<std::string> names;
        size_t begin = 0;
        while (begin <= list.size())
        {
            const size_t end = list.find(',', begin);
            const std::string name = list.substr(begin, end == std::string::npos ? std::string::npos : end - begin);
            if (!name.empty())
                names.push_back(name);
            if (end == std::string::npos)
                break;
            begin = end + 1;
        }
        return names;
    }

    std::u16string narrowToUtf16(const std::string &text)
    {
        std::u16string out;
        for (const char c : text)
            out.push_back(static_cast<char16_t>(static_cast<unsigned char>(c)));
        return out;
    }

    // ---- the phases ---------------------------------------------------------------------------------------------------------------------------------------------

    double openAndClose(const std::string &name, double &cpuMs)
    {
        CuiMediatorFactory::activate(name.c_str(), nullptr, true);
        const double open = runFrames(8);
        const double openCpu = s_lastLongestCpuMs;
        CuiMediatorFactory::deactivate(name.c_str(), false);
        const double close = runFrames(4);
        cpuMs = std::max(openCpu, s_lastLongestCpuMs);
        return std::max(open, close);
    }

    void windowsPhase()
    {
        if (!CuiMediatorFactory::isInstalled())
        {
            s_notes.push_back("windows: the UI is not installed (run with --cui)");
            return;
        }
        const char *const value = std::getenv("SWG_W33_04_WINDOWS");
        const std::vector<std::string> names = splitList(value && *value ? value : kDefaultWindows);
        beginPhase("windows");
        for (size_t i = 0; i < names.size() && !Game::isDone(); ++i)
        {
            if (!CuiMediatorFactory::isValidName(names[i].c_str()))
            {
                s_notes.push_back("windows: " + names[i] + " is not a mediator name");
                continue;
            }
            WindowResult window;
            window.name = names[i];
            window.firstMs = openAndClose(names[i], window.firstCpuMs);
            s_windows.push_back(window);
        }
        endPhase("windows");
        beginPhase("windowsAgain");
        for (size_t i = 0; i < s_windows.size() && !Game::isDone(); ++i)
            s_windows[i].againMs = openAndClose(s_windows[i].name, s_windows[i].againCpuMs);
        endPhase("windowsAgain");
        for (size_t i = 0; i < s_windows.size(); ++i)
            Log::write("window %s: longest frame %.1f ms (cpu %.1f) the first time, %.1f ms (cpu %.1f) the second time", s_windows[i].name.c_str(),
                       s_windows[i].firstMs, s_windows[i].firstCpuMs, s_windows[i].againMs, s_windows[i].againCpuMs);
    }

    void chatPhase()
    {
        const int count = static_cast<int>(environmentNumber("SWG_W33_04_CHAT", 60.0));
        beginPhase("chat");
        MessageDispatch::Emitter emitter;
        ChatAvatarId from;
        from.galaxy = "stutter";
        from.name = "w33stutter";
        for (int i = 0; i < count && !Game::isDone(); ++i)
        {
            char text[128];
            std::snprintf(text, sizeof(text), "stutter replay system message %d", i);
            const ChatSystemMessage system(0, narrowToUtf16(text), std::u16string());
            emitter.emitMessage(GameMessageEnvelope(system));
            std::snprintf(text, sizeof(text), "stutter replay tell %d", i);
            const ChatInstantMessageToClient tell(from, narrowToUtf16(text), std::u16string());
            emitter.emitMessage(GameMessageEnvelope(tell));
            if ((i % 10) == 9)
                runFrames(1);
        }
        runFrames(20);
        endPhase("chat");
    }

    // the capture's object stream once more with every object id moved (WorldReplay.cpp feedCrowd does the same for SWG_REPLAY_CROWD), fed `perFrame` a frame
    void crowdPhase(GroundScene &scene, ReplayConnection &connection, long long playerId, int perFrame)
    {
        enum Kind { CreateByCrc, CreateByName, Baselines, Deltas, EndBaselines, Containment, KindCount };
        static const char *const names[KindCount] = { "SceneCreateObjectByCrc", "SceneCreateObjectByName", "BaselinesMessage", "DeltasMessage", "SceneEndBaselines",
                                                      "UpdateContainmentMessage" };
        uint32_t types[KindCount];
        for (int k = 0; k < KindCount; ++k)
            types[k] = GameNetworkMessage::calculateType(names[k]);
        const int64_t offset = INT64_C(70) * INT64_C(1000000000000);   // past the copies of SWG_REPLAY_CROWD (at most 64)
        std::vector<std::vector<uint8_t> > messages;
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
            std::memcpy(&id, data + 6, sizeof(id));
            if (id == 0 || id == playerId)
                continue;
            std::vector<uint8_t> bytes(data, data + size);
            id += offset;
            std::memcpy(&bytes[6], &id, sizeof(id));
            if (kind == Containment && size >= 22)
            {
                int64_t container = 0;
                std::memcpy(&container, data + 14, sizeof(container));
                if (container == playerId)
                    continue;
                if (container != 0)
                {
                    container += offset;
                    std::memcpy(&bytes[14], &container, sizeof(container));
                }
            }
            messages.push_back(bytes);
        }
        beginPhase("crowd");
        size_t next = 0;
        while (next < messages.size() && !Game::isDone())
        {
            for (int i = 0; i < perFrame && next < messages.size(); ++i, ++next)
                scene.receiveMessage(messages[next].data(), messages[next].size());
            runFrames(1);
        }
        s_crowdMessages = static_cast<int>(messages.size());
        runUntilLoaderQuiet();
        endPhase("crowd");
    }

    bool startsWith(const char *text, const char *prefix) { return std::strncmp(text, prefix, std::strlen(prefix)) == 0; }

    // `count` names of the template table with `prefix` that no object loaded so far, evenly spread over the sorted table (a fixed choice for a given install)
    std::vector<std::string> unusedTemplates(const char *prefix, int count, const std::set<std::string> &exclude)
    {
        std::vector<const char *> all;
        ObjectTemplateList::getAllTemplateNamesFromCrcStringTable(all);
        std::vector<std::string> candidates;
        for (size_t i = 0; i < all.size(); ++i)
            if (all[i] && startsWith(all[i], prefix) && std::strstr(all[i], "/shared_") && exclude.find(all[i]) == exclude.end() && !ObjectTemplateList::isLoaded(all[i]))
                candidates.push_back(all[i]);
        std::sort(candidates.begin(), candidates.end());
        std::vector<std::string> chosen;
        if (candidates.empty() || count <= 0)
            return chosen;
        for (int i = 0; i < count; ++i)
        {
            const size_t index = (static_cast<size_t>(i) * candidates.size()) / static_cast<size_t>(count) + candidates.size() / (2 * static_cast<size_t>(count));
            const std::string &name = candidates[std::min(index, candidates.size() - 1)];
            if (std::find(chosen.begin(), chosen.end(), name) == chosen.end())
                chosen.push_back(name);
        }
        return chosen;
    }

    void createAt(GroundScene &scene, int64_t id, const std::string &templateName, const Vector &position)
    {
        NetTransform transform;
        transform.position.x = position.x;
        transform.position.y = position.y;
        transform.position.z = position.z;
        const SceneCreateObjectByName create(id, transform, templateName, false);
        const Archive::ByteStream createBytes = create.pack();
        scene.receiveMessage(createBytes.getBuffer(), createBytes.getSize());
        const SceneEndBaselines end(id);
        const Archive::ByteStream endBytes = end.pack();
        scene.receiveMessage(endBytes.getBuffer(), endBytes.getSize());
    }

    Vector onGround(const Vector &position)
    {
        Vector result = position;
        if (const TerrainObject *const terrain = TerrainObject::getInstance())
        {
            float height = 0.0f;
            if (terrain->getHeight(position, height))
                result.y = height;
        }
        return result;
    }

    // the first sight of creature types and buildings no object used so far: created around the player as the server creates them, one creature every second
    // frame (a group walking into range), the buildings with the last creatures
    void newTypesPhase(GroundScene &scene)
    {
        const Object *const player = scene.getPlayer();
        if (!player)
        {
            s_notes.push_back("newTypes: no player");
            return;
        }
        const int creatures = static_cast<int>(environmentNumber("SWG_W33_04_NEW_TYPES", 24.0));
        const int buildings = static_cast<int>(environmentNumber("SWG_W33_04_NEW_BUILDINGS", 4.0));
        const std::set<std::string> none;
        const std::vector<std::string> creatureNames = unusedTemplates("object/mobile/", creatures, none);
        // installations (generators, harvesters, factories): large structures with meshes and textures of their own, and no interior (a building's cells come from
        // the server as objects of their own, which this phase does not send)
        const std::vector<std::string> buildingNames = unusedTemplates("object/installation/", buildings, none);
        Log::write("newTypes: %d creature templates and %d building templates no object used so far", static_cast<int>(creatureNames.size()),
                   static_cast<int>(buildingNames.size()));
        for (size_t i = 0; i < creatureNames.size(); ++i)
            Log::write("newTypes creature %d: %s", static_cast<int>(i), creatureNames[i].c_str());
        for (size_t i = 0; i < buildingNames.size(); ++i)
            Log::write("newTypes building %d: %s", static_cast<int>(i), buildingNames[i].c_str());
        const Vector center = player->getPosition_w();
        const int64_t firstId = INT64_C(900000000000000);
        beginPhase("newTypes");
        const double pi = 3.14159265358979323846;
        for (size_t i = 0; i < creatureNames.size() && !Game::isDone(); ++i)
        {
            const double angle = 2.0 * pi * static_cast<double>(i) / static_cast<double>(std::max<size_t>(1, creatureNames.size()));
            const float radius = 18.0f + 6.0f * static_cast<float>(i % 3);
            const Vector position = onGround(Vector(center.x + radius * static_cast<float>(std::cos(angle)), center.y, center.z + radius * static_cast<float>(std::sin(angle))));
            createAt(scene, firstId + static_cast<int64_t>(i), creatureNames[i], position);
            ++s_newTypesCreated;
            runFrames(2);
        }
        for (size_t i = 0; i < buildingNames.size() && !Game::isDone(); ++i)
        {
            const double angle = pi / 4.0 + pi / 2.0 * static_cast<double>(i);
            const Vector position = onGround(Vector(center.x + 120.0f * static_cast<float>(std::cos(angle)), center.y, center.z + 120.0f * static_cast<float>(std::sin(angle))));
            createAt(scene, firstId + 1000 + static_cast<int64_t>(i), buildingNames[i], position);
            ++s_newBuildingsCreated;
            runFrames(2);
        }
        runUntilLoaderQuiet();
        endPhase("newTypes");
    }

    // the player and the camera travel along a circle through the start (the soak's SWG_REPLAY_FLY does the same during a hold)
    void ridePhase(GroundScene &scene, float seconds)
    {
        Object *const player = scene.getPlayer();
        if (!player || seconds <= 0.0f)
            return;
        const float radius = 160.0f;
        const float speed = 24.0f;
        const Vector start = player->getPosition_w();
        const Vector center(start.x - radius, start.y, start.z);
        float height = start.y;
        beginPhase("ride");
        const float begin = Game::getElapsedTime();
        for (int frame = 0; frame < 30000 && !Game::isDone() && Game::getElapsedTime() - begin < seconds; ++frame)
        {
            const float angle = (Game::getElapsedTime() - begin) * speed / radius;
            Vector position(center.x + radius * std::cos(angle), height, center.z + radius * std::sin(angle));
            position = onGround(position);
            height = position.y;
            player->setPosition_w(position);
            scene.placeFreeCamera(Vector(position.x, position.y + 1.7f, position.z), std::atan2(-std::sin(angle), std::cos(angle)));
            runFrames(1);
        }
        endPhase("ride");
    }
}

bool WorldReplayStutter::isEnabled()
{
    const char *const value = std::getenv("SWG_W33_04_STUTTER");
    return value && *value && *value != '0';
}

bool WorldReplayStutter::run(GroundScene &scene, ReplayConnection &connection, long long playerId, const std::string &shotBase, int &framesRun, std::string &failure)
{
    s_framesRun = 0;
    const bool profile = RuntimeProbe::isProfiling();
    if (profile)
        RuntimeProbe::beginProfile("stutter replay");
    Log::write("the stutter replay begins: %d objects in the world", World::isInstalled() ? World::getNumberOfObjectsInAllLists() : 0);
    const Vector startPosition = scene.getPlayer() ? scene.getPlayer()->getPosition_w() : Vector(0.0f, 0.0f, 0.0f);

    beginPhase("steady");
    runGameSeconds(static_cast<float>(environmentNumber("SWG_W33_04_STEADY", 3.0)), 3000);
    endPhase("steady");

    // what one "[perf]" sample of the run time probe costs the frame it runs in (a normal game session samples every 60 s; the worst frame of a quiet minute was ~100 ms)
    {
        double fastest = 1.0e9, slowest = 0.0;
        for (int i = 0; i < 5; ++i)
        {
            const double before = RuntimeProbe::wallClockMilliseconds();
            (void)RuntimeProbe::readProcessStatistics();
            const double ms = RuntimeProbe::wallClockMilliseconds() - before;
            fastest = std::min(fastest, ms);
            slowest = std::max(slowest, ms);
            runFrames(1);
        }
        s_probeSampleMs[0] = fastest;
        s_probeSampleMs[1] = slowest;
        Log::write("the run time probe's process statistics (one \"[perf]\" sample) take %.1f .. %.1f ms on the main thread", fastest, slowest);
        for (int i = 0; i < 3; ++i)
        {
            s_probeParts = RuntimeProbe::describeProcessStatisticsCost();
            Log::write("the parts of one sample: %s", s_probeParts.c_str());
            runFrames(1);
        }
    }

    // the probe: 4.5 s with a "[perf]" sample every second (a normal game session takes one a minute), when the run did not install the probe itself
    if (!RuntimeProbe::isInstalled())
    {
        RuntimeProbe::install(1.0);                                       // (install reads the process statistics once: a start-up cost, before the phase)
        runFrames(2);                                                     // the frames of the measurements above and of install end before the phase
        beginPhase("probe");
        runGameSeconds(4.5f, 3000);
        endPhase("probe");
        RuntimeProbe::waitForAsynchronousSamples(10.0);
        RuntimeProbe::remove();
    }
    else
        s_notes.push_back("probe: the run installed the probe itself (SWG_PERF_PROBE_SECONDS): no probe phase");

    windowsPhase();
    chatPhase();
    crowdPhase(scene, connection, playerId, std::max(1, static_cast<int>(environmentNumber("SWG_W33_04_PER_FRAME", 250.0))));
    newTypesPhase(scene);
    ridePhase(scene, static_cast<float>(environmentNumber("SWG_W33_04_RIDE", 12.0)));

    // the end: back at the start, the time of day pinned (the runs reach the end after different game times), the loader quiet and 30 more frames (work a budget
    // spread over frames is done by then), then a shot of the scene (<base>_stutter_end.png)
    if (Object *const player = scene.getPlayer())
    {
        player->setPosition_w(startPosition);
        scene.placeFreeCamera(Vector(startPosition.x, startPosition.y + 1.7f, startPosition.z), 0.0f);
    }
    TerrainWiring::forceTimeOfDay(0.3f);
    if (TerrainObject *const terrain = TerrainObject::getInstance())
        terrain->setPauseEnvironment(true);
    runUntilLoaderQuiet();
    runFrames(30);
    s_worldObjectsAtEnd = World::isInstalled() ? World::getNumberOfObjectsInAllLists() : 0;
    // the objects of the server's stream (the capture, the crowd, the new types): the same in every run; the world's count also holds the terrain's flora and the
    // world snapshot's objects, which follow the terrain worker's and the ride's timing
    s_streamObjectsAtEnd = scene.getMessageSink() ? static_cast<int>(scene.getMessageSink()->realObjectCount()) : -1;
    if (!shotBase.empty() && !Game::isDone())
    {
        s_shotBase = shotBase + "_stutter_end";
        Game::Hooks &hooks = Game::hooks();
        const Game::Hooks saved = hooks;
        hooks.afterDraw = &stutterAfterDraw;
        runFrames(1);
        hooks = saved;
        unsigned char clear[3] = { 0, 0, 0 };
        if (const TerrainObject *const terrain = TerrainObject::getInstance())
        {
            const swg::terrain::PackedRgb clearColor = terrain->getClearColor();
            clear[0] = clearColor.r;
            clear[1] = clearColor.g;
            clear[2] = clearColor.b;
        }
        double coverage = 0.0;
        int colors = 0, width = 0, height = 0;
        if (s_shotWritten && convertWorldReplayShot(s_shotBase, clear, s_shotPng, coverage, colors, width, height))
            Log::write("the end shot %s: %dx%d, coverage %.3f, %d colours", s_shotPng.c_str(), width, height, coverage, colors);
        else
            s_notes.push_back("the end shot was not written");
    }

    Log::write("the stutter replay ends: %d frames, %d objects in the world, %d crowd messages, %d new creature types and %d new buildings created", s_framesRun,
               World::isInstalled() ? World::getNumberOfObjectsInAllLists() : 0, s_crowdMessages, s_newTypesCreated, s_newBuildingsCreated);
    if (profile)
        RuntimeProbe::endProfile();
    framesRun += s_framesRun;
    if (Game::isDone())
        s_failure = "the game ended during the stutter replay";
    failure = s_failure;
    return s_failure.empty();
}

void WorldReplayStutter::appendReport(std::vector<std::string> &lines)
{
    char line[2600];
    std::snprintf(line, sizeof(line), "w33_04_phases=%d", static_cast<int>(s_phases.size()));
    lines.push_back(line);
    lines.push_back("w33_04_failure=" + s_failure);
    std::snprintf(line, sizeof(line), "w33_04_frames=%d", s_framesRun);
    lines.push_back(line);
    std::snprintf(line, sizeof(line), "w33_04_worldObjects=%d", s_worldObjectsAtEnd);
    lines.push_back(line);
    std::snprintf(line, sizeof(line), "w33_04_streamObjects=%d", s_streamObjectsAtEnd);
    lines.push_back(line);
    lines.push_back("w33_04_endShot=" + s_shotPng);
    std::snprintf(line, sizeof(line), "w33_04_created=crowdMessages:%d newTypes:%d newBuildings:%d", s_crowdMessages, s_newTypesCreated, s_newBuildingsCreated);
    lines.push_back(line);
    std::snprintf(line, sizeof(line), "w33_04_probeSampleMs=%.2f %.2f", s_probeSampleMs[0], s_probeSampleMs[1]);
    lines.push_back(line);
    lines.push_back("w33_04_probeParts=" + s_probeParts);
    for (size_t i = 0; i < s_phases.size(); ++i)
    {
        const FrameStutter::Totals &t = s_phases[i].totals;
        std::snprintf(line, sizeof(line),
                      "w33_04_phase_%s=frames:%lld over50:%lld over100:%lld over250:%lld worstMs:%.1f meanMs:%.2f cpuOver50:%lld cpuOver100:%lld cpuOver250:%lld cpuWorstMs:%.1f "
                      "cpuMeanMs:%.2f", s_phases[i].name.c_str(), t.frames, t.over50, t.over100, t.over250, t.worstMs,
                      t.frames > 0 ? t.totalMs / static_cast<double>(t.frames) : 0.0, t.cpuOver50, t.cpuOver100, t.cpuOver250, t.cpuWorstMs,
                      t.frames > 0 ? t.cpuTotalMs / static_cast<double>(t.frames) : 0.0);
        lines.push_back(line);
        std::snprintf(line, sizeof(line), "w33_04_worst_%s=%s", s_phases[i].name.c_str(), t.worstLine.c_str());
        lines.push_back(line);
        std::snprintf(line, sizeof(line), "w33_04_cpuWorst_%s=%s", s_phases[i].name.c_str(), t.cpuWorstLine.c_str());
        lines.push_back(line);
    }
    for (size_t i = 0; i < s_windows.size(); ++i)
    {
        std::snprintf(line, sizeof(line), "w33_04_window_%s=first:%.1f again:%.1f firstCpu:%.1f againCpu:%.1f", s_windows[i].name.c_str(), s_windows[i].firstMs,
                      s_windows[i].againMs, s_windows[i].firstCpuMs, s_windows[i].againCpuMs);
        lines.push_back(line);
    }
    for (size_t i = 0; i < s_notes.size(); ++i)
        lines.push_back("w33_04_note=" + s_notes[i]);
}
