// FastAlters.h -- [ClientImprovements] fastAlters: the objects' per-frame alters cost less CPU in crowded scenes.
//
//
// The switch every fast path tests, the verification mode and the measurement.  With the switch off (the library default; Game::install turns it on from the
// configuration, [ClientImprovements] enabled && fastAlters) every function that consults it runs its v1.0 code.  The fast paths compute the same answers with
// less work:
//   AlterScheduler (src/shared/object)            an object that asks to alter again next frame waits in an intrusive list instead of a std::multimap node and
//                                                 a heap box (no allocation, no tree work per object and frame); the order of the next frame's alters is the
//                                                 multimap's
//   SlottedContainer::getObjectInSlot             one lookup of the slot map instead of two (hasSlot, find), through the container's cache of its last two
//                                                 lookups (forgotten at every write of the map)
//   SlottedContainer::isContentItemExposedWith    the slots' expose flags from a flat table (SlotIdManager::getSlotExposeWithParentFast)
//   Object::getProperty                           the search statistics counted through a small cache of the counters (the same counts)
//   CreatureObject::getObjectInSlot(name)         the slot id of a name from a small cache (SlotIdManager::findSlotIdCached), not normalised and searched again
//
// Verification (SWG_W34_01_VERIFY=1, or setVerifying): every fast path also computes the v1.0 answer and counts a disagreement (noteVerify); the statistics line
// and getVerifyMismatches report them.  Measurement (SWG_W34_01_STATS=<seconds>, installMeasurementFromEnvironment): ClientWorld::update times its alter pass
// and writes a "statistics:" line every <seconds>; SWG_W34_01_ALTERNATE=1 flips the switch at every statistics window (off first: an A/B comparison
// inside one run).  Without the variables every hook is one test of a bool.
//
// [ClientImprovements] fastObjectWork is a second switch for the work each object's alter really
// does, left out where it would give the answer it gave before:
//   TerrainObject::getHeightReusing               a creature's ground height: the chunk's answer is reused while the creature stands on the same x / z of the same chunk
//                                                 geometry (the chunk lookup and the terrain object's own cache as v1.0)
//   RenderWorld::transformToDpvsMatrix            the 15 NaN checks inline (bit tests) instead of 15 calls
// The switch lives here so that every library of the alter pass (sharedObject, sharedTerrain, clientGraphics, clientGame) can read it.
#ifndef SWG_SHARED_FASTALTERS_FASTALTERS_H
#define SWG_SHARED_FASTALTERS_FASTALTERS_H

#include <cstdint>

namespace FastAlters
{
    // ---- [ClientImprovements] fastObjectWork (default on): the work each object's alter really does, done once ----
    // The counters of the measurement (SWG_W35_01_COUNTS=1 with SWG_W34_01_STATS): what the alters asked for and what the fast paths left out, per frame.
    enum WorkCounter
    {
        WC_groundQueries,          // CreatureController::getGroundInfo's terrain queries (both paths)
        WC_groundReused,           //   with the switch on: the chunk's answer reused (the same chunk geometry, the same x / z)
        WC_groundComputed,         //   with the switch on: the chunk asked (ClientChunk::getHeightAt)
        WC_dpvsMatrices,           // RenderWorld::transformToDpvsMatrix (every caller, both paths)
        WC_occlusionUpdates,       // the occlusion notification's matrix updates of moved objects (updateObjectMatrix, both paths)
        WC_occlusionCellChanges,   // the occlusion notification's cell changes (cellChanged, both paths)
        WC_count
    };

    // The caller's record of a chunk's terrain height answer (TerrainObject::getHeightReusing; one per creature controller).  `stamp` is the chunk's geometry
    // stamp (ClientTerrainChunk::getGeometryStamp: unique per chunk build and neighbour mask change, 0 = not reusable); `x` / `z` are the bits of the position in the
    // terrain's space; `precision24` the x87 precision control the answer was computed at (X87::Rounder follows it); `found`, `height`, `normal` are what the chunk
    // answered.
    struct TerrainHeightReuse
    {
        const void *chunk = nullptr;
        uint64_t stamp = 0;
        uint32_t x = 0;
        uint32_t z = 0;
        bool precision24 = false;
        bool found = false;
        float height = 0.0f;
        float normal[3] = { 0.0f, 1.0f, 0.0f };
    };

