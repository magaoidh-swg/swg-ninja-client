// StateGraphCommon.h -- shared helpers of the animation state graph library (.ash state hierarchies, .lat logical animation tables).
//
//
// Error policy (same as the clientSkeletalAnimation data library of this repository, SkeletalAnimationCommon.h): a Fatal() of the original that
// reports bad data throws SkeletalAnimationError instead of ending the process, so that a census over every shipped file can report each failure.
// Warning() of the original stays Warning().  Strict IFF consumption (SkelIff::exitForm / exitChunk) is used exactly like the skeletal animation data
// loaders: the original leaves unread children behind; a shipped file that leaves some behind is reported by the census.
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_COMMON_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_COMMON_H

#include "CrcStrings.h"
#include "Iff.h"
#include "SkeletalAnimationCommon.h"
#include "Fatal.h"

#include <cstddef>
#include <set>
#include <string>

namespace StateGraph
{
    // Formats and throws SkeletalAnimationError (the original's Fatal(), which ends the process).
    [[noreturn]] void dataFatal(const char *format, ...);

    // "UNIMPLEMENTED" marker: logs through Log::write and throws SkeletalAnimationError.
    [[noreturn]] void unimplemented(const char *what);

    // Trailing-space trim used by every logical animation name loaded from an IFF file (the loop
    //   for (i = strlen(buf) - 2 ...; i >= 0 && buf[i] == ' '; --i); buf[i + 1] = 0).
    void trimTrailingSpaces(std::string &text);

    // Iff::read_string into the fixed stack buffer of the loaders (char buffer[1024] everywhere, char buffer[2048] in LogicalAnimationTableTemplate::load_0000
    // The loaders pass sizeof(buffer) - 1 as the maximum, but the release Iff::read_string ignores it and copies up to the NUL: a
    // longer string overruns the stack buffer (undefined behaviour).  The reconstruction reads strings that fit exactly as the original does and reports a
    // data error for a string that does not fit (length >= bufferSize).
    std::string readBoundedString(Iff &iff, size_t bufferSize = 1024);

    // Tags used by the .ash / .lat formats
    extern const Tag TAG_ASHT, TAG_LATT, TAG_0000, TAG_0001, TAG_0002;
    extern const Tag TAG_AGPS, TAG_AGRP, TAG_ACTN, TAG_MVAC, TAG_ACTS, TAG_INFO, TAG_LANS, TAG_LOCA, TAG_GAGR, TAG_DAGR, TAG_LNKS, TAG_CHLD, TAG_STAT, TAG_LINK, TAG_ANIM;
}

namespace StateGraph
{
    // std::equal_range exactly as it is compiled into the original client (STLport / SGI), reduced to what every caller does with it: the FIRST element of the
    // equal range, or `last` when the range is empty.  The search halves the range; when the middle element is equivalent to the key the lower bound is taken in
    // [first, middle).  On a vector that is ordered by the comparison (what the shipped files contain) this is the first equivalent element; on an unordered vector
    // the result depends on this exact algorithm, which is why it is reproduced instead of calling std::lower_bound.
    //   elemLess(element, key) / keyLess(key, element)
    template <class It, class Key, class ElemLess, class KeyLess>
    It equalRangeFirst(It first, It last, const Key &key, ElemLess elemLess, KeyLess keyLess)
    {
        std::ptrdiff_t length = last - first;
        while (length > 0)
        {
            const std::ptrdiff_t half = length >> 1;
            const It middle = first + half;
            if (elemLess(*middle, key))
            {
                first = middle + 1;
                length = length - half - 1;
            }
            else if (keyLess(key, *middle))
            {
                length = half;
            }
            else
            {
                It left = first;
                std::ptrdiff_t count = middle - first;
                while (count > 0)
                {
                    const std::ptrdiff_t h = count >> 1;
                    if (elemLess(left[h], key))
                    {
                        left += h + 1;
                        count -= h + 1;
                    }
                    else
                        count = h;
                }
                return left;
            }
        }
        return last;
    }
}

typedef std::set<CrcLowerString> CrcLowerStringSet;

#endif
