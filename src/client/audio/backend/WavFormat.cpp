// WavFormat.cpp -- see WavFormat.h.
#include "WavFormat.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstring>

namespace MilesBackend
{
    namespace
    {
        uint32_t le32(const uint8_t *p) { return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24); }
        uint16_t le16(const uint8_t *p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
    }

    size_t readableBytes(const void *p, size_t want)
    {
        // the committed, readable pages from p on (VirtualQuery walks the regions; a guard or no-access page ends the run)
        const uint8_t *at = static_cast<const uint8_t *>(p);
        size_t have = 0;
        while (have < want)
        {
            MEMORY_BASIC_INFORMATION mbi;
            if (VirtualQuery(at + have, &mbi, sizeof(mbi)) != sizeof(mbi))
                break;
            const DWORD readable = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
            if (mbi.State != MEM_COMMIT || (mbi.Protect & readable) == 0 || (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0)
                break;
            const uint8_t *regionEnd = static_cast<const uint8_t *>(mbi.BaseAddress) + mbi.RegionSize;
            have = static_cast<size_t>(regionEnd - at);
        }
        return have < want ? have : want;
    }

    bool parseWav(const void *image, size_t size, WavInfo &out)
    {
        out = WavInfo();
        if (image == nullptr)
            return false;
        const uint8_t *b = static_cast<const uint8_t *>(image);
        if (size != 0 && size < 12)
            return false;
        // size 0 (AIL_set_3D_sample_file and AIL_WAV_info pass none): the RIFF header gives the length, bounded by the memory that can be read at
        // the image, so a header that claims more than the buffer holds cannot make the chunk walk or the PCM copy run off the end of the
        // allocation (Miles itself trusts the header)
        if (size == 0 && readableBytes(b, 12) < 12)
            return false;
        if (std::memcmp(b, "RIFF", 4) != 0 || std::memcmp(b + 8, "WAVE", 4) != 0)
            return false;
        uint64_t length = static_cast<uint64_t>(le32(b + 4)) + 8u;
        if (size != 0 && length > size)
            length = size;
        if (size == 0)
            length = readableBytes(b, static_cast<size_t>(length));
        out.imageBytes = static_cast<uint32_t>(length);
        bool haveFmt = false, haveData = false;
        uint64_t o = 12;
        while (o + 8 <= length)
        {
            const uint32_t chunk = le32(b + o + 4);
            if (std::memcmp(b + o, "fmt ", 4) == 0 && o + 8 + 16 <= length)
            {
                out.formatTag = le16(b + o + 8);
                out.channels = le16(b + o + 10);
                out.rate = le32(b + o + 12);
                out.blockAlign = le16(b + o + 20);
                out.bits = le16(b + o + 22);
                haveFmt = true;
            }
            else if (std::memcmp(b + o, "data", 4) == 0 && !haveData)
            {
                out.dataOffset = static_cast<uint32_t>(o + 8);
                const uint64_t available = length - (o + 8);
                out.dataBytes = static_cast<uint32_t>(chunk < available ? chunk : available);
                haveData = true;
            }
            o += 8u + static_cast<uint64_t>(chunk) + (chunk & 1u);       // 64-bit: a chunk size near 0xffffffff must not wrap to 0 (endless loop)
        }
        return haveFmt && haveData;
    }

    bool isPlayablePcm(const WavInfo &info)
    {
        return info.formatTag == 1 && info.bits == 16 && (info.channels == 1 || info.channels == 2) && info.rate != 0 && info.blockAlign == 2 * info.channels;
    }

    bool looksLikeMp3(const void *image, size_t size)
    {
        if (image == nullptr || size < 4)
            return false;
        const uint8_t *b = static_cast<const uint8_t *>(image);
        if (std::memcmp(b, "ID3", 3) == 0)
            return true;
        // a frame sync within the first 4 KiB (17 of the game's MP3 files have 417 zero bytes before the first frame)
        const size_t limit = size < 4096 ? size : 4096;
        for (size_t i = 0; i + 1 < limit; ++i)
        {
            if (b[i] == 0xff && (b[i + 1] & 0xe0) == 0xe0 && ((b[i + 1] >> 1) & 3) != 0)
                return true;
            if (b[i] != 0)
                break;
        }
        return false;
    }

    int32_t fileType(const void *image, size_t size)
    {
        WavInfo info;
        if (parseWav(image, size, info))
        {
            if (info.formatTag == 1) return FT_DIGITAL;
            if (info.formatTag == 0x11) return FT_IMA_ADPCM;
            if (info.formatTag == 0x55) return FT_MP3;
            return FT_UNKNOWN;
        }
        return looksLikeMp3(image, size) ? FT_MP3 : FT_UNKNOWN;
    }

    int32_t wavInfo(const void *image, MilesSoundInfo *info)
    {
        WavInfo w;
        if (info == nullptr || !parseWav(image, 0, w))
            return 0;
        const uint8_t *b = static_cast<const uint8_t *>(image);
        info->format = w.formatTag;
        info->data_ptr = b + w.dataOffset;
        info->data_len = w.dataBytes;
        info->rate = w.rate;
        info->bits = w.bits;
        info->channels = w.channels;
        // the samples of all channels (measured: a stereo image of 1000 frames gives 2000, a mono one of 4000 frames 4000)
        info->samples = w.bits >= 8 ? w.dataBytes / (w.bits / 8u) : 0;
        info->block_size = w.blockAlign;
        info->initial_ptr = b + w.dataOffset;
        return 1;
    }
}
