// ParticleIff.cpp -- see ParticleIff.h.
#include "ParticleIff.h"
#include "Fatal.h"

namespace
{
    size_t s_unconsumedBytes = 0;
    size_t s_unconsumedBlocks = 0;
}

namespace ParticleIff
{
    Tag tagNumber(int n)
    {
        char s[5] = { '0', '0', '0', '0', 0 };
        s[3] = static_cast<char>('0' + n % 10);
        s[2] = static_cast<char>('0' + (n / 10) % 10);
        return TAG_STR(s);
    }

    std::string tagName(Tag tag)
    {
        std::string s(4, '?');
        for (int i = 0; i < 4; ++i)
        {
            const unsigned char c = static_cast<unsigned char>(tag >> (24 - 8 * i));
            if (c >= 32 && c < 127)
                s[static_cast<size_t>(i)] = static_cast<char>(c);
        }
        return s;
    }

    bool requireForm(Iff &iff, Tag tag, const char *context)
    {
        if (iff.enterForm(tag))
            return true;
        Fatal("%s: expected FORM %s", context, tagName(tag).c_str());
        return false;
    }

    bool requireChunk(Iff &iff, Tag tag, const char *context)
    {
        if (iff.enterChunk(tag))
            return true;
        Fatal("%s: expected chunk %s", context, tagName(tag).c_str());
        return false;
    }

    void exitChunk(Iff &iff)
    {
        s_unconsumedBytes += iff.getChunkLengthLeft();
        iff.exitChunk();
    }

    void exitForm(Iff &iff)
    {
        s_unconsumedBlocks += iff.getNumberOfBlocksLeft();
        iff.exitForm();
    }

    size_t unconsumedBytes() { return s_unconsumedBytes; }
    size_t unconsumedBlocks() { return s_unconsumedBlocks; }
    void resetCounters()
    {
        s_unconsumedBytes = 0;
        s_unconsumedBlocks = 0;
    }
}
