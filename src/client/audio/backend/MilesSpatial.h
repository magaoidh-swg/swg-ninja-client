// MilesSpatial.h -- the 3D laws of the Miles replacement back end: the levels that Miles 6.5e's
// "Miles Fast 2D Positional Audio" provider (the client's default 3D provider, Audio::selectProvider) gives a 3D sample per output
// channel, and the low-pass filter of AIL_set_3D_sample_occlusion.
//
// The Fast 2D law (all measured; the steady law reproduces every one of the 404 recorded Fast 2D rows exactly):
//   A 3D sample is a 2D voice of the same mixer (MilesMixer.h: resampler, gain stage, accumulator) whose two channel levels come from:
//   direction  d = source - listener position (double precision: a float distance would play the (4.8, 0, 6.4) source at max distance 8)
//   lateral    right = normalise(up x forward) (left-handed: forward +z, up +y -> right +x); s = d . right / |d| (0 when |d| = 0)
//   angle      t = asin(|s|) / 90 degrees (0 straight ahead / behind / above, 1 at the side), linear in the lateral angle
//   front      (d . forward >= 0, the sides included): near = 0.5 + t / 2, far = 0.5 - t / 2
//   behind     (d . forward < 0): far = 0.375 (1 - t), near = 0.75 - far (a step at +-90 degrees: (0, 1) at the side, (0, 0.75) just behind)
//              near is the right channel when s >= 0
//   volume     v' = clamp(v, 0, 1) ^ (5/3)                  (AIL_set_3D_sample_volume; 1.25 and 2 play as 1, -0.5 as 0)
//   obstruct.  x (1 - o)                                    (AIL_set_3D_sample_obstruction)
//   distance   |d| > max(max distance, min distance): 0 (the voice keeps playing, silent); rolloff 0 (the client's) or |d| <= min: 1;
//              otherwise min / (min + rolloff (|d| - min)) (AIL_set_3D_rolloff_factor, AIL_set_3D_sample_distances)
//   level      pan x v' x (1 - o) x distance gain, per channel, then the 2D gain stage: g = round(2048 * level)
//   Not imported by the client: cones, Doppler (its velocities are always 0), so neither exists here.
//
// The occlusion filter (fitted; within a bound, not exact -- see OcclusionFilter):
//   a second-order low-pass on the voice's SOURCE frames (before the resampler: at 11025 / 44100 Hz the response is the 22050 Hz one at the source
//   rate), numerator (1, 2, 1), Q = 1/sqrt(2), cut-off f0 = 22050 (0.005 + (1 - o) / 2) Hz (bypassed when f0 >= 11025 Hz, o <= 0.01:
//   o = 0.001 plays unfiltered), integer samples with the feedback floored (the stalls and DC errors Miles shows: -7 after an impulse, 16232 for DC 16384 at
//   0.95).  Its state belongs to the 3D handle and survives AIL_set_3D_sample_file / AIL_start_3D_sample / a release and re-allocation (measured:
//   a new voice on the reused handle starts from the previous voice's last output).
//   Not reproduced (UNIMPLEMENTED once, MilesReplacement.cpp): Miles processes an occluded voice in blocks and skips source frames between them
//   (measured on its waveOut path: a 4000-frame one shot plays source frames [0, 1024), [2096, 3120), [3168, 4000), 2880 in all; a looping
//   2205-frame voice repeats every 2096 source frames); the pattern follows Miles' mixer fragments, which differ on the DirectSound path the
//   client uses.  The replacement plays every frame through the filter.
#ifndef SWG_CLIENT_AUDIO_BACKEND_MILESSPATIAL_H
#define SWG_CLIENT_AUDIO_BACKEND_MILESSPATIAL_H

#include <cstdint>

namespace MilesBackend
{
    struct Listener3d
    {
        float position[3] = { 0.0f, 0.0f, 0.0f };
        float forward[3] = { 0.0f, 0.0f, 1.0f };
        float up[3] = { 0.0f, 1.0f, 0.0f };
    };

    struct Emitter3d
    {
        float position[3] = { 0.0f, 0.0f, 0.0f };
        float volume = 1.0f;
        float obstruction = 0.0f;
        float minDistance = 1.0f;
        float maxDistance = 1.0f;
        float rolloff = 0.0f;              // the provider's (AIL_set_3D_rolloff_factor)
    };

    struct ChannelLevels
    {
        double left = 0.0;
        double right = 0.0;
    };

    // The per-channel levels of a 3D sample under the Fast 2D law (before the 2D gain stage)
    ChannelLevels fast2dLevels(const Listener3d &listener, const Emitter3d &emitter);
    // The pan alone (near / far by the lateral angle, the rear step), for a direction in world space
    ChannelLevels fast2dPan(const Listener3d &listener, const double direction[3]);
    // The 2D gain stage's integer for a level: round(2048 * level), ties to even (as VoiceMixer::gainOf)
    int32_t levelToGain(double level);

    // The occlusion low-pass of one 3D handle (see above)
    class OcclusionFilter
    {
    public:
        OcclusionFilter()
        {
            clearState();
            setOcclusion(0.0f);
        }
        // the coefficients for an occlusion amount (AIL_set_3D_sample_occlusion); the state is kept
        void setOcclusion(float occlusion);
        bool active() const { return m_active; }
        // one source frame (`channels` samples, 1 or 2) filtered in place
        void process(int16_t *frame, int channels);
        void clearState();
        // the coefficients (unit tests): b0 (b1 = 2 b0, b2 = b0), a1, a2 of y = b0 x0 + b1 x1 + b2 x2 - a1 y1 - a2 y2
        double b0() const { return m_b0; }
        double a1() const { return m_a1; }
        double a2() const { return m_a2; }
        static double cutoffHz(float occlusion);

    private:
        bool m_active;
        double m_b0, m_a1, m_a2;
        int32_t m_x1[2], m_x2[2], m_y1[2], m_y2[2];
    };
}

#endif
