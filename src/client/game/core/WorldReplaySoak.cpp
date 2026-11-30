// see WorldReplaySoak.h
#include "WorldReplaySoak.h"

#include "AppearanceTemplateList.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "Emitter.h"
#include "Game.h"
#include "GameMessageEnvelope.h"
#include "GameMessages.h"
#include "GroundScene.h"
#include "Log.h"
#include "MemoryManager.h"
#include "MessageManager.h"
#include "Receiver.h"
#include "RuntimeProbe.h"
#include "ShaderTemplateList.h"
#include "UIBaseObject.h"
#include "UIClock.h"
#include "UIManager.h"
#include "UIPage.h"
#include "World.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "clientGraphics/TextureList.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>
#include <set>
#include <string>

namespace
{
    const char *const kDefaultWindows = "WS_DataStorage,WS_Skills2,WS_Opt,WS_PlanetMap,WS_CommandBrowser,WS_QuestJournal,WS_PersistentMessageBrowser,WS_Holocron,"
                                        "WS_ChatRooms,WS_ExpMonitorBox,WS_NetStatus";

    std::map<std::string, long> s_previousGroups;
    std::multiset<std::string> s_previousMediators;
    std::vector<WorldReplaySoak::Counters> s_cycles;
    std::string s_failure;

    void runFrames(int count)
    {
        for (int i = 0; i < count && !Game::isDone(); ++i)
        {
            ShaderPrimitiveSorter::resetNumberOfAdds();
            Game::runGameLoopOnce(false, nullptr, 0, 0);
        }
    }

