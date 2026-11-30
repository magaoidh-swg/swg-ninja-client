// MilesMixer.cpp -- see MilesMixer.h.
#include "MilesMixer.h"

#include <cmath>
#include <cstring>

namespace MilesBackend
{
    // ------------------------------------------------------------------------------------------------ loop plan
    LoopPlan LoopPlan::make(uint32_t frames, int32_t count, int32_t startBytes, int32_t endBytes, uint32_t blockAlign)
    {
        LoopPlan p;
        p.frames = frames;
        p.count = count < 0 ? 1 : count;
        const uint32_t align = blockAlign == 0 ? 1 : blockAlign;
        // bytes -> frames, to nearest with ties up (measured: mono 2001 -> 1001, stereo 4001 -> 1000, 4002 -> 1001)
        auto toFrame = [align](int64_t bytes) -> uint32_t {
            if (bytes <= 0) return 0;
            const int64_t f = (bytes + align / 2) / align;
            return f > 0xffffffffLL ? 0xffffffffu : static_cast<uint32_t>(f);
        };
        p.start = toFrame(startBytes);
        p.end = endBytes == -1 ? frames : toFrame(endBytes);
        if (p.end > frames) p.end = frames;
        if (p.start > frames) p.start = frames;
        return p;
    }

    // ------------------------------------------------------------------------------------------------ in-memory PCM
    PcmSource::PcmSource() : m_data(nullptr), m_frames(0), m_channels(1), m_cursor(0), m_pass(0), m_forceLast(false) {}

    void PcmSource::set(const int16_t *data, uint32_t frames, int channels)
    {
        m_data = data;
        m_frames = frames;
        m_channels = channels == 2 ? 2 : 1;
        m_plan = LoopPlan::make(frames, 1, 0, -1, static_cast<uint32_t>(2 * m_channels));
        rewind(0);
    }

    void PcmSource::rewind(uint32_t frame)
    {
        m_cursor = frame > m_frames ? m_frames : frame;
        m_pass = 0;
        m_forceLast = false;
    }

    bool PcmSource::next(int16_t *frame)
    {
        for (int guard = 0; guard < 3; ++guard)
        {
            const bool last = m_forceLast || (m_plan.count != 0 && m_pass >= m_plan.count - 1);
            const uint32_t limit = last ? m_frames : m_plan.end;
            if (m_cursor < limit)
            {
                const int16_t *p = m_data + static_cast<size_t>(m_cursor) * static_cast<size_t>(m_channels);
                frame[0] = p[0];
                frame[1] = m_channels == 2 ? p[1] : p[0];
                ++m_cursor;
                return true;
            }
            if (last)
                return false;
            // the next pass starts at the loop start.  An empty loop body (end <= start) goes straight to the last pass [start, N): measured
            // with a count (block 6000,2000 count 2 plays [0, 1000) then [3000, 4000)); with count 0 the same is a guard, Miles is not measured
            m_cursor = m_plan.start;
            if (m_plan.end <= m_plan.start)
                m_forceLast = true;
            else
                ++m_pass;
        }
        return false;
    }

    // ------------------------------------------------------------------------------------------------ the voice
    int32_t VoiceMixer::gainOf(float level)
    {
        // the product is exact in double; nearbyint rounds to nearest even in the default rounding mode on both architectures
        const double g = std::nearbyint(static_cast<double>(level) * 2048.0);
        if (g > 2147483647.0) return 2147483647;
        if (g < -2147483647.0) return -2147483647;
        return static_cast<int32_t>(g);
    }

    int32_t VoiceMixer::stepOf(int32_t rate, uint32_t outputRate)
    {
        if (outputRate == 0) return 65536;
        if (rate < 1) rate = 1;
        // at most WINDOW - 4 frames per output frame (rates far above anything the client asks for, 5000 .. 60000, are clamped there)
        const int64_t s = (static_cast<int64_t>(rate) * 65536 + outputRate / 2) / outputRate;
        const int64_t limit = static_cast<int64_t>(WINDOW - 4) << 16;
        return static_cast<int32_t>(s < 1 ? 1 : (s > limit ? limit : s));
    }

    int16_t VoiceMixer::saturate(int32_t accumulated)
    {
        const int32_t v = accumulated >> 11;           // arithmetic shift (MSVC: defined as arithmetic for signed types)
        return static_cast<int16_t>(v > 32767 ? 32767 : (v < -32768 ? -32768 : v));
    }

    void VoiceMixer::reset()
    {
        std::memset(m_window, 0, sizeof(m_window));
        m_base = 0;
        m_count = 0;
        m_sourceEnded = false;
        m_pos = -65536;
        m_ended = false;
        m_outputFrames = 0;
    }

    bool VoiceMixer::fetch(FrameSource &source, int64_t index)
    {
        if (index < 0)
            return true;
        while (m_base + m_count <= index)
        {
            if (m_sourceEnded)
                return false;
            int16_t frame[2] = { 0, 0 };
            if (!source.next(frame))
            {
                m_sourceEnded = true;
                return false;
            }
            const int64_t at = m_base + m_count;
            int16_t *slot = m_window[static_cast<size_t>(at % WINDOW)];
            slot[0] = frame[0];
            slot[1] = frame[1];
            if (m_count == WINDOW) ++m_base;
            else ++m_count;
        }
        return index >= m_base;
    }

