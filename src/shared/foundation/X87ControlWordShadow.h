// X87ControlWordShadow.h -- [ClientImprovements] fastFpuControl, the exact shadow of the main thread's x87 control word.
//
//
// The reconstruction models the original's x87 precision in software (X87::Rounder, X87Precision.h): every Rounder reads the control word, and in a space scene
// the collision code constructs one per triangle test, so the fnstcw call is a measurable share of the main thread's time.  With fastFpuControl on, X87::controlWord
// returns the main thread's word from a shadow (X87::shadow in X87Precision.h) that this module keeps EXACT:
//   * resync(): the hardware word is read again -- at the start of every frame (Os::update, after FloatingPointUnit::update) and after the message pump (the
//     window procedures of other modules run in it);
//   * every writer in the exe's code updates the shadow after it changed the word (FloatingPointUnit::setHardwareControlWord, the terrain generator's
//     precision guard: X87::shadow::noteControlWordChanged);
//   * a DLL loaded or unloaded on the main thread (its C runtime start-up may set the word: s207_r.dll's does) switches the shadow off until the next resync
//     (LdrRegisterDllNotification);
//   * FloatingPointUnit::setHardwareControlWord leaves out an fldcw of the word already in force (skipRedundantSet).
// Off (the key off, [ClientImprovements] enabled=0, or never installed): every read is the hardware read and every set is made.
// Verify mode (SWG_W34_04_VERIFY=1, test support): the shadow is kept exactly as in fast mode but NOT used; every hardware read of the main thread is compared
// with it.  Zero mismatches over a run prove that the fast mode would have read the same word at every read of that run.
// On x64 the word is a software word (X87Precision.h) that X87::controlWord reads directly -- the shadow is the value there.  This
// module still runs on x64 (the shadow follows the software word, skipRedundantSet / the statistics count FloatingPointUnit's sets), but neither mode changes a
// read: verify mode compares nothing (0 reads) and fast mode has nothing to save.
#ifndef SWG_SHARED_FOUNDATION_X87CONTROLWORDSHADOW_H
#define SWG_SHARED_FOUNDATION_X87CONTROLWORDSHADOW_H

#include <cstdint>

namespace X87ControlWordShadow
{
    enum Mode
    {
        M_off,      // hardware reads, every set made
        M_fast,     // the shadow is used (fastFpuControl)
        M_verify    // the shadow is kept and compared with every hardware read, not used
    };

    // the calling thread (the main thread) gets the shadow; M_fast / M_verify register the DLL notification once.  M_off removes everything.
    void install(Mode mode);
    void remove();
    Mode getMode();

    // the A/B switch of the measurement (SWG_W34_04_ALTERNATE): M_fast <-> M_off between two frames; the shadow of M_fast is re-read
    void setFastForMeasurement(bool fast);

    // re-read the calling thread's word (only the installing thread; nothing happens on another one or when off)
    void resync();

    // FloatingPointUnit::setHardwareControlWord: true when the fldcw can be left out because `controlWord` is the word in force (fast mode, the main
    // thread, the shadow valid and equal to it, and an fnstcw confirms the hardware holds it: a restore after an untold change is always made);
    // counts the sets for the statistics either way
    bool skipRedundantSet(uint16_t controlWord);
    // after the fldcw: the shadow follows
    void noteSet();

    struct Statistics
    {
        unsigned long long resyncs;
        unsigned long long invalidations;       // DLL loads / unloads on the main thread
        unsigned long long setsMade;
        unsigned long long setsSkipped;         // fast mode: left out (the word was in force)
        unsigned long long setsRedundant;       // off / verify: made although the word was in force (what fast mode would leave out)
        unsigned long long setsStale;           // fast / verify: the shadow held the word being set but the hardware had another (an untold change): made
        unsigned long long verifiedReads;       // verify mode: the main thread's hardware reads compared
        unsigned long long mismatches;          // verify mode: reads where the shadow differed (must be 0)
        unsigned mismatchSites;
        void *mismatchSite[8];
    };
    Statistics getStatistics();
}

#endif
