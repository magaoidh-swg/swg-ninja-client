// MilesTrace.h -- a recording layer over the Miles table (MilesApi): every AIL_ call the client makes, with its arguments and
// results, and every call Miles makes back into the client (end-of-sample callbacks, the file callbacks), one line each.
//
// Switching it on
//   * environment SWG_MILES_TRACE=<file>: Miles::loadLibrary wraps the table it bound (the real Mss32.dll) before it installs it,
//     Miles::unloadLibrary closes the file.  "%p" in the name is replaced by the process id.
//   * MilesTrace::begin(inner, path) for any table (tests: the recording shim), MilesTrace::end() closes it.
//   Off (the default) nothing changes: Miles::api() is the bound table itself, no call goes through this file.
//
// Line format (UTF-8 text, one call per line, '#' lines are comments):
//     <sequence> TAB <milliseconds since begin> TAB <thread> TAB <call>
//   thread  "m" for the thread that called begin (the client's main thread), "t1", "t2", ... for the others in order of appearance
//   call    AIL_name(arg, arg, ...)[ = result][ out=value ...]          an AIL_ call, written when it RETURNS
//           cb:name(arg, ...)[ = result][ during=AIL_name]                a call from Miles into the client, written when it is made;
//                                                                        "during" names the AIL_ call of the same thread it is nested in
//   handles are labels, not pointers: D1 (digital driver), P1.. (3D providers, in enumeration order), L1.. (3D listeners),
//           S1.. (2D samples), T1.. (3D samples), M1.. (streams), F<n> (the client's own file handle numbers); a handle the trace
//           has not seen is written as 0x<hex>, the null handle as 0.  A released handle's label is never reused.
//   floats  printf %.9g (round-trips every float exactly; -0, inf and nan are written as such)
//   strings "quoted" (a NUL pointer is written as null)
//   memory  sample file images are written as {wav fmt=<tag> ch=<n> rate=<hz> bits=<n> data=<bytes> len=<bytes> fnv=<hash>} (or
//           {data len=.. fnv=..} when it is not a RIFF WAVE image); fnv is the 32 bit FNV-1a hash of the image
// At end() the per-function call counts are appended as "# count <name> <n>" lines.
#ifndef SWG_CLIENT_AUDIO_MILESTRACE_H
#define SWG_CLIENT_AUDIO_MILESTRACE_H

#include "Miles.h"

#include <cstdint>

namespace MilesTrace
{
    // "SWG_MILES_TRACE"
    const char *environmentVariable();

    // Opens `path` (truncated) and returns a table that records every call before (or after) forwarding it to `inner`.  `inner`
    // stays owned by the caller and must outlive the trace.  A trace that is already running is ended first.  Returns nullptr
    // (and records nothing) when the file cannot be created or `inner` is null.
    const MilesApi *begin(const MilesApi *inner, const char *path);

    // Writes the call counts, flushes and closes the file.  The table returned by begin keeps forwarding to its inner table
    // (without recording) until the next begin, so a late call from another thread is harmless.
    void end();

    bool isActive();
    const MilesApi *table();                  // the recording table (valid after the first begin)
    const MilesApi *inner();                  // the table it forwards to
    uint64_t lineCount();                     // lines written by the current / last trace
    void flush();
}

#endif
