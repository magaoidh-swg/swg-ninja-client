// Ab3dScenarios.h -- the 3D scenarios of the back-end harness (AbHarness.h): what Miles 6.5e's 3D providers mix for each case, measured the same
// way on every back end.
//
// One pass opens the named provider ("Miles Fast 2D Positional Audio", the client's default, or "Dolby Surround") and a listener at the origin
// looking along +z with +y up (Audio::alter passes frame K and frame J), sets the rolloff factor 0 (Audio's provider selection), and plays
// mono 16-bit 22050 Hz test signals as 3D samples with the calls the client makes (Audio::startSample: set file, volume, effects 0
// occlusion, obstruction, playback rate, loop count, position, velocity 0, distances, start).  A silent looping 2D voice keeps the output running
// throughout, as the game's ambience does.  Every position, volume and distance is a value with an exact float (dyadic fractions or literals), so
// every build passes the same bits.
//
// Rows (id = <prefix>_<group> ...; prefix "d3" for Fast 2D, "d3dolby" for Dolby Surround):
//   pan       DC 16384 at distance <= 7 around the listener (azimuth sweep, elevations, the points next to +-90 degrees and straight behind)
//   orient    the listener turned, rolled, pitched, scaled, moved far from the origin
//   dist      AIL_set_3D_sample_distances / AIL_set_3D_rolloff_factor: the max distance mute, the rolloff law
//   vol       AIL_set_3D_sample_volume (a sweep at full right, the centre, out-of-range values)
//   obst      AIL_set_3D_sample_obstruction, alone and combined with volume and rolloff
//   input     the input value (rounding, clipping) at the centre, full right and a side position
//   occl      AIL_set_3D_sample_occlusion: DC levels, impulse responses of a looping impulse train (PCM, aligned at the peak), step responses
//             (one shots), at other playback rates, with obstruction
//   occlen    one shots and loops of a ramp with the occlusion filter on: which source frames an occluded voice plays (block processing)
//   rate      one shots of a ramp at playback rates, volumes and loop counts (the resampler of a 3D voice)
//   offset    AIL_set_3D_sample_offset before / after the start, read back
//   state     a 3D handle through its life (status, offsets, the end-of-sample callbacks)
//   mix       3D voices summed with each other and with a 2D voice (accumulation, clipping)
//   mp3s      the game's MP3 files as 2D samples (AIL_set_named_sample_file ".mp3"): the ms total / position answers, the sounding length
// Steady rows compare the modes (left, right); rows with PCM carry "fnv=<FNV-1a> n=<frames>" in their text (MP3 rows are compared within a bound).
#ifndef SWG_TESTS_AUDIOBACKEND_AB3DSCENARIOS_H
#define SWG_TESTS_AUDIOBACKEND_AB3DSCENARIOS_H

#include "AbHarness.h"
#include "AbScenarios.h"

#include <string>
#include <vector>

namespace Ab3dScenarios
{
    struct Options
    {
        std::string provider = "Miles Fast 2D Positional Audio";
        std::string prefix = "d3";
        bool pan = true, orient = true, dist = true, vol = true, obst = true, input = true, occl = true, occlen = true, rate = true, offset = true, state = true, mix = true;
        bool mp3 = true;
        bool coarse = false;              // fewer points per group (the Dolby Surround pass)
        std::vector<AbScenarios::GameFile> mp3Files;
    };

    // Options that run one group only: every group off but `group` (false when it is not a group name)
    bool only(Options &options, const std::string &group);

    // the game MP3 files the mp3s rows play (logical TreeFile names), and those whose answers alone are asked (other tag sizes); the callers
    // load both lists into Options::mp3Files
    std::vector<std::string> mp3FileNames();
    std::vector<std::string> mp3TotalFileNames();

    // AIL_startup ran and `driver` is open (22050 / 16 / 2).  Opens the provider and a listener, runs the groups, closes them.  False when the
    // provider is not listed or does not open.
    bool run(AbHarness::Runner &runner, const Options &options, std::vector<AbHarness::Row> &rows);

    // One period of a periodic steady capture (interleaved stereo), starting `lead` frames before the largest |value| of `channel` in the first
    // period: the same frames whatever the window's phase.
    std::vector<int16_t> alignedPeriod(const std::vector<int16_t> &pcm, int channel, size_t period, size_t lead);

    // The 3D one-shot helpers
    struct Voice3d
    {
        // Miles keeps the pointer AIL_set_3D_sample_file gets (it copies nothing): the image must outlive the voice.  `data`, when set, is used
        // instead of `image` (a caller's image that outlives the voice).
        std::vector<uint8_t> image;
        const uint8_t *data = nullptr;
        float volume = 1.0f;
        int rate = 22050;
        float position[3] = { 0.0f, 0.0f, 1.0f };
        float maxDistance = 8.0f, minDistance = 2.0f;
        int loops = 1;                    // AIL_set_3D_sample_loop_count (0 = for ever)
        float occlusion = 0.0f, obstruction = 0.0f;
    };
    H3DSAMPLE start3d(const MilesApi *api, HPROVIDER provider, const Voice3d &voice, Miles3DSampleCallback eos);
    HPROVIDER findProvider(const MilesApi *api, const std::string &name);
}

#endif