    std::vector<std::string> windowNames()
    {
        const char *const value = std::getenv("SWG_W31_05_WINDOWS");
        const std::string list = value && *value ? value : kDefaultWindows;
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

    int chatMessages()
    {
        const char *const value = std::getenv("SWG_W31_05_CHAT");
        if (!value || !*value)
            return 60;
        const int n = std::atoi(value);
        return n < 0 ? 0 : n;
    }

    std::u16string narrowToUtf16(const std::string &text)
    {
        std::u16string out;
        out.reserve(text.size());
        for (const char c : text)
            out.push_back(static_cast<char16_t>(static_cast<unsigned char>(c)));
        return out;
    }

    double megabytes(uint64_t bytes) { return static_cast<double>(bytes) / (1024.0 * 1024.0); }

    // the private allocations outside the heaps at the last allocation census: base -> committed bytes
    std::map<uintptr_t, uint64_t> s_previousAllocations;
    bool s_allocationCensusDone = false;
    // the idle hold of the current cycle: the growth of the private bytes outside the heaps and the frames it ran
    double s_holdGrowthMB = 0.0;
    int s_holdFrames = 0;

    // the private allocations no heap owns (RuntimeProbe::readNonHeapAllocations), their sizes and the ones that came, grew or went since the last call
    void allocationCensus(const char *label)
    {
        const std::vector<RuntimeProbe::PrivateAllocation> now = RuntimeProbe::readNonHeapAllocations();
        uint64_t total = 0;
        int classes[5] = {};
        uint64_t classBytes[5] = {};
        std::map<uint32_t, std::pair<int, uint64_t> > byProtect;
        std::map<uintptr_t, uint64_t> current;
        for (size_t i = 0; i < now.size(); ++i)
        {
            const uint64_t size = now[i].committedBytes;
            total += size;
            const int c = size < 0x10000 ? 0 : size < 0x40000 ? 1 : size < 0x100000 ? 2 : size < 0x400000 ? 3 : 4;
            ++classes[c];
            classBytes[c] += size;
            std::pair<int, uint64_t> &p = byProtect[now[i].protect];
            ++p.first;
            p.second += size;
            current[now[i].base] = size;
        }
        Log::write("allocations %s: %u outside the heaps, %.1f MB: <64K %d (%.1f MB) <256K %d (%.1f MB) <1M %d (%.1f MB) <4M %d (%.1f MB) >=4M %d (%.1f MB)", label,
                   static_cast<unsigned>(now.size()), megabytes(total), classes[0], megabytes(classBytes[0]), classes[1], megabytes(classBytes[1]), classes[2],
                   megabytes(classBytes[2]), classes[3], megabytes(classBytes[3]), classes[4], megabytes(classBytes[4]));
        for (std::map<uint32_t, std::pair<int, uint64_t> >::const_iterator it = byProtect.begin(); it != byProtect.end(); ++it)
            Log::write("allocations %s: protect 0x%x: %d, %.1f MB", label, it->first, it->second.first, megabytes(it->second.second));
        // the largest ones, with their reservation and the first bytes of their last committed page (what the newest memory holds)
        std::vector<const RuntimeProbe::PrivateAllocation *> largest;
        for (size_t i = 0; i < now.size(); ++i)
            largest.push_back(&now[i]);
        std::sort(largest.begin(), largest.end(), [](const RuntimeProbe::PrivateAllocation *a, const RuntimeProbe::PrivateAllocation *b) { return a->committedBytes > b->committedBytes; });
        for (size_t i = 0; i < largest.size() && i < 5; ++i)
        {
            const RuntimeProbe::PrivateAllocation &a = *largest[i];
            std::string hex, text;
            for (size_t k = 0; k < sizeof(a.lastPageBytes); ++k)
            {
                char item[4];
                std::snprintf(item, sizeof(item), "%02x", a.lastPageBytes[k]);
                hex += item;
                text.push_back(a.lastPageBytes[k] >= 0x20 && a.lastPageBytes[k] < 0x7f ? static_cast<char>(a.lastPageBytes[k]) : '.');
            }
            const std::map<uintptr_t, uint64_t>::const_iterator old = s_previousAllocations.find(a.base);
            const long long delta = old == s_previousAllocations.end() ? static_cast<long long>(a.committedBytes) : static_cast<long long>(a.committedBytes) - static_cast<long long>(old->second);
            Log::write("allocations %s: large %08llx committed %llu KB (%+lld KB) of %llu KB protect 0x%x first %08x %08x %08x %08x last page %08llx: %s |%s|", label,
                       static_cast<unsigned long long>(a.base), static_cast<unsigned long long>(a.committedBytes / 1024), delta / 1024,
                       static_cast<unsigned long long>(a.reservedBytes / 1024), a.protect, a.firstWords[0], a.firstWords[1], a.firstWords[2], a.firstWords[3],
                       static_cast<unsigned long long>(a.lastCommittedPage), hex.c_str(), text.c_str());
        }
        if (s_allocationCensusDone)
        {
            int added = 0, grown = 0, removed = 0;
            uint64_t addedBytes = 0, grownBytes = 0, removedBytes = 0;
            std::vector<const RuntimeProbe::PrivateAllocation *> fresh;
            for (size_t i = 0; i < now.size(); ++i)
            {
                const std::map<uintptr_t, uint64_t>::const_iterator old = s_previousAllocations.find(now[i].base);
                if (old == s_previousAllocations.end())
                {
                    ++added;
                    addedBytes += now[i].committedBytes;
                    fresh.push_back(&now[i]);
                }
                else if (now[i].committedBytes > old->second)
                {
                    ++grown;
                    grownBytes += now[i].committedBytes - old->second;
                }
            }
            for (std::map<uintptr_t, uint64_t>::const_iterator it = s_previousAllocations.begin(); it != s_previousAllocations.end(); ++it)
                if (current.find(it->first) == current.end())
                {
                    ++removed;
                    removedBytes += it->second;
                }
            Log::write("allocations %s: since the last census %d new (%.1f MB), %d grown (%.1f MB), %d gone (%.1f MB)", label, added, megabytes(addedBytes), grown,
                       megabytes(grownBytes), removed, megabytes(removedBytes));
            std::sort(fresh.begin(), fresh.end(), [](const RuntimeProbe::PrivateAllocation *a, const RuntimeProbe::PrivateAllocation *b) { return a->committedBytes > b->committedBytes; });
            for (size_t i = 0; i < fresh.size() && i < 12; ++i)
                Log::write("allocations %s: new %08llx %llu KB protect 0x%x first %08x %08x %08x %08x", label, static_cast<unsigned long long>(fresh[i]->base),
                           static_cast<unsigned long long>(fresh[i]->committedBytes / 1024), fresh[i]->protect, fresh[i]->firstWords[0], fresh[i]->firstWords[1],
                           fresh[i]->firstWords[2], fresh[i]->firstWords[3]);
        }
        s_previousAllocations.swap(current);
        s_allocationCensusDone = true;
        // who committed private memory through VirtualAlloc since the last census (SWG_W31_05_TRACE=1)
        std::vector<std::string> trace;
        RuntimeProbe::describeVirtualAllocCallers(trace, 12);
        RuntimeProbe::installVirtualAllocTrace();          // once, at the first census
        for (size_t i = 0; i < trace.size(); ++i)
            Log::write("trace %s: %s", label, trace[i].c_str());
    }
}

int WorldReplaySoak::getCycles()
{
    const char *const value = std::getenv("SWG_W31_05_SOAK");
    if (!value || !*value)
        return 0;
    const int n = std::atoi(value);
    return n < 0 ? 0 : (n > 200 ? 200 : n);
}

void WorldReplaySoak::exerciseUi(GroundScene &scene, int cycle)
{
    (void)scene;
    // the windows: open, a few frames (the open of a workspace window happens the next frame), close, a few frames (the close too)
    int opened = 0;
    if (CuiMediatorFactory::isInstalled())
    {
        const std::vector<std::string> names = windowNames();
        for (size_t i = 0; i < names.size() && !Game::isDone(); ++i)
        {
            if (!CuiMediatorFactory::isValidName(names[i].c_str()))
            {
                if (cycle == 1)
                    Log::write("window %s is not a mediator name", names[i].c_str());
                continue;
            }
            if (CuiMediatorFactory::activate(names[i].c_str(), nullptr, true))
                ++opened;
            runFrames(4);
            CuiMediatorFactory::deactivate(names[i].c_str(), false);
            runFrames(3);
        }
    }
    // the chat: system messages (the chat window and the screen text) and tells, as the server sends them
    const int chat = chatMessages();
    MessageDispatch::Emitter emitter;
    ChatAvatarId from;
    from.galaxy = "soak";
    from.name = "w31soak";
    for (int i = 0; i < chat && !Game::isDone(); ++i)
    {
        char text[128];
        std::snprintf(text, sizeof(text), "soak cycle %d system message %d", cycle, i);
        const ChatSystemMessage system(0, narrowToUtf16(text), std::u16string());
        emitter.emitMessage(GameMessageEnvelope(system));
        std::snprintf(text, sizeof(text), "soak cycle %d tell %d", cycle, i);
        const ChatInstantMessageToClient tell(from, narrowToUtf16(text), std::u16string());
        emitter.emitMessage(GameMessageEnvelope(tell));
        if ((i % 10) == 9)
            runFrames(1);
    }
    runFrames(30);
    // the idle part of the cycle: the scene keeps running for SWG_W31_05_HOLD seconds of game time (the HUD keeps updating: the radar makes a new texture every 3 s,
    // SwgCuiGroundRadar::update), at most 30000 frames
    const char *const holdValue = std::getenv("SWG_W31_05_HOLD");
    const float hold = holdValue && *holdValue ? static_cast<float>(std::atof(holdValue)) : 0.0f;
    int heldFrames = 0;
    s_holdGrowthMB = 0.0;
    s_holdFrames = 0;
    if (hold > 0.0f)
    {
        char label[48];
        std::snprintf(label, sizeof(label), "cycle%d before the hold", cycle);
        allocationCensus(label);
        const double before = megabytes(RuntimeProbe::readMemoryBreakdown().nonHeapPrivateBytes);
        const float start = Game::getElapsedTime();
        for (; heldFrames < 30000 && !Game::isDone() && Game::getElapsedTime() - start < hold; ++heldFrames)
            runFrames(1);
        s_holdGrowthMB = megabytes(RuntimeProbe::readMemoryBreakdown().nonHeapPrivateBytes) - before;
        s_holdFrames = heldFrames;
        std::snprintf(label, sizeof(label), "cycle%d after the hold", cycle);
        allocationCensus(label);
    }
    Log::write("cycle %d: %d windows opened and closed, %d system messages and %d tells, held %d frames (the private bytes outside the heaps %+.1f MB)", cycle,
               opened, chat, chat, heldFrames, s_holdGrowthMB);
}

WorldReplaySoak::Counters WorldReplaySoak::census(const char *label, int cycle)
{
    Counters c;
    if (RuntimeProbe::isInstalled())
        RuntimeProbe::sampleNow(true);
    const RuntimeProbe::ProcessStatistics process = RuntimeProbe::readProcessStatistics();
    const double breakdownStart = RuntimeProbe::wallClockMilliseconds();
    const RuntimeProbe::MemoryBreakdown memory = RuntimeProbe::readMemoryBreakdown();
    const double breakdownMs = RuntimeProbe::wallClockMilliseconds() - breakdownStart;
    c.privateMB = megabytes(process.privateBytes);
    c.crtHeapCommittedMB = megabytes(memory.crtHeapCommittedBytes);
    c.crtHeapAllocatedMB = megabytes(memory.crtHeapAllocatedBytes);
    c.otherHeapsCommittedMB = megabytes(memory.otherHeapsCommittedBytes);
    c.nonHeapPrivateMB = megabytes(memory.nonHeapPrivateBytes);
    c.heapKB = static_cast<long long>(MemoryManager::getCurrentNumberOfBytesAllocated() / 1024);
    c.heapBlocks = MemoryManager::getCurrentNumberOfAllocations();
    c.uiObjects = UIBaseObject::GetLiveObjectCount();
    c.mediators = CuiMediator::getRemainingMediatorCount();
    const UIClock *const clock = UIClock::GetSingleton();
    c.clockListeners = clock ? static_cast<int>(clock->GetListenerCount()) : 0;
    c.effectors = UIManager::isUIReady() ? static_cast<int>(UIManager::gUIManager().GetEffectorCount()) : 0;
    c.namedTextures = TextureList::isInstalled() ? TextureList::getNamedTextureCount() : 0;
    c.appearanceTemplates = AppearanceTemplateList::isInstalled()
                                ? static_cast<int>(AppearanceTemplateList::getNamedTemplateCount() + AppearanceTemplateList::getAnonymousTemplateCount())
                                : 0;
    c.shaderTemplates = static_cast<int>(ShaderTemplateList::size());
    c.worldObjects = World::isInstalled() ? World::getNumberOfObjectsInAllLists() : 0;
    c.receivers = static_cast<int>(MessageDispatch::Receiver::getLiveCount());
    c.connections = static_cast<int>(MessageDispatch::MessageManager::getInstance().getNumberOfConnections());
    c.holdNonHeapGrowthMB = cycle > 0 ? s_holdGrowthMB : 0.0;
    c.holdFrames = cycle > 0 ? s_holdFrames : 0;

    UIBaseObject::LiveObjectCensus ui;
    const UIPage *const root = UIManager::isUIReady() ? UIManager::gUIManager().GetRootPage() : nullptr;
    UIBaseObject::GetLiveObjectCensus(root, ui, 100000);
    c.uiInTree = ui.inTree;
    c.uiDetached = ui.detached;

    Log::write("census %s (cycle %d): private=%.1f MB heapKB=%lld heapBlocks=%lld uiObjects=%ld (registry %ld: tree %ld, detached %ld in %ld subtrees) mediators=%d "
               "clockListeners=%d effectors=%d textures=%d appearanceTemplates=%d shaderTemplates=%d world=%d receivers=%d connections=%d",
               label, cycle, c.privateMB, c.heapKB, c.heapBlocks, c.uiObjects, ui.registered, ui.inTree, ui.detached, ui.detachedTops, c.mediators, c.clockListeners,
               c.effectors, c.namedTextures, c.appearanceTemplates, c.shaderTemplates, c.worldObjects, c.receivers, c.connections);
    Log::write("memory %s (cycle %d): %s (read in %.1f ms)", label, cycle, RuntimeProbe::describeMemoryBreakdown(memory).c_str(), breakdownMs);
    allocationCensus(label);

    // the UI groups that changed since the last census (all of them the first time: the 40 largest)
    if (UIBaseObject::IsLiveObjectRegistryEnabled())
    {
        std::map<std::string, long> groups(ui.groups.begin(), ui.groups.end());
        std::vector<std::pair<long, std::string> > changes;
        if (s_previousGroups.empty())
        {
            for (size_t i = 0; i < ui.groups.size() && i < 40; ++i)
                changes.push_back(std::make_pair(ui.groups[i].second, ui.groups[i].first));
        }
        else
        {
            for (std::map<std::string, long>::const_iterator it = groups.begin(); it != groups.end(); ++it)
            {
                const std::map<std::string, long>::const_iterator old = s_previousGroups.find(it->first);
                const long delta = it->second - (old == s_previousGroups.end() ? 0 : old->second);
                if (delta != 0)
                    changes.push_back(std::make_pair(delta, it->first));
            }
            for (std::map<std::string, long>::const_iterator it = s_previousGroups.begin(); it != s_previousGroups.end(); ++it)
                if (groups.find(it->first) == groups.end())
                    changes.push_back(std::make_pair(-it->second, it->first));
            std::sort(changes.begin(), changes.end(), [](const std::pair<long, std::string> &a, const std::pair<long, std::string> &b) {
                return std::labs(a.first) != std::labs(b.first) ? std::labs(a.first) > std::labs(b.first) : a.second < b.second;
            });
            if (changes.size() > 40)
                changes.resize(40);
        }
        for (size_t i = 0; i < changes.size(); ++i)
            Log::write("ui %s %+ld %s (now %ld)", label, changes[i].first, changes[i].second.c_str(), groups[changes[i].second]);
        s_previousGroups.swap(groups);
    }

    // the mediators that came or went since the last census
    std::vector<std::string> mediators;
    CuiMediator::getMediatorCensus(mediators);
    std::multiset<std::string> now(mediators.begin(), mediators.end());
    if (s_previousMediators.empty())
    {
        for (std::multiset<std::string>::const_iterator it = now.begin(); it != now.end(); ++it)
            Log::write("mediator %s = %s", label, it->c_str());
    }
    else
    {
        std::vector<std::string> added, removed;
        std::set_difference(now.begin(), now.end(), s_previousMediators.begin(), s_previousMediators.end(), std::back_inserter(added));
        std::set_difference(s_previousMediators.begin(), s_previousMediators.end(), now.begin(), now.end(), std::back_inserter(removed));
        for (size_t i = 0; i < added.size(); ++i)
            Log::write("mediator %s + %s", label, added[i].c_str());
        for (size_t i = 0; i < removed.size(); ++i)
            Log::write("mediator %s - %s", label, removed[i].c_str());
    }
    s_previousMediators.swap(now);
    return c;
}

void WorldReplaySoak::recordCycle(const Counters &counters) { s_cycles.push_back(counters); }

void WorldReplaySoak::recordFailure(const std::string &failure)
{
    if (s_failure.empty())
        s_failure = failure;
}

void WorldReplaySoak::appendReport(std::vector<std::string> &lines)
{
    char line[1024];
    std::snprintf(line, sizeof(line), "w31_05_cycles=%d", static_cast<int>(s_cycles.size()) - 1);
    lines.push_back(line);
    lines.push_back("w31_05_failure=" + s_failure);
    for (size_t i = 0; i < s_cycles.size(); ++i)
    {
        const Counters &c = s_cycles[i];
        std::snprintf(line, sizeof(line),
                      "w31_05_cycle_%u=private:%.1f crtCommitted:%.1f crtAllocated:%.1f otherHeaps:%.1f nonHeap:%.1f heapKB:%lld heapBlocks:%lld uiObjects:%ld uiTree:%ld "
                      "uiDetached:%ld mediators:%d clockListeners:%d effectors:%d textures:%d appearanceTemplates:%d shaderTemplates:%d world:%d receivers:%d connections:%d "
                      "holdNonHeapGrowth:%.2f holdFrames:%d",
                      static_cast<unsigned>(i), c.privateMB, c.crtHeapCommittedMB, c.crtHeapAllocatedMB, c.otherHeapsCommittedMB, c.nonHeapPrivateMB, c.heapKB, c.heapBlocks,
                      c.uiObjects, c.uiInTree, c.uiDetached, c.mediators, c.clockListeners, c.effectors, c.namedTextures, c.appearanceTemplates, c.shaderTemplates,
                      c.worldObjects, c.receivers, c.connections, c.holdNonHeapGrowthMB, c.holdFrames);
        lines.push_back(line);
    }
}
