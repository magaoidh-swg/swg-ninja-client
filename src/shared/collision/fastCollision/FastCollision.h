// FastCollision.h -- [ClientImprovements] fastCollision: cheaper segment tests against the triangles of static meshes.
//
// The switch the fast path tests, the verification mode and the measurement.  With the switch off (the library default; ShaderPrimitiveSetTemplate::install
// turns it on from the configuration, [ClientImprovements] enabled && fastCollision) the mesh collision code runs its original loops.  With it on, the triangle loops
// of ShaderPrimitiveSetTemplate's collision data (SimpleCollisionData::collide, BucketedCollisionData::collide) test only the triangles a
// conservative bounding volume tree (TriangleCandidateTree.h) cannot rule out, in the original's order, with the original's exact triangle test: the same hit
// object, point and normal, bit for bit.
//
// Verification (SWG_W35_02_VERIFY=1): every fast collide also runs the original loop first and compares the two results byte for byte (a disagreement is counted,
// logged, and the original loop's result is kept).  Measurement (SWG_W35_02_STATS=<seconds>): ClientWorld::collide is timed and a "statistics:" line is written every
// <seconds>; SWG_W35_02_ALTERNATE=1 flips the switch at every window (off first: an A/B comparison inside one run); SWG_W35_02_CENSUS=1 adds the primitives that
// cost the most triangle tests.  Recording (SWG_W35_02_RECORD=<file>): the inputs of every mesh primitive collide are written to <file> for the differential test
// against the original code (tests/w35_02).  Without the variables every hook is one test of a bool.
#ifndef SWG_SHARED_COLLISION_FASTCOLLISION_FASTCOLLISION_H
#define SWG_SHARED_COLLISION_FASTCOLLISION_FASTCOLLISION_H

#include <cstddef>
#include <cstdint>

class ConfigFile;

namespace FastCollision
{
    namespace Detail
    {
        extern bool s_on;
        extern bool s_verify;
        extern bool s_measuring;
        extern bool s_census;
        extern bool s_recording;
        extern thread_local bool t_mainThread;
    }

    // ---- the switch ----
    // [ClientImprovements] enabled && fastCollision (default 1), through the shared reader
    bool readSetting(const ConfigFile &config);
    // reads the key, sets the switch (the calling thread becomes the thread the fast path runs on), reads the measurement variables and logs the result once
    void configure(const ConfigFile &config);
    // the switch (default off: the original code); setOn also marks the calling thread as the one the fast path runs on (the collision queries' thread)
    void setOn(bool on);
    inline bool isOn() { return Detail::s_on; }
    // isOn() on the thread that turned it on: the lazily built trees are only built and used there
    inline bool isOnHere() { return Detail::s_on && Detail::t_mainThread; }

    // ---- the trees' memory: a tree is only built while the total stays under the budget (the original loops serve the rest) ----
    inline constexpr size_t cms_memoryBudget = 32u * 1024u * 1024u;
    // a primitive's tree is built at its cms_buildAfterCollides-th fast collide (the ones before run the original loop): a mesh tested once or twice -- one cursor
    // pick -- costs no tree
    inline constexpr int cms_buildAfterCollides = 4;
    bool reserveTreeMemory(size_t bytes);
    void releaseTreeMemory(size_t bytes);
    size_t getTreeMemory();
    void noteTreeBuilt(int triangles, int alwaysTested);
    // the time a build took (measured while isMeasuring())
    void noteTreeBuildTime(double milliseconds);
    uint64_t getTreesBuilt();

    // ---- verification ----
    inline bool isVerifying() { return Detail::s_verify; }
    void setVerifying(bool verify);
    // a fast result was compared with the original loop's result; a disagreement is counted and (the first 20) logged with `what`
    void noteVerify(bool agreed, const char *what);
    uint64_t getVerifyChecks();
    uint64_t getVerifyMismatches();
    void resetVerifyCounts();

    // ---- measurement (no behaviour) ----
    inline bool isMeasuring() { return Detail::s_measuring; }
    // reads SWG_W35_02_STATS / _ALTERNATE / _CENSUS / _VERIFY / _RECORD (configure calls it)
    void installMeasurementFromEnvironment();
    // ClientWorld::collide: around the query (timed while measuring)
    void beginWorldCollide();
    void endWorldCollide();
    // ClientWorld::update, once per frame: writes the line when the window is over (flips the switch with ALTERNATE)
    void endFrame();
    // one collision data test that got past its extent: `looped` triangles the original loop tests, `tested` the exact tests run (equal on the original path)
    void notePrimitiveCollide(const void *primitive, const char *label, int triangles, uint64_t looped, uint64_t tested, bool hit);

    // ---- recording (test support): the inputs of a primitive collide, for the differential test against the original code ----
    inline bool isRecording() { return Detail::s_recording; }
    // one line: mesh name, primitive index, start, end (the float bits), quality, type, ignore-parameters flag
    void recordPrimitiveCollide(const char *meshName, int primitiveIndex, const float start[3], const float end[3], int quality, int type, bool ignoreParameters);
    // the number of calls recorded so far (the file is capped at cms_recordLimit lines)
    inline constexpr uint64_t cms_recordLimit = 200000;
    uint64_t getRecordedCalls();
}

#endif
