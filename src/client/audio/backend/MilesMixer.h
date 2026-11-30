// MilesMixer.h -- the integer 2D mixer of the Miles replacement back end: the resampler, the gain stage and the accumulator of Miles 6.5e,
// as measured on the client install's Mss32.dll.
//
// The laws (output rate R_out = the driver's 22050 Hz; levels as AIL_set_sample_volume_levels stores them):
//   gain       g = round(2048 * level) per channel (to nearest, ties to even: not measured at exact ties)
//   step       S = round(rate * 65536 / R_out)  (16.16; rate = the voice's playback rate)
//   copy       |S - 65536| <= preference 0 (DIG_RESAMPLING_TOLERANCE, 131): frame for frame, S = 1        contribution x[k] * g
//   up         S < 65536: p starts at -65536 (the voice begins with an implicit 0 sample x[-1]); per output frame p += S, i = p >> 16,
//              f = p & 0xffff; the voice ends when x[i + 1] does not exist; v = x[i] + (int16)(((x[i+1] - x[i]) * f) >> 16) -- the
//              product's top half is kept as 16 bits, so steps of more than 32767 wrap (measured: an alternating +-30000 signal at 5000 Hz)
//                                                                                                       contribution v * g
//   down       S > 65536: an area average over the window [a, a + S), a starting at -65536; the voice ends when the frame at index
//              (a + S) >> 16 does not exist; s = sum over the frames i of the window of (x[i] * overlap_i) >> 16 (overlap in 1/65536 of a
//              frame, each term floored); the gain is combined with the reciprocal of the step: G = (g * floor(2^27 / S)) >> 11
//                                                                                                       contribution s * G
//   mix        the contributions of all voices are summed per channel in 32 bits (wrapping), then out = saturate16(sum >> 11), the shift
//              arithmetic (two voices of -7 at volume 0.5 give -7, not -8; summed voices clip at -32768 / 32767)
//   channels   a mono voice feeds both output channels with its two gains; a stereo voice feeds each channel from its own (no cross mix)
//   loops      a loop block (start, end) in bytes becomes frames rounded to nearest, ties up (4001 bytes of a stereo voice -> frame 1000,
//              4002 -> 1001); end -1 = the end of the data.  The voice reads the sequence [0, end), then [start, end) for each further pass,
//              the last pass [start, N); count 0 = for ever.  The resampler runs across the passes without a break.
#ifndef SWG_CLIENT_AUDIO_BACKEND_MILESMIXER_H
#define SWG_CLIENT_AUDIO_BACKEND_MILESMIXER_H

#include <cstdint>
#include <vector>

namespace MilesBackend
{
    // a sequential source of PCM frames: the voice's virtual sequence with the loops already resolved
    class FrameSource
    {
    public:
        virtual ~FrameSource() {}
        virtual int channels() const = 0;
        // the next frame (channels() samples) into `frame`; false at the end of the data (the voice ends)
        virtual bool next(int16_t *frame) = 0;
    };

    // the loop sequence over frame indices (shared by the in-memory samples and the streams)
    struct LoopPlan
    {
        uint32_t frames = 0;        // N, the frames of the data
        int32_t  count = 1;         // passes in all, 0 = for ever
        uint32_t start = 0;         // loop start frame
        uint32_t end = 0;           // loop end frame (exclusive)
        // from a loop block in bytes (AIL_set_*_loop_block) and the frame size of the data
        static LoopPlan make(uint32_t frames, int32_t count, int32_t startBytes, int32_t endBytes, uint32_t blockAlign);
    };

    // a 16-bit PCM image in memory played through a loop plan
    class PcmSource : public FrameSource
    {
    public:
        PcmSource();
        void set(const int16_t *data, uint32_t frames, int channels);
        void setPlan(const LoopPlan &plan) { m_plan = plan; }
        const LoopPlan &plan() const { return m_plan; }
        void rewind(uint32_t frame = 0);             // the next frame read is `frame` of the data, first pass
        uint32_t cursor() const { return m_cursor; } // the data frame the next read returns
        int channels() const override { return m_channels; }
        bool next(int16_t *frame) override;

    private:
        const int16_t *m_data;
        uint32_t m_frames;
        int m_channels;
        LoopPlan m_plan;
        uint32_t m_cursor;
        int32_t m_pass;                              // 0 = the first pass
        bool m_forceLast;                            // an empty loop body: the pass that is playing is the last
    };

    // the resampler and the gain stage of one voice
    class VoiceMixer
    {
    public:
        VoiceMixer() { reset(); }
        // the start of the virtual sequence: the implicit zero frame before it, no frame read yet
        void reset();
        // Mixes up to `frames` output frames of `source` into `acc` (outChannels int32 per frame, added with 32-bit wrap).  Returns the frames
        // produced: fewer than asked when the voice ended (ended() is then true).
        int mix(FrameSource &source, int32_t *acc, int frames, int outChannels, int32_t rate, uint32_t outputRate, float left, float right,
                uint32_t tolerance);
        // the same with the gain stage's integers given (g = round(2048 * level)): the 3D voices, whose levels the 3D law computes in double
        // precision (MilesSpatial.h); mix() is mixGains(gainOf(left), gainOf(right), ..., false).  `roundedCombined`: the down-sampling gain
        // combined with the step's reciprocal R = floor(2^27 / S) is round(g * R / 2048) instead of the 2D voices' floor -- a 3D voice
        // (a ramp at 30000 Hz with the gains 686 / 1362 matches Miles on both channels only this way: 504 / 1001, not 504 / 1000)
        int mixGains(FrameSource &source, int32_t *acc, int frames, int outChannels, int32_t rate, uint32_t outputRate, int32_t gainLeft,
                     int32_t gainRight, uint32_t tolerance, bool roundedCombined = false);
        bool ended() const { return m_ended; }
        uint64_t outputFrames() const { return m_outputFrames; }

        // the arithmetic of one law, for the unit tests
        static int32_t gainOf(float level);
        static int32_t stepOf(int32_t rate, uint32_t outputRate);
        static int16_t saturate(int32_t accumulated);

    private:
        bool fetch(FrameSource &source, int64_t index);   // makes frame `index` of the virtual sequence available (false: it does not exist)
        const int16_t *frameAt(int64_t index) const;

        // a small window of the virtual sequence: frames [m_base, m_base + m_count)
        enum { WINDOW = 16 };
        int16_t m_window[WINDOW][2];
        int64_t m_base;
        int m_count;
        bool m_sourceEnded;
        int64_t m_pos;                 // 16.16: up = the interpolation point, down = the window start; copy: the next frame index
        bool m_ended;
        uint64_t m_outputFrames;
    };
}

#endif