    namespace Detail
    {
        extern bool s_on;
        extern bool s_verify;
        extern bool s_measuring;
        extern uint64_t s_objectsAltered;   // alterSingleObject's alters (both paths; a count, nothing else)
        extern thread_local bool t_mainThread;
        extern bool s_census;
        // fastObjectWork
        extern bool s_objectWork;
        extern bool s_objectWorkVerify;
        extern bool s_counting;
        extern uint64_t s_workCounts[WC_count];
    }

    // the switch of fastObjectWork (default off: the v1.0 code); setObjectWorkOn also marks the calling thread as the main thread
    inline bool isObjectWorkOn() { return Detail::s_objectWork; }
    inline bool isObjectWorkOnHere() { return Detail::s_objectWork && Detail::t_mainThread; }
    void setObjectWorkOn(bool on);
    // the verification mode of fastObjectWork (SWG_W35_01_VERIFY=1): the fast paths compute the v1.0 answer too and count a disagreement through noteVerify
    inline bool isObjectWorkVerifying() { return Detail::s_objectWorkVerify; }
    void setObjectWorkVerifying(bool verify);
    // the work counters (one test of a bool without SWG_W35_01_COUNTS)
    inline bool isCounting() { return Detail::s_counting; }
    inline void countWork(WorkCounter counter) { if (Detail::s_counting) ++Detail::s_workCounts[counter]; }
    inline void countWork(WorkCounter counter, uint64_t n) { if (Detail::s_counting) Detail::s_workCounts[counter] += n; }
    uint64_t getWorkCount(WorkCounter counter);
    void setCounting(bool counting);

    // the switch (default off: the v1.0 code)
    inline bool isOn() { return Detail::s_on; }
    // also marks the calling thread as the main thread (the alters' thread): the caches of the fast paths are only used there (the terrain's chunk worker reads
    // Object::getProperty too)
    void setOn(bool on);
    inline bool isOnMainThread() { return Detail::t_mainThread; }
    // isOn() on the main thread
    inline bool isOnHere() { return Detail::s_on && Detail::t_mainThread; }

    // the verification mode: the fast paths compute the v1.0 answer too
    inline bool isVerifying() { return Detail::s_verify; }
    void setVerifying(bool verify);
    // a fast answer was compared with the v1.0 answer; a disagreement is counted and (the first 20) logged with `what`
    void noteVerify(bool agreed, const char *what);
    uint64_t getVerifyChecks();
    uint64_t getVerifyMismatches();
    void resetVerifyCounts();

    // a count of the objects the alter scheduler altered (AlterScheduler::alterSingleObject, both paths)
    inline void noteObjectAltered() { ++Detail::s_objectsAltered; }
    inline uint64_t getObjectsAltered() { return Detail::s_objectsAltered; }

    // the census of the measurement (SWG_W34_01_CENSUS=1 with SWG_W34_01_STATS): the alters of each class per frame and what they asked for (0 = again next frame,
    // 1 = later, 2 = keepNoAlter, 3 = kill); the statistics line is followed by a "census per frame:" line
    inline bool isCensusOn() { return Detail::s_census; }
    void noteCensus(const char *className, int resultKind);

    // ---- measurement (no behaviour) ----
    // reads SWG_W34_01_STATS=<seconds> (the statistics lines), SWG_W34_01_ALTERNATE=1 (flip the switch every window) and SWG_W34_01_VERIFY=1 (setVerifying);
    // for fastObjectWork: SWG_W35_01_ALTERNATE=1 (flip fastObjectWork every window, off first; only when it is on in the configuration), SWG_W35_01_COUNTS=1 (a "work
    // per frame:" line after every statistics line) and SWG_W35_01_VERIFY=1 (setObjectWorkVerifying).  The statistics line ends with ", fastObjectWork <0|1>".
    void installMeasurementFromEnvironment();
    inline bool isMeasuring() { return Detail::s_measuring; }
    // ClientWorld::update: around the alter pass, and once at the end of every frame (writes the line when the window is over; flips the switch with ALTERNATE)
    void beginAlterPass();
    void endAlterPass();
    void endFrame();
}

#endif
