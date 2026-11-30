// RuntimeProbeCounters.cpp -- the counts the "[perf]" run time probe of the client samples (RuntimeProbe.h).  Diagnostics with no original
// counterpart: they show what grows over a session.
//
// SWG_PERF_PROBE_SECONDS = the sampling interval in seconds of real time (default 60; 0 switches the probe off).
// SWG_PERF_PROFILE = the sampling profiler: 0 off, r the scene teardowns / builds and the shutdown, 1 those and a 3 s slice of the main loop after every sample
// default 0 in every run since the profiler suspends the main thread for its stack walks, a diagnostic that is not the original's behaviour; ask for it.
#include "RuntimeProbeCounters.h"

#include "AppearanceTemplateList.h"
#include "ClientProceduralTerrainAppearance.h"
#include "CuiMediator.h"
#include "Emitter.h"
#include "GameNetworkBindings.h"
#include "GroundSceneMessages.h"
#include "MemoryManager.h"
#include "MessageManager.h"
#include "NetworkIdManager.h"
#include "ObjectAttributeManager.h"
#include "Receiver.h"
#include "RuntimeProbe.h"
#include "ShaderTemplateList.h"
#include "TerrainObject.h"
#include "UIBaseObject.h"
#include "UIClock.h"
#include "UIManager.h"
#include "World.h"

#include <cstdlib>

namespace
{
    double intervalFromEnvironment()
    {
        const char *const value = std::getenv("SWG_PERF_PROBE_SECONDS");
        if (!value || !*value)
            return 60.0;
        const double seconds = std::atof(value);
        return seconds > 0.0 ? seconds : 0.0;
    }
}

void RuntimeProbeCounters::install(bool automatedRun)
{
    const double interval = intervalFromEnvironment();
    if (interval <= 0.0)
        return;

    // objects: every Object with a network id, the objects of the world lists (the scene teardown deletes them one by one), the terrain chunks
    RuntimeProbe::addCounter("objects", []() -> int64_t { return static_cast<int64_t>(NetworkIdManager::getObjectCount()); });
    RuntimeProbe::addCounter("world", []() -> int64_t { return World::isInstalled() ? World::getNumberOfObjectsInAllLists() : 0; });
    RuntimeProbe::addCounter("flora", []() -> int64_t { return World::isInstalled() ? World::getNumberOfObjects(WOL_TangibleFlora) : 0; });
    RuntimeProbe::addCounter("chunks", []() -> int64_t { const TerrainObject *const terrain = TerrainObject::getInstance(); return terrain ? terrain->getNumberOfChunks() : 0; });
    // the chunk requests of the level of detail that wait for the chunk pipeline (ClientProceduralTerrainAppearance::enqueueRequests)
    RuntimeProbe::addCounter("chunkRequests", []() -> int64_t {
        const TerrainObject *const terrain = TerrainObject::getInstance();
        const ClientProceduralTerrainAppearance *const appearance = terrain ? dynamic_cast<const ClientProceduralTerrainAppearance *>(terrain->getAppearance()) : nullptr;
        return appearance ? appearance->getPendingRequestCount() : 0;
    });
    // the object stream store of the session: its records and the objects it created
    RuntimeProbe::addCounter("streamRecords", []() -> int64_t { const GroundSceneMessages *const store = GameNetworkBindings::world(); return store ? static_cast<int64_t>(store->objectCount()) : 0; });
    RuntimeProbe::addCounter("streamObjects", []() -> int64_t { const GroundSceneMessages *const store = GameNetworkBindings::world(); return store ? static_cast<int64_t>(store->realObjectCount()) : 0; });
    // the heap through the counting operator new (MemoryManager)
    RuntimeProbe::addCounter("heapKB", []() -> int64_t { return static_cast<int64_t>(MemoryManager::getCurrentNumberOfBytesAllocated() / 1024); });
    RuntimeProbe::addCounter("heapBlocks", []() -> int64_t { return MemoryManager::getCurrentNumberOfAllocations(); });
    // the UI: objects, mediators, running effectors, per frame clock listeners
    RuntimeProbe::addCounter("uiObjects", []() -> int64_t { return UIBaseObject::GetLiveObjectCount(); });
    RuntimeProbe::addCounter("mediators", []() -> int64_t { return CuiMediator::getRemainingMediatorCount(); });
    RuntimeProbe::addCounter("effectors", []() -> int64_t { return UIManager::isUIReady() ? static_cast<int64_t>(UIManager::gUIManager().GetEffectorCount()) : 0; });
    RuntimeProbe::addCounter("clockListeners", []() -> int64_t { const UIClock *const clock = UIClock::GetSingleton(); return clock ? static_cast<int64_t>(clock->GetListenerCount()) : 0; });
    // MessageDispatch: receivers / emitters alive, receiver connections to message types
    RuntimeProbe::addCounter("receivers", []() -> int64_t { return MessageDispatch::Receiver::getLiveCount(); });
    RuntimeProbe::addCounter("emitters", []() -> int64_t { return MessageDispatch::Emitter::getLiveCount(); });
    RuntimeProbe::addCounter("connections", []() -> int64_t { return static_cast<int64_t>(MessageDispatch::MessageManager::getInstance().getNumberOfConnections()); });
    // caches
    RuntimeProbe::addCounter("attributeCache", []() -> int64_t { return ObjectAttributeManager::isInstalled() ? static_cast<int64_t>(ObjectAttributeManager::getCachedCount()) : 0; });
    RuntimeProbe::addCounter("appearanceTemplates", []() -> int64_t {
        return AppearanceTemplateList::isInstalled() ? static_cast<int64_t>(AppearanceTemplateList::getNamedTemplateCount() + AppearanceTemplateList::getAnonymousTemplateCount()) : 0;
    });
    RuntimeProbe::addCounter("shaderTemplates", []() -> int64_t { return ShaderTemplateList::size(); });

    RuntimeProbe::install(interval);
    // the sampling profiler, OFF unless SWG_PERF_PROFILE asks for it: r profiles the scene teardowns and builds and the shutdown (a few hundred "[prof]" lines
    // per scene change), 1 adds a 3 s slice of the main loop after every sample.  The sampler thread suspends
    // the main thread for every stack walk (dbghelp, which allocates from the process heap), so a profiled teardown / shutdown does not behave like
    // the original's (the free-heavy phase takes 1.05 .. 1.11 x as long).
    (void)automatedRun;
    const char *const profile = std::getenv("SWG_PERF_PROFILE");
    const char mode = profile ? profile[0] : '0';
    if (mode == '1')
        RuntimeProbe::setProfiling(true, 3.0);
    else if (mode == 'r')
        RuntimeProbe::setProfiling(true, 0.0);
    else
        RuntimeProbe::setProfiling(false, 0.0);
}
