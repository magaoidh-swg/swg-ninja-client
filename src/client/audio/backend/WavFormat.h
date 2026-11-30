// WavFormat.h -- RIFF WAVE images for the Miles replacement back end: the chunk walk, AIL_file_type and AIL_WAV_info.
#ifndef SWG_CLIENT_AUDIO_BACKEND_WAVFORMAT_H
#define SWG_CLIENT_AUDIO_BACKEND_WAVFORMAT_H

#include "Miles.h"

#include <cstddef>
#include <cstdint>

namespace MilesBackend
{
    struct WavInfo
    {
        uint16_t formatTag = 0;      // 1 = PCM
        uint16_t channels = 0;
        uint32_t rate = 0;
        uint16_t bits = 0;
        uint16_t blockAlign = 0;
        uint32_t dataOffset = 0;     // bytes from the start of the image
        uint32_t dataBytes = 0;      // as the data chunk says, bounded by the image
        uint32_t imageBytes = 0;     // RIFF length + 8, bounded by `size`
    };

    // Miles' AIL_file_type values (mss.h 6.5)
    enum FileType
    {
        FT_UNKNOWN = 0,
        FT_DIGITAL = 1,              // PCM WAV
        FT_IMA_ADPCM = 2,
        FT_MP3 = 13
    };

    // Walks the chunks of a RIFF WAVE image of `size` bytes (size 0: the RIFF header gives the length -- AIL_set_3D_sample_file passes no size --,
    // bounded by readableBytes: the walk and the data never reach past the committed, readable memory at the image).
    bool parseWav(const void *image, size_t size, WavInfo &out);
    // How many of `want` bytes from p lie in committed, readable memory (VirtualQuery; 0 when p is not readable)
    size_t readableBytes(const void *p, size_t want);
    // a 16-bit PCM WAV with 1 or 2 channels (what the mixer plays)
    bool isPlayablePcm(const WavInfo &info);
    // an MPEG audio image: ID3v2 tag or an MPEG frame sync at the start
    bool looksLikeMp3(const void *image, size_t size);

    int32_t fileType(const void *image, size_t size);
    // AIL_WAV_info: 1 and the fields for a RIFF WAVE image, 0 otherwise
    int32_t wavInfo(const void *image, MilesSoundInfo *info);
}

#endif
