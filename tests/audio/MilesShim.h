// MilesShim.h -- TEST-ONLY recording implementation of the Miles table (MilesApi).
//
// Every AIL_* call appends one line to the call log: "name(arg,arg,...)" with integers in decimal, handles in hex and floats as
// their raw IEEE bit pattern ("f:3f800000") so logs can be compared bit for bit (float tolerance is therefore never needed).
// Two modes:
//   * fake    : self-contained deterministic Miles (sequential handles, 3 providers, a fixed sample length), the mode of the
//               unit tests;
//   * forward : after logging, the call is forwarded to a real Mss32.dll (the real driver needs an audio device).
#ifndef SWG_TESTS_AUDIO_MILESSHIM_H
#define SWG_TESTS_AUDIO_MILESSHIM_H

#include "Miles.h"

#include <string>
#include <vector>

namespace MilesShim
{
    struct Config
    {
        Config();
        std::vector<std::string> providers;     // names returned by AIL_enumerate_3D_providers (handles 0x500, 0x501, ...)
        std::vector<int> providerOpenError;     // per provider: value AIL_open_3D_provider returns (0 == success)
        bool failOpenDigitalDriver;             // AIL_open_digital_driver returns 0
        int  totalMs;                           // AIL_sample_ms_position / stream total
        int  mixerChannels;                     // AIL_get_preference(1)
        uint32_t fileTypeResult;                // AIL_file_type
        int  setNamedSampleFileResult;          // AIL_set_named_sample_file result
        int  set3DSampleFileResult;             // AIL_set_3D_sample_file result
        int  room3dType;                        // AIL_3D_room_type result
        bool openStreamFails;                   // AIL_open_stream returns 0
    };

    void reset(const Config &config);
    const MilesApi *api();                      // the table (fake mode)
    std::vector<std::string> &log();            // call log
    void clearLog();
    std::string joinedLog();

    // Raw entry points (stdcall) for patching the ORIGINAL image's import slots, keyed by the decorated import name
    // (e.g. "_AIL_set_3D_position@16").  Returns nullptr for unknown names.
    const void *lookupImport(const char *decoratedName);
    int importCount();
    const char *importName(int index);

    // Drive Miles callbacks the way the real library does when a sample finishes
    void finishSample(HSAMPLE handle);
    void finish3DSample(H3DSAMPLE handle);
    void finishStream(HSTREAM handle);
    // Callbacks the code under test registered (for tests that emulate Miles file IO)
    MilesFileOpenCallback  fileOpen();
    MilesFileCloseCallback fileClose();
    MilesFileSeekCallback  fileSeek();
    MilesFileReadCallback  fileRead();

    // sample position emulation: AIL_sample_ms_position returns (totalMs, positionMs); the test sets the position
    void setPositionMs(int milliseconds);
}

#endif
