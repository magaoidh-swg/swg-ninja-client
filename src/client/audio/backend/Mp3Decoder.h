// Mp3Decoder.h -- MPEG audio decoding for the Miles replacement back end, over the vendored minimp3 (src/third_party/minimp3, CC0).
#ifndef SWG_CLIENT_AUDIO_BACKEND_MP3DECODER_H
#define SWG_CLIENT_AUDIO_BACKEND_MP3DECODER_H

#include <cstddef>
#include <cstdint>
#include <vector>

namespace MilesBackend
{
    // the size of an ID3v2 tag at the start of an image (header, body and footer), 0 when there is none
    uint32_t id3v2Size(const uint8_t *data, size_t size);

    struct Mp3FrameInfo
    {
        uint32_t offset = 0;          // byte offset of the frame header in the image / stream
        uint32_t bytes = 0;
        uint32_t samples = 0;         // per channel
    };

    class Mp3Decoder
    {
    public:
        Mp3Decoder();
        ~Mp3Decoder();
        Mp3Decoder(const Mp3Decoder &) = delete;
        Mp3Decoder &operator=(const Mp3Decoder &) = delete;

        // a fresh decoder: the bit reservoir and the synthesis state are cleared
        void reset();
        // Decodes the next frame of data[0, bytes).  Returns the bytes consumed (junk before the frame included; 0 when more data is needed
        // -- or, with `final`, when nothing decodable is left).  `samples` (per channel) are written to pcm (interleaved, up to 1152 * 2) with
        // `channels` and `rate`; samples 0 with a consumed count means skipped data.  `frameOffset` is the frame header's offset in data.
        // `final`: no more data follows `bytes` (the end of the file): a last frame that no frame header follows is decoded too (minimp3 wants
        // the next header to confirm a frame unless it is given exactly that frame; Miles plays the file's last frame).
        size_t decode(const uint8_t *data, size_t bytes, int16_t *pcm, int &samples, int &channels, int &rate, size_t &frameOffset, bool final = false);
        // the length of the MPEG audio frame whose header is at data[0] (padding included), 0 when data[0] is not a frame header
        static size_t frameLength(const uint8_t *data, size_t bytes);

        // a whole image to interleaved 16-bit PCM (`channels` from the first frame; later frames are converted to it); false when no frame
        // decodes.  `frames` receives every decoded frame's offset and length.
        static bool decodeAll(const uint8_t *data, size_t size, std::vector<int16_t> &pcm, int &channels, int &rate, std::vector<Mp3FrameInfo> *frames = nullptr);

        enum { MAX_SAMPLES_PER_FRAME = 1152 * 2 };

    private:
        void *m_state;                // mp3dec_t
    };
}

#endif
