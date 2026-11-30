// MilesStream.cpp -- see MilesStream.h.
#include "MilesStream.h"

#include "WavFormat.h"

#include <algorithm>
#include <cstring>

namespace MilesBackend
{
    namespace
    {
        uint32_t le32(const uint8_t *p) { return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24); }
        uint16_t le16(const uint8_t *p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }

        // the stream buffer of a decoded format (see MilesStream.h)
        uint32_t blockFor(uint32_t rate, int channels)
        {
            const uint32_t bytesPerSecond = rate * static_cast<uint32_t>(channels) * 2u;
            uint32_t power = 1;
            while (power * 2u <= bytesPerSecond / 4u) power *= 2u;
            return 2048u + power;
        }

        // the first MPEG audio frame header in a probe buffer: rate, channels, kbit/s
        bool firstMpegHeader(const uint8_t *b, size_t n, uint32_t &rate, int &channels, uint32_t &kbps)
        {
            static const int br1[16] = { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0 };
            static const int br2[16] = { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0 };
            static const int sr1[3] = { 44100, 48000, 32000 };
            size_t p = id3v2Size(b, n);
            for (; p + 4 <= n; ++p)
            {
                if (b[p] != 0xff || (b[p + 1] & 0xe0) != 0xe0) continue;
                const int version = (b[p + 1] >> 3) & 3, layer = (b[p + 1] >> 1) & 3;
                const int bri = b[p + 2] >> 4, sri = (b[p + 2] >> 2) & 3;
                if (layer == 0 || version == 1 || bri == 0 || bri == 15 || sri == 3) continue;
                const bool mpeg1 = version == 3;
                rate = static_cast<uint32_t>(sr1[sri] >> (mpeg1 ? 0 : (version == 2 ? 1 : 2)));
                kbps = static_cast<uint32_t>(mpeg1 ? br1[bri] : br2[bri]);
                channels = ((b[p + 3] >> 6) & 3) == 3 ? 1 : 2;
                return true;
            }
            return false;
        }
    }

    StreamSource::StreamSource()
        : m_file(0), m_fileOpen(false), m_mp3(false), m_channels(1), m_rate(22050), m_align(2), m_dataOffset(0), m_dataBytes(0), m_fileBytes(0), m_kbps(0),
          m_decodePos(0), m_decodeEnded(false), m_bytesRead(0), m_block(10240), m_initialBlocks(5), m_initialDone(false), m_halves(false), m_loopCount(1),
          m_loopStart(0), m_loopEnd(-1), m_cursor(0), m_pass(0), m_forceLast(false), m_started(false)
    {
    }

    StreamSource::~StreamSource()
    {
        close();
    }

    bool StreamSource::open(const FileCallbacks &cb, const char *name, std::string &error)
    {
        m_cb = cb;
        if (!cb.open || !cb.read || !cb.seek || !cb.close)
        {
            error = "No file callbacks";
            return false;
        }
        uint32_t handle = 0;
        if (cb.open(name, &handle) == 0)
        {
            error = "Unable to open file";
            return false;
        }
        m_file = handle;
        m_fileOpen = true;
        uint8_t f[4];
        auto read4 = [&](uint32_t &v) -> bool
        {
            if (cb.read(m_file, f, 4) != 4) return false;
            v = le32(f);
            return true;
        };
        // Miles picks the decoder by the name: ".mp3" is an MP3 (its open makes no read before the size seeks), anything else a WAV
        const size_t length = name ? std::strlen(name) : 0;
        const bool byName = length >= 4 && name[length - 4] == '.' && (name[length - 3] | 0x20) == 'm' && (name[length - 2] | 0x20) == 'p' && name[length - 1] == '3';
        // a WAV: the fields Miles reads one by one (tests/audioBackend fact rows: RIFF, size, WAVE, 'fmt ', size, tell, 4 x 4 fmt fields, seek to the
        // end of the fmt chunk, 'data', size, tell)
        uint32_t riff = 0, size = 0, wave = 0;
        if (!byName && read4(riff) && std::memcmp(f, "RIFF", 4) == 0 && read4(size) && read4(wave) && std::memcmp(f, "WAVE", 4) == 0)
        {
            uint32_t tag = 0, chunk = 0;
            bool haveFmt = false;
            uint16_t format = 0, bits = 0, align = 0;
            uint32_t rate = 0;
            int channels = 0;
            for (int guard = 0; guard < 64; ++guard)
            {
                if (!read4(tag) || !read4(chunk))
                    break;
                const uint8_t tagBytes[4] = { static_cast<uint8_t>(tag), static_cast<uint8_t>(tag >> 8), static_cast<uint8_t>(tag >> 16), static_cast<uint8_t>(tag >> 24) };
                const int32_t at = cb.seek(m_file, 0, 1);                           // tell
                if (std::memcmp(tagBytes, "fmt ", 4) == 0)
                {
                    uint32_t a = 0, b = 0, c = 0, d = 0;
                    if (!read4(a) || !read4(b) || !read4(c) || !read4(d)) break;
                    format = static_cast<uint16_t>(a & 0xffff);
                    channels = static_cast<int>(a >> 16);
                    rate = b;
                    align = static_cast<uint16_t>(d & 0xffff);
                    bits = static_cast<uint16_t>(d >> 16);
                    haveFmt = true;
                    cb.seek(m_file, at + static_cast<int32_t>(chunk), 0);
                }
                else if (std::memcmp(tagBytes, "data", 4) == 0)
                {
                    m_dataOffset = static_cast<uint32_t>(at);
                    m_dataBytes = chunk;
                    break;
                }
                else
                    cb.seek(m_file, at + static_cast<int32_t>(chunk + (chunk & 1u)), 0);   // a chunk Miles does not use (not measured: the probes have none)
            }
            WavInfo info;
            info.formatTag = format;
            info.channels = static_cast<uint16_t>(channels);
            info.rate = rate;
            info.bits = bits;
            info.blockAlign = align;
            if (!haveFmt || m_dataBytes == 0 || !isPlayablePcm(info))
            {
                error = "Unsupported stream format";
                close();
                return false;
            }
            m_mp3 = false;
            m_channels = channels;
            m_rate = rate;
            m_align = align;
            m_block = blockFor(rate, channels);
            m_initialBlocks = 5;
            m_halves = m_dataBytes <= static_cast<uint32_t>(m_initialBlocks) * m_block;
        }
        else if (!byName)
        {
            error = "Unsupported stream format";
            close();
            return false;
        }
        else
        {
            // an MP3: tell, size, rewind, a 4096-byte probe, rewind, rewind (measured)
            const int32_t tell = cb.seek(m_file, 0, 1);
            const int32_t end = cb.seek(m_file, 0, 2);
            cb.seek(m_file, 0, 0);
            std::vector<uint8_t> probe(4096);
            const uint32_t got = cb.read(m_file, probe.data(), 4096);
            cb.seek(m_file, 0, 0);
            cb.seek(m_file, 0, 0);
            (void)tell;
            uint32_t rate = 0, kbps = 0;
            int channels = 0;
            if (end <= 0 || !firstMpegHeader(probe.data(), got, rate, channels, kbps) || kbps == 0)
            {
                error = "Unsupported stream format";
                close();
                return false;
            }
            m_mp3 = true;
            m_fileBytes = static_cast<uint32_t>(end);
            m_kbps = kbps;
            m_rate = rate;
            m_channels = channels;
            m_align = static_cast<uint32_t>(2 * channels);
            m_block = blockFor(rate, channels);
            m_initialBlocks = 4;
            m_halves = m_fileBytes <= static_cast<uint32_t>(m_initialBlocks) * m_block;
            m_decoder.reset(new Mp3Decoder);
        }
        return true;
    }

    void StreamSource::close()
    {
        if (m_fileOpen && m_cb.close)
            m_cb.close(m_file);
        m_fileOpen = false;
    }

    uint32_t StreamSource::totalMilliseconds() const
    {
        if (m_mp3)
            return m_kbps == 0 ? 0 : static_cast<uint32_t>((static_cast<uint64_t>(m_fileBytes) * 8u + m_kbps / 2u) / m_kbps);
        return totalMillisecondsAt(static_cast<int32_t>(m_rate));
    }

    uint32_t StreamSource::totalMillisecondsAt(int32_t playbackRate) const
    {
        if (m_mp3)
            return totalMilliseconds();
        const uint64_t frames = m_align == 0 ? 0 : m_dataBytes / m_align;
        const uint64_t rate = playbackRate > 0 ? static_cast<uint64_t>(playbackRate) : 1u;
        return static_cast<uint32_t>((frames * 1000u + rate / 2u) / rate);
    }

    uint32_t StreamSource::currentMilliseconds(int32_t playbackRate) const
    {
        const uint64_t rate = playbackRate > 0 ? static_cast<uint64_t>(playbackRate) : 1u;
        return static_cast<uint32_t>((static_cast<uint64_t>(m_cursor) * 1000u + rate / 2u) / rate);
    }

    bool StreamSource::readBytes(uint32_t bytes)
    {
        if (!m_fileOpen || bytes == 0)
            return false;
        // MP3: the file from offset 0, all of it kept; WAV: the data chunk at the end of the window
        const uint64_t position = m_mp3 ? m_bytesRead : m_readPos;
        const uint64_t limit = m_mp3 ? m_fileBytes : m_dataBytes;
        if (position >= limit)
            return false;
        const uint32_t want = static_cast<uint32_t>(std::min<uint64_t>(bytes, limit - position));
        const size_t at = m_cache.size();
        m_cache.resize(at + want);
        const uint32_t got = m_cb.read(m_file, m_cache.data() + at, want);
        m_cache.resize(at + got);
        m_bytesRead += got;
        if (!m_mp3) m_readPos += got;
        return got != 0;
    }

    void StreamSource::reposition(uint64_t dataByte)
    {
        const uint64_t align = m_align == 0 ? 1u : m_align;
        dataByte -= dataByte % align;
        m_cache.clear();
        m_cacheBase = m_readPos = dataByte;
        if (m_fileOpen)
            m_cb.seek(m_file, static_cast<int32_t>(static_cast<uint64_t>(m_dataOffset) + dataByte), 0);
    }

    void StreamSource::dropConsumed()
    {
        // a file the first service read whole stays whole; otherwise keep one block behind the read position, drop in steps of four blocks
        if (m_mp3 || m_halves)
            return;
        const uint64_t consumed = static_cast<uint64_t>(m_cursor) * m_align;
        if (consumed < m_cacheBase + 5u * static_cast<uint64_t>(m_block) || consumed > m_readPos)
            return;
        uint64_t drop = consumed - m_cacheBase - m_block;
        drop -= drop % (m_align == 0 ? 1u : m_align);
        m_cache.erase(m_cache.begin(), m_cache.begin() + static_cast<std::ptrdiff_t>(drop));
        m_cacheBase += drop;
    }

    void StreamSource::initialReads()
    {
        if (m_initialDone)
            return;
        m_initialDone = true;
        // the read position is where the open left it: the data chunk of a WAV, offset 0 of an MP3
        const uint64_t limit = m_mp3 ? m_fileBytes : m_dataBytes;
        if (m_halves)
        {
            const uint32_t half = static_cast<uint32_t>(limit / 2);
            readBytes(half);
            readBytes(half);
            if (limit - 2u * half != 0) readBytes(static_cast<uint32_t>(limit - 2u * half));
        }
        else
            for (int i = 0; i < m_initialBlocks; ++i) readBytes(m_block);
    }

    void StreamSource::service()
    {
        if (!m_started || !m_fileOpen)
            return;
        initialReads();
        // one block for each one consumed: keep m_initialBlocks blocks ahead of the consumption
        const uint64_t limit = m_mp3 ? m_fileBytes : m_dataBytes;
        const uint64_t consumed = m_mp3 ? m_decodePos : static_cast<uint64_t>(m_cursor) * m_align;
        if (!m_mp3 && (consumed < m_cacheBase || consumed > m_readPos) && consumed < limit)
            reposition(consumed);                       // the voice jumped out of the window (a loop, a seek): read from there
        uint64_t &position = m_mp3 ? m_bytesRead : m_readPos;
        for (int guard = 0; guard < 8 && position < limit; ++guard)
        {
            if (position >= consumed + static_cast<uint64_t>(m_initialBlocks - 1) * m_block + 1)
                break;
            readBytes(m_block);
        }
        dropConsumed();
    }

    bool StreamSource::ensureFrames(uint64_t frames)
    {
        // a late service: read now (synchronously on the mixing thread) rather than let the voice run dry
        if (frames == 0)
            return true;
        if (!m_initialDone)
            initialReads();
        const uint64_t first = (frames - 1) * m_align, end = frames * m_align;
        if (first < m_cacheBase || first > m_readPos)
            reposition(first);
        while (m_readPos < end)
            if (!readBytes(m_block)) return false;
        return true;
    }

    bool StreamSource::decodeNext()
    {
        if (m_decodeEnded)
            return false;
        int16_t pcm[Mp3Decoder::MAX_SAMPLES_PER_FRAME];
        for (int guard = 0; guard < 64; ++guard)
        {
            if (m_decodePos == 0 && m_frames.empty())
                m_decodePos = id3v2Size(m_cache.data(), m_cache.size());
            // at least 16 KiB ahead of the decoder (the frame sync wants several frames), or the rest of the file
            while (m_cache.size() < m_decodePos + 16384 && m_bytesRead < m_fileBytes)
            {
                if (!m_initialDone)
                {
                    initialReads();
                    continue;
                }
                if (!readBytes(m_block)) break;
            }
            if (m_decodePos >= m_cache.size())
            {
                m_decodeEnded = true;
                return false;
            }
            int samples = 0, ch = 0, hz = 0;
            size_t offset = 0;
            const size_t used = m_decoder->decode(m_cache.data() + m_decodePos, m_cache.size() - m_decodePos, pcm, samples, ch, hz, offset, m_bytesRead >= m_fileBytes);
            if (used == 0)
            {
                m_decodeEnded = true;
                return false;
            }
            const size_t frameAt = m_decodePos + offset;
            m_decodePos += used;
            if (samples <= 0 || ch <= 0)
                continue;
            Mp3FrameInfo info;
            info.offset = static_cast<uint32_t>(frameAt);
            info.bytes = static_cast<uint32_t>(used - offset);
            info.samples = static_cast<uint32_t>(samples);
            m_frameFirstSample.push_back(static_cast<uint64_t>(m_pcm.size() / static_cast<size_t>(m_channels)));
            m_frames.push_back(info);
            for (int i = 0; i < samples; ++i)
            {
                if (ch == m_channels)
                    for (int c = 0; c < ch; ++c) m_pcm.push_back(pcm[i * ch + c]);
                else if (m_channels == 2)
                {
                    m_pcm.push_back(pcm[i]);
                    m_pcm.push_back(pcm[i]);
                }
                else m_pcm.push_back(pcm[2 * i]);
            }
            return true;
        }
        return false;
    }

    uint32_t StreamSource::frameOfByte(int64_t bytes, bool end) const
    {
        // An MP3 loop block's byte offsets, as Miles maps them (measured on two game files by matching Miles' looped output with the decoded
        // file, w64c_05_ab_test: block 4000,12000 of voc_wookiee_med_2sec_01.mp3 plays frames [0, 62) then from 19; block 20000,40000 of
        // mus_int_complete_rebel.mp3 loops 47 frames): the pass ends two frames after the frame that contains the end byte, the loop restarts
        // two frames after the first frame at or after the start byte (Miles' decoder resynchronises there and its first two frames are not
        // played).  Fitted on these two blocks only; an offset exactly at a frame start is not measured.
        if (m_frames.empty())
            return 0;
        if (!end && bytes <= 0)
            return 0;
        size_t k = 0;
        if (end)
        {
            while (k + 1 < m_frames.size() && m_frames[k + 1].offset <= static_cast<uint64_t>(bytes)) ++k;
        }
        else
        {
            while (k < m_frames.size() && m_frames[k].offset < static_cast<uint64_t>(bytes)) ++k;
        }
        k += 2;
        if (k >= m_frames.size())
            return static_cast<uint32_t>(m_pcm.size() / static_cast<size_t>(m_channels));
        return static_cast<uint32_t>(m_frameFirstSample[k]);
    }

    void StreamSource::startPass(uint32_t frame)
    {
        m_cursor = frame;
    }

    void StreamSource::restart()
    {
        m_started = true;
        m_cursor = 0;
        m_pass = 0;
        m_forceLast = false;
        m_plan = LoopPlan();
        m_plan.count = m_loopCount;
    }

    void StreamSource::seekMilliseconds(int32_t ms)
    {
        if (ms < 0) ms = 0;
        const uint64_t frame = static_cast<uint64_t>(ms) * m_rate / 1000u;
        m_cursor = static_cast<uint32_t>(frame);
        m_pass = 0;
        m_forceLast = false;
    }

    bool StreamSource::next(int16_t *frame)
    {
        // the loop plan: WAV frames are known; an MP3's are known as far as it is decoded, its loop points as soon as the frames that hold
        // them are decoded (the end is found while the first pass plays)
        for (int guard = 0; guard < 4; ++guard)
        {
            const bool last = m_forceLast || (m_loopCount != 0 && m_pass >= m_loopCount - 1);
            uint64_t limit;
            uint32_t loopStart = 0;
            if (m_mp3)
            {
                while (static_cast<uint64_t>(m_cursor) >= m_pcm.size() / static_cast<size_t>(m_channels) && decodeNext()) {}
                const uint64_t decoded = m_pcm.size() / static_cast<size_t>(m_channels);
                limit = decoded;
                if (!last && m_loopEnd != -1)
                {
                    if (m_resolvedEnd < 0)
                    {
                        // decode until the frame two after the one that holds the loop end byte is known (or the file ends), then keep the answer
                        for (;;)
                        {
                            size_t holding = 0;
                            while (holding + 1 < m_frames.size() && m_frames[holding + 1].offset <= static_cast<uint64_t>(m_loopEnd)) ++holding;
                            const bool known = !m_frames.empty() && m_frames.size() > holding + 2 && m_frames.back().offset > static_cast<uint64_t>(m_loopEnd);
                            if (known || !decodeNext()) break;
                        }
                        m_resolvedEnd = frameOfByte(m_loopEnd, true);
                    }
                    limit = std::min<uint64_t>(static_cast<uint64_t>(m_resolvedEnd), m_pcm.size() / static_cast<size_t>(m_channels));
                }
                if (m_resolvedStart < 0 && (last || m_cursor >= limit))
                    m_resolvedStart = frameOfByte(m_loopStart, false);
                loopStart = m_resolvedStart < 0 ? 0u : static_cast<uint32_t>(m_resolvedStart);
            }
            else
            {
                const uint32_t frames = m_align == 0 ? 0 : m_dataBytes / m_align;
                const LoopPlan plan = LoopPlan::make(frames, m_loopCount, m_loopStart, m_loopEnd, m_align);
                limit = last ? frames : plan.end;
                loopStart = plan.start;
                if (m_cursor < limit && !ensureFrames(static_cast<uint64_t>(m_cursor) + 1))
                    return false;
            }
            if (m_cursor < limit)
            {
                const int16_t *p;
                if (m_mp3)
                    p = m_pcm.data() + static_cast<size_t>(m_cursor) * static_cast<size_t>(m_channels);
                else
                    p = reinterpret_cast<const int16_t *>(m_cache.data() + static_cast<size_t>(static_cast<uint64_t>(m_cursor) * m_align - m_cacheBase));
                int16_t l, r;
                std::memcpy(&l, p, 2);
                if (m_channels == 2) std::memcpy(&r, p + 1, 2);
                else r = l;
                frame[0] = l;
                frame[1] = r;
                ++m_cursor;
                return true;
            }
            if (last)
                return false;
            if (loopStart >= limit)
                m_forceLast = true;
            else
                ++m_pass;
            startPass(loopStart);
        }
        return false;
    }
}