    const int16_t *VoiceMixer::frameAt(int64_t index) const
    {
        static const int16_t zero[2] = { 0, 0 };
        if (index < 0 || index < m_base || index >= m_base + m_count)
            return zero;
        return m_window[static_cast<size_t>(index % WINDOW)];
    }

    int VoiceMixer::mix(FrameSource &source, int32_t *acc, int frames, int outChannels, int32_t rate, uint32_t outputRate, float left, float right,
                        uint32_t tolerance)
    {
        if (m_ended)
            return 0;
        return mixGains(source, acc, frames, outChannels, rate, outputRate, gainOf(left), gainOf(right), tolerance);
    }

    int VoiceMixer::mixGains(FrameSource &source, int32_t *acc, int frames, int outChannels, int32_t rate, uint32_t outputRate, int32_t gainLeft,
                             int32_t gainRight, uint32_t tolerance, bool roundedCombined)
    {
        if (m_ended)
            return 0;
        const int32_t gain[2] = { gainLeft, gainRight };
        int32_t step = stepOf(rate, outputRate);
        const int32_t distance = step > 65536 ? step - 65536 : 65536 - step;
        const bool copy = static_cast<uint32_t>(distance) <= tolerance;
        if (copy)
            step = 65536;
        const int32_t reciprocal = step > 65536 ? static_cast<int32_t>((static_cast<int64_t>(1) << 27) / step) : 0;
        const int64_t half = roundedCombined ? 1024 : 0;
        const int32_t combined[2] = { static_cast<int32_t>((static_cast<int64_t>(gain[0]) * reciprocal + half) >> 11),
                                      static_cast<int32_t>((static_cast<int64_t>(gain[1]) * reciprocal + half) >> 11) };
        uint32_t *out = reinterpret_cast<uint32_t *>(acc);
        int produced = 0;
        for (; produced < frames; ++produced)
        {
            // 64-bit products, added to the 32-bit accumulator with wrap (no undefined signed overflow for any level)
            int64_t contribution[2] = { 0, 0 };
            if (copy)
            {
                const int64_t p = m_pos + 65536;
                const int64_t i = p >> 16;
                if (!fetch(source, i))
                {
                    m_ended = true;
                    break;
                }
                const int16_t *x = frameAt(i);
                contribution[0] = static_cast<int64_t>(x[0]) * gain[0];
                contribution[1] = static_cast<int64_t>(x[1]) * gain[1];
                m_pos = p;
            }
            else if (step < 65536)
            {
                const int64_t p = m_pos + step;
                const int64_t i = p >> 16;
                if (!fetch(source, i + 1))
                {
                    m_ended = true;
                    break;
                }
                const int32_t f = static_cast<int32_t>(p & 0xffff);
                const int16_t *x0 = frameAt(i);
                const int16_t *x1 = frameAt(i + 1);
                for (int c = 0; c < 2; ++c)
                {
                    const int64_t product = static_cast<int64_t>(static_cast<int32_t>(x1[c]) - static_cast<int32_t>(x0[c])) * f;
                    const int16_t delta = static_cast<int16_t>(static_cast<uint16_t>(static_cast<uint64_t>(product >> 16) & 0xffffu));
                    const int32_t v = static_cast<int32_t>(x0[c]) + static_cast<int32_t>(delta);
                    contribution[c] = static_cast<int64_t>(v) * gain[c];
                }
                m_pos = p;
            }
            else
            {
                const int64_t a = m_pos;
                const int64_t b = a + step;
                if (!fetch(source, b >> 16))
                {
                    m_ended = true;
                    break;
                }
                int32_t sum[2] = { 0, 0 };
                for (int64_t i = a >> 16; (i << 16) < b; ++i)
                {
                    const int64_t lo = a > (i << 16) ? a : (i << 16);
                    const int64_t hi = b < ((i + 1) << 16) ? b : ((i + 1) << 16);
                    if (hi <= lo) continue;
                    const int32_t w = static_cast<int32_t>(hi - lo);
                    const int16_t *x = frameAt(i);
                    for (int c = 0; c < 2; ++c)
                        sum[c] += static_cast<int32_t>((static_cast<int64_t>(x[c]) * w) >> 16);
                }
                contribution[0] = static_cast<int64_t>(sum[0]) * combined[0];
                contribution[1] = static_cast<int64_t>(sum[1]) * combined[1];
                m_pos = b;
            }
            if (outChannels == 2)
            {
                out[2 * produced] += static_cast<uint32_t>(static_cast<uint64_t>(contribution[0]));
                out[2 * produced + 1] += static_cast<uint32_t>(static_cast<uint64_t>(contribution[1]));
            }
            else
                out[produced] += static_cast<uint32_t>(static_cast<uint64_t>(contribution[0]));   // a mono driver takes the left channel (not measured: the client opens stereo)
        }
        m_outputFrames += static_cast<uint64_t>(produced);
        return produced;
    }
}
