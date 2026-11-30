// GroundLoadWork.h -- the switch of [ClientImprovements] fastGroundLoad for the shared libraries, and the worker threads its
// improvements share.
//
//
// The client's FastGroundLoad::install (src/client/game/fastGroundLoad, from Game::install) reads [ClientImprovements] fastGroundLoad and calls setOn.  A shared
// library whose v1.0 code a part of the improvement replaces asks isOn(); with the key off (the default of this switch, and of every program that does not
// install it: the tools, the tests) every such function runs its v1.0 code.
//
// parallelFor runs the items of one job on the pool's threads and on the calling thread.  The pool ("GroundLoadWorker", normal priority, the processors minus
// two, at most 4) is made at the first job and lives until the process ends.  Each worker runs a job's items with the CALLING thread's x87 control word and
// SSE control register (fnstcw / fldcw, stmxcsr / ldmxcsr): the reconstruction's arithmetic replays the original's x87 precision by reading the control word
// (X87::Rounder, src/shared/foundation/X87Precision.h), and the client's main thread runs at the retail 24 bit precision while a new thread starts at 53, so
// an item computes on a worker exactly what it computes on the calling thread.  Items must not touch state another item writes; an exception of an item is
// rethrown by parallelFor once every item has finished (the first one thrown).
#ifndef SWG_SHARED_GROUNDLOADWORK_GROUNDLOADWORK_H
#define SWG_SHARED_GROUNDLOADWORK_GROUNDLOADWORK_H

#include <cstdint>
#include <functional>

namespace GroundLoadWork
{
    // [ClientImprovements] fastGroundLoad (FastGroundLoad::install); off by default
    void setOn(bool on);
    bool isOn();

    // the number of pool threads a job can use (the calling thread runs items too); 0 when the pool could not be made
    int getNumberOfWorkers();
    // test support: the number of pool threads (1 .. 16) before the first job; 0 = automatic (the processors minus two, 1 .. 4)
    void setNumberOfWorkersForTesting(int workers);

    // body(i) for every i in [0, count), on the pool's threads and the calling thread; returns when every item has run.  A job begun while another one runs
    // (another thread, or an item of a job) runs its items on the calling thread alone.
    void parallelFor(int count, const std::function<void(int)> &body);

    // the x87 control word and the SSE control / status register of the calling thread, and their application (what a worker does around a job's items)
    struct FpuState
    {
        unsigned short x87ControlWord = 0;
        unsigned int mxcsr = 0;
    };
    FpuState captureFpuState();
    void applyFpuState(const FpuState &state);

    struct Statistics
    {
        uint64_t jobs = 0;               // parallelFor calls that used the pool
        uint64_t serialJobs = 0;         // ... that ran on the calling thread alone (nested, or no pool)
        uint64_t items = 0;
        uint64_t itemsOnWorkers = 0;     // items a pool thread ran
        uint64_t fpuMismatches = 0;      // test support: a worker's x87 / SSE state after applyFpuState differed from the job's (never expected)
    };
    Statistics getStatistics();
}

#endif
