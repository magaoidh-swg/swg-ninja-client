// StateGraphCommon.cpp -- see StateGraphCommon.h.
#include "StateGraphCommon.h"
#include "Log.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace StateGraph
{
    const Tag TAG_ASHT = TAG(A, S, H, T);
    const Tag TAG_LATT = TAG(L, A, T, T);
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");
    const Tag TAG_0002 = TAG_STR("0002");
    const Tag TAG_AGPS = TAG(A, G, P, S);
    const Tag TAG_AGRP = TAG(A, G, R, P);
    const Tag TAG_ACTN = TAG(A, C, T, N);
    const Tag TAG_MVAC = TAG(M, V, A, C);
    const Tag TAG_ACTS = TAG(A, C, T, S);
    const Tag TAG_INFO = TAG(I, N, F, O);
    const Tag TAG_LANS = TAG(L, A, N, S);
    const Tag TAG_LOCA = TAG(L, O, C, A);
    const Tag TAG_GAGR = TAG(G, A, G, R);
    const Tag TAG_DAGR = TAG(D, A, G, R);
    const Tag TAG_LNKS = TAG(L, N, K, S);
    const Tag TAG_CHLD = TAG(C, H, L, D);
    const Tag TAG_STAT = TAG(S, T, A, T);
    const Tag TAG_LINK = TAG(L, I, N, K);
    const Tag TAG_ANIM = TAG(A, N, I, M);

    void dataFatal(const char *format, ...)
    {
        char buffer[1024];
        va_list args;
        va_start(args, format);
        std::vsnprintf(buffer, sizeof(buffer), format, args);
        va_end(args);
        buffer[sizeof(buffer) - 1] = '\0';
        throw SkeletalAnimationError(buffer);
    }

    void unimplemented(const char *what)
    {
        Log::write("UNIMPLEMENTED %s", what);
        throw SkeletalAnimationError(std::string("UNIMPLEMENTED: ") + what);
    }

    void trimTrailingSpaces(std::string &text)
    {
        size_t length = text.size();
        while (length > 0 && text[length - 1] == ' ')
            --length;
        text.resize(length);
    }

    std::string readBoundedString(Iff &iff, size_t bufferSize)
    {
        std::string text = iff.read_string();
        if (text.size() >= bufferSize)
            dataFatal("string of %u characters does not fit the %u byte buffer of the loader (the original overruns its stack buffer)",
                      static_cast<unsigned>(text.size()), static_cast<unsigned>(bufferSize));
        return text;
    }
}
