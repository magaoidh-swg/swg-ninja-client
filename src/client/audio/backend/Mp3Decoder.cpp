// Mp3Decoder.cpp -- see Mp3Decoder.h.
#include "Mp3Decoder.h"

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4244 4456 4457 4701 4245 4100 4127 4189 4146 4267)
#endif
#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

#include <cstring>

namespace MilesBackend
{
    uint32_t id3v2Size(const uint8_t *data, size_t size)
    {
        if (data == nullptr || size < 10 || std::memcmp(data, "ID3", 3) != 0)
            return 0;
        if ((data[6] | data[7] | data[8] | data[9]) & 0x80)
            return 0;                                    // not a synch-safe size: not a tag
        uint32_t length = 10u + ((static_cast<uint32_t>(data[6]) << 21) | (static_cast<uint32_t>(data[7]) << 14) | (static_cast<uint32_t>(data[8]) << 7) | data[9]);
        if (data[5] & 0x10)
            length += 10;                                // footer
        return length > size ? static_cast<uint32_t>(size) : length;
    }

    Mp3Decoder::Mp3Decoder() : m_state(new mp3dec_t)
    {
        reset();
    }

    Mp3Decoder::~Mp3Decoder()
    {
        delete static_cast<mp3dec_t *>(m_state);
    }

    void Mp3Decoder::reset()
    {
        mp3dec_init(static_cast<mp3dec_t *>(m_state));
    }

    size_t Mp3Decoder::frameLength(const uint8_t *b, size_t n)
    {
        static const int br1[16] = { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0 };
        static const int br2[16] = { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0 };
        static const int sr1[3] = { 44100, 48000, 32000 };
        if (b == nullptr || n < 4 || b[0] != 0xff || (b[1] & 0xe0) != 0xe0)
            return 0;
        const int version = (b[1] >> 3) & 3, layer = (b[1] >> 1) & 3;
        const int bri = b[2] >> 4, sri = (b[2] >> 2) & 3, pad = (b[2] >> 1) & 1;
        if (layer != 1 || version == 1 || bri == 0 || bri == 15 || sri == 3)
            return 0;                                            // layer III only (the game's files), no free format
        const bool mpeg1 = version == 3;
        const int rate = sr1[sri] >> (mpeg1 ? 0 : (version == 2 ? 1 : 2));
        const int kbps = mpeg1 ? br1[bri] : br2[bri];
        return static_cast<size_t>((mpeg1 ? 144 : 72) * kbps * 1000 / rate + pad);
    }

    size_t Mp3Decoder::decode(const uint8_t *data, size_t bytes, int16_t *pcm, int &samples, int &channels, int &rate, size_t &frameOffset, bool final)
    {
        samples = 0;
        channels = 0;
        rate = 0;
        frameOffset = 0;
        if (data == nullptr || bytes == 0)
            return 0;
        mp3dec_frame_info_t info;
        std::memset(&info, 0, sizeof(info));
        int limited = bytes > 0x7fffffffu ? 0x7fffffff : static_cast<int>(bytes);
        if (final)
        {
            // the file's last frame: minimp3 confirms a frame by the header after it, unless it is given exactly one frame
            const size_t length = frameLength(data, bytes);
            if (length != 0 && length <= bytes && frameLength(data + length, bytes - length) == 0)
                limited = static_cast<int>(length);
        }
        samples = mp3dec_decode_frame(static_cast<mp3dec_t *>(m_state), data, limited, pcm, &info);
        channels = info.channels;
        rate = info.hz;
        frameOffset = static_cast<size_t>(info.frame_offset);
        if (samples == 0 && info.channels > 0 && info.hz > 0 && info.frame_bytes > 0)
        {
            // a frame minimp3 finds but cannot decode (its bit reservoir lies before the data it was given: the first frames of a file, the frame
            // after a seek) is played as silence of its length.  Miles counts such frames: the game's ui_npe2_quest_step_complete.mp3 is 66 frames
            // long for Miles (1724 ms) and for this decoder with the silent frames, 64 without them.
            const int perFrame = info.layer == 1 ? 384 : (info.layer == 2 || info.hz >= 32000 ? 1152 : 576);
            std::memset(pcm, 0, static_cast<size_t>(perFrame) * static_cast<size_t>(info.channels) * sizeof(int16_t));
            samples = perFrame;
        }
        return static_cast<size_t>(info.frame_bytes);
    }

    bool Mp3Decoder::decodeAll(const uint8_t *data, size_t size, std::vector<int16_t> &pcm, int &channels, int &rate, std::vector<Mp3FrameInfo> *frames)
    {
        pcm.clear();
        channels = 0;
        rate = 0;
        if (frames) frames->clear();
        if (data == nullptr || size == 0)
            return false;
        Mp3Decoder decoder;
        size_t pos = id3v2Size(data, size);
        std::vector<int16_t> buffer(MAX_SAMPLES_PER_FRAME);
        while (pos < size)
        {
            int samples = 0, ch = 0, hz = 0;
            size_t offset = 0;
            const size_t used = decoder.decode(data + pos, size - pos, buffer.data(), samples, ch, hz, offset, true);
            if (used == 0)
                break;
            if (samples > 0 && ch > 0)
            {
                if (channels == 0)
                {
                    channels = ch;
                    rate = hz;
                }
                if (frames)
                {
                    Mp3FrameInfo f;
                    f.offset = static_cast<uint32_t>(pos + offset);
                    f.bytes = static_cast<uint32_t>(used - offset);
                    f.samples = static_cast<uint32_t>(samples);
                    frames->push_back(f);
                }
                for (int i = 0; i < samples; ++i)
                {
                    if (channels == ch)
                        for (int c = 0; c < ch; ++c) pcm.push_back(buffer[static_cast<size_t>(i * ch + c)]);
                    else if (channels == 2)              // a mono frame in a stereo stream
                    {
                        pcm.push_back(buffer[static_cast<size_t>(i)]);
                        pcm.push_back(buffer[static_cast<size_t>(i)]);
                    }
                    else                                 // a stereo frame in a mono stream: the left channel
                        pcm.push_back(buffer[static_cast<size_t>(2 * i)]);
                }
            }
            pos += used;
        }
        return channels != 0;
    }
}
