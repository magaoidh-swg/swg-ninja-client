// AppearanceCommon.cpp -- see AppearanceCommon.h.
#include "AppearanceCommon.h"
#include <cctype>

namespace swg_empirical {

namespace ApprIff
{
    // describe / versionOf / enterForm / enterVersionForm / exitForm / enterChunk / exitChunk: inline shims over StrictIff (AppearanceCommon.h)

    Tag readTag(Iff &iff) { return iff.read_uint32(); }
    Vector readVector(Iff &iff)
    {
        Vector v;
        v.x = iff.read_float();
        v.y = iff.read_float();
        v.z = iff.read_float();
        return v;
    }

    Transform readTransform(Iff &iff)
    {
        Transform t;
        for (int y = 0; y < 3; ++y)
            for (int x = 0; x < 4; ++x) t.matrix[y][x] = iff.read_float();
        return t;
    }

    std::string readString(Iff &iff, bool lenient)
    {
        std::string s;
        for (;;)
        {
            if (lenient && iff.getChunkLengthLeft() == 0) break;
            char c = (char)iff.read_uint8();
            if (!c) break;
            s += c;
        }
        return s;
    }

    std::string appearancePath(const std::string &n)
    {
        std::string l = normalizePath(n);
        return l.compare(0, 11, "appearance/") == 0 ? l : "appearance/" + l;
    }

    std::string normalizePath(const std::string &s)
    {
        std::string r = s;
        for (char &c : r)
        {
            if (c == '\\') c = '/';
            else c = (char)std::tolower((unsigned char)c);
        }
        return r;
    }
}

IndexedTriangleList ApprIff::readIndexedTriangleList(Iff &iff)
{
    using namespace ApprIff;
    IndexedTriangleList l;
    enterForm(iff, TAG(I, D, T, L));
    int ver = enterVersionForm(iff);
    if (ver != 0) throw AppearanceError("IDTL version " + std::to_string(ver));
    enterChunk(iff, TAG(V, E, R, T));
    if (iff.getChunkLengthLeft() % 12) throw AppearanceError("IDTL VERT size");
    size_t n = iff.getChunkLengthLeft() / 12;
    l.getVertices().reserve(n);
    for (size_t i = 0; i < n; ++i) l.getVertices().push_back(readVector(iff));
    exitChunk(iff);
    enterChunk(iff, TAG(I, N, D, X));
    if (iff.getChunkLengthLeft() % 4) throw AppearanceError("IDTL INDX size");
    n = iff.getChunkLengthLeft() / 4;
    l.getIndices().reserve(n);
    for (size_t i = 0; i < n; ++i) l.getIndices().push_back(iff.read_int32());
    exitChunk(iff);
    exitForm(iff);
    exitForm(iff);
    return l;
}

} // namespace swg_empirical