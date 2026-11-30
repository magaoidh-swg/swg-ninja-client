// ParticleIff.h -- IFF helpers shared by the clientParticle data (template) classes.
//
//
// Strictness: the original Iff does not complain about unread bytes at exitChunk/exitForm, but the reconstruction counts them so the real-asset
// census can prove that every byte of every file is understood (ParticleIff::unconsumedBytes() / unconsumedBlocks()).
#ifndef SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEIFF_H
#define SWG_CLIENT_PARTICLE_TEMPLATE_PARTICLEIFF_H

#include "Iff.h"
#include "IffWriter.h"
#include "Tag.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace ParticleIff
{
    // version form / chunk names
    inline Tag tag0000() { return TAG_STR("0000"); }
    inline Tag tag0001() { return TAG_STR("0001"); }
    inline Tag tag0002() { return TAG_STR("0002"); }
    inline Tag tag0003() { return TAG_STR("0003"); }
    Tag tagNumber(int n);   // "0000".."0099"

    // Tag printed the way the loaders' ConvertTagToString loop prints it: non printable bytes become '?'.
    std::string tagName(Tag tag);

    // Required entry: a missing form/chunk is reported through Fatal() and the caller continues with the stream untouched
    // (Fatal normally never returns; the test hooks return).
    bool requireForm(Iff &iff, Tag tag, const char *context);
    bool requireChunk(Iff &iff, Tag tag, const char *context);

    // exitChunk / exitForm that count the bytes / child blocks the loader did not consume.
    void exitChunk(Iff &iff);
    void exitForm(Iff &iff);

    // census counters
    size_t unconsumedBytes();
    size_t unconsumedBlocks();
    void   resetCounters();

    inline bool read_bool8(Iff &iff) { return iff.read_uint8() != 0; }

    // The write side of the editor-only write() functions.  This is the shared IffWriter (src/shared/utility/services: the block
    // framing, size patching, forms / chunks, strings and the complete-block insert of the WaveForm images) with the two particle-specific conveniences on top:
    //   insertChunkData(uint8_t) writes one byte (the shared writer selects its 4 byte int overload for an unsigned char unless the template form is named), and
    //   insertChunkString(NULL) writes the empty string (the original would read through NULL; no particle write passes NULL).
    class Writer : public IffWriter
    {
    public:
        using IffWriter::insertChunkData;
        using IffWriter::insertChunkString;
        void insertChunkData(uint8_t v) { IffWriter::insertChunkData<uint8_t>(v); }
        void insertChunkString(const char *s) { IffWriter::insertChunkString(s ? s : ""); }
        const std::vector<uint8_t> &bytes() const { return data(); }
        bool isClosed() const { return isBalanced(); }
    };
}

#endif
