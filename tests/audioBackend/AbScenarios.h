// AbScenarios.h -- the 2D scenario list of the back-end harness (AbHarness.h): what Miles 6.5e mixes for each case, measured the same way on every
// back end.
//
// Rows (id prefix):
//   pref_      AIL_get_preference(i) after AIL_startup (the defaults table)
//   info_      AIL_set_redist_directory, AIL_file_type, AIL_WAV_info
//   state_     status / levels / rates / positions of a 2D handle through its life (allocate, init, set file, start, done, stop, end, release)
//   rs_        one shots at a playback rate: a mono ramp (right channel) or mono alternating signal (right) with a DC marker voice (left) at the same
//              rate, both started under AIL_lock; a stereo voice (left = ramp, right = alternating): the resampler
//   rsv_       the alternating signal at volume 0.5 / 0.1 (the order of interpolation and gain)
//   loop_      loop counts / blocks at playback rates other than the output rate, and stereo loop blocks
//   sum_       steady windows of two or three looping voices (accumulation, rounding of the shift, clipping)
//   st_        steady windows of a stereo sample at channel levels
//   stream_    streams through the client file callbacks: the open-time file I/O, PCM ramps, loops, rates, levels, MP3 (game files)
//   mp3s_      an MP3 2D sample (AIL_set_named_sample_file ".mp3")
// Every row with PCM carries "fnv=<FNV-1a of the PCM> n=<frames>" in its extra text, so a row is equal only when the PCM is.  MP3 rows (`mp3` in
// the id) are meant to be compared within a bound, every other row exactly.
#ifndef SWG_TESTS_AUDIOBACKEND_ABSCENARIOS_H
#define SWG_TESTS_AUDIOBACKEND_ABSCENARIOS_H

#include "AbHarness.h"

#include <string>
#include <vector>

namespace AbScenarios
{
    struct GameFile { std::string name; std::vector<uint8_t> bytes; };

    struct Options
    {
        bool resampler = true;
        bool loops = true;
        bool sums = true;
        bool stereo = true;
        bool streams = true;
        bool mp3 = true;
        bool state = true;
        std::vector<GameFile> mp3Files;     // the game MP3 files the mp3 rows use (from the install; missing ones are skipped)
    };

    // the game MP3 files the rows play (logical TreeFile names)
    std::vector<std::string> mp3FileNames();

    // AIL_startup must have run; `driver` open (22050 / 16 / 2).  Preference rows are read before anything else.
    void run(AbHarness::Runner &runner, const Options &options, std::vector<AbHarness::Row> &rows);

    // FNV-1a over the PCM bytes
    uint32_t pcmHash(const std::vector<int16_t> &pcm);
    // signal-to-noise ratio (dB) of `test` against `reference` (interleaved stereo) over their common frames after the best alignment within
    // +-maxShift frames; `shift` receives the alignment (test frame = reference frame + shift)
    double snrDb(const std::vector<int16_t> &reference, const std::vector<int16_t> &test, int maxShift, int &shift);
}

#endif
