// MilesCapture.h -- records what Miles actually mixes: a virtual waveOut device behind the real Mss32.dll (x86 only).
//
// How it works (facts from the machine code of the shipped Mss32.dll 6.5e, image base 0x21100000):
//   * the software mixer writes its output either into DirectSound (DSOUND.DLL, loaded at run time) or through WINMM's waveOut
//     functions, which Mss32.dll imports statically (IAT 0x21141194..0x211411b0: waveOutClose, Write, Reset, GetDevCapsA,
//     UnprepareHeader, Open, GetID, PrepareHeader);
//   * preference 15 (table 0x21156610 + 15 * 4, default 0) selects waveOut: every waveOut call is guarded by it;
//   * AIL_open_digital_driver (0x21113550) with flags bit 0 clear sets preference 15 to 0, tries DirectSound and falls back to
//     preference 15 = 1 (waveOut) when that fails or is emulated; with bit 0 set it uses the preference as it is;
//   * the mixer polls WHDR_DONE in each WAVEHDR's dwFlags to refill a fragment.
// install() replaces those eight IAT entries of the loaded Mss32.dll with a virtual device that consumes the fragments at the
// device sample rate (a real time clock, like a sound card) and appends every fragment to the capture.  wrap() returns a table
// whose AIL_open_digital_driver sets preference 15 to 1 and passes flags | 1, so Miles opens the virtual device.  Nothing is
// played on the machine's sound card.  3D providers that render through DirectSound3D buffers (the EAX / DS3D providers) bypass
// the software mixer and are not captured; "Miles Fast 2D Positional Audio" (msssoft.m3d, the client's default) and "Dolby
// Surround" mix through it and are.
//
// Switching it on in the client: environment SWG_MILES_CAPTURE=<file.wav> ("%p" = process id); Miles::loadLibrary installs it,
// the WAV file grows while the client runs and is finalised by Miles::unloadLibrary (and at process exit).
#ifndef SWG_CLIENT_AUDIO_MILESCAPTURE_H
#define SWG_CLIENT_AUDIO_MILESCAPTURE_H

#include "Miles.h"

#include <cstdint>
#include <string>
#include <vector>

namespace MilesCapture
{
    const char *environmentVariable();        // "SWG_MILES_CAPTURE"
    enum { WAVEOUT_PREFERENCE = 15 };         // Mss32.dll 6.5e preference index that selects waveOut output

    struct Format
    {
        uint32_t rate;
        uint16_t bits;
        uint16_t channels;
    };

    struct Statistics
    {
        uint32_t opens;               // waveOutOpen calls that opened the device (format queries excluded)
        uint32_t queries;             // WAVE_FORMAT_QUERY calls
        uint32_t openFlags;           // fdwOpen of the last open (callback type)
        uint32_t buffersWritten;      // waveOutWrite calls
        uint32_t fragmentBytes;       // dwBufferLength of the last written fragment
        uint32_t underruns;           // fragments that arrived after the device had played everything queued
        uint32_t resets;
        uint32_t headers;             // distinct WAVEHDRs Miles wrote (its fragment ring)
        uint32_t maxQueued;           // most fragments waiting for the device at once
        uint64_t bytesWritten;
        uint64_t bytesDropped;        // frames still in the device when waveOutReset dropped them (removed from the capture)
        uint64_t idleFrames;          // silence added for the time Miles did not write (it stops a moment after its last voice ends)
    };

    // Fill the time in which Miles writes nothing with silence (default true: the capture's timeline is the wall clock's).
    void setFillIdle(bool fill);

    // Elastic device (default true): it never plays the last frames of the last fragment it holds, so when Miles' mixer thread
    // is late (a loaded machine) the device waits instead of running dry; Miles then never sees every fragment done and never
    // restarts the device for it.  False: a real card's behaviour (it runs dry, Miles restarts it, the capture has the glitch).
    void setElastic(bool elastic);

    // The device's own buffer in frames (default 256): a written fragment is done when it fits.  Small values behave like a
    // classic driver (done when played), large ones like a deep buffer; Miles resets the device when it finds every fragment
    // done (starvation), so the buffer must stay below its fragment size.
    void setDeviceFrames(uint32_t frames);

    // Patch the waveOut imports of the loaded Miles module (the HMODULE of Mss32.dll).  False (with `error`) when this build
    // cannot (not x86) or the module does not import the waveOut functions.  Idempotent.
    bool install(void *milesModule, std::string *error);
    // Restore the original imports (the device must be closed).
    void uninstall();
    bool isInstalled();

    // A table equal to `inner` except that AIL_open_digital_driver forces waveOut output (see above).  `inner` must outlive it.
    const MilesApi *wrap(const MilesApi *inner);

    // Stream the captured PCM into a WAV file as well (nullptr / "" stops); the header is completed by closeFile / uninstall.
    bool openFile(const char *path);
    void closeFile();

    // Keep the captured PCM in memory for frames16 (default true; the client's environment switch turns it off and only streams
    // the file).
    void setMemoryCapture(bool keep);

    // Pace the device by the real time clock (default true).  False completes every fragment as soon as it is written (the mixer
    // then runs as fast as its service thread asks for data; levels and pan stay exact, timing does not).
    void setRealTime(bool realTime);

    bool isDeviceOpen();
    Format format();
    Statistics statistics();
    // device events since the last open ("<ms since open> underrun|reset written=<frames> played=<frames>"), at most 1000
    std::vector<std::string> events();
    // milliseconds since the device opened (the clock of events())
    double deviceMilliseconds();

    // Captured PCM (interleaved, the device format; 16 bit samples for the client's 22050 Hz / 16 bit / stereo driver).
    uint64_t frameCount();                             // frames captured since the last clear
    std::vector<int16_t> frames16(uint64_t firstFrame, uint64_t count);
    void clear();
}

#endif
