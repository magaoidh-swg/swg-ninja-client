// ClientObjectIff.h -- the strict Iff entry points the clientObject / clientGraphics appearance loaders use.
//
#ifndef SWG_CLIENT_OBJECT_IFF_H
#define SWG_CLIENT_OBJECT_IFF_H

#include "Fatal.h"
#include "Iff.h"
#include "Tag.h"
#include "Transform.h"
#include "Vector.h"

#include <cstdio>
#include <string>

namespace ClientObjectIff
{
    inline std::string tagName(Tag tag)
    {
        char b[5] = { static_cast<char>(tag >> 24), static_cast<char>(tag >> 16), static_cast<char>(tag >> 8), static_cast<char>(tag), 0 };
        return b;
    }

    // enterForm(tag, optional=false): the next child must be that FORM
    inline void requireForm(Iff &iff, Tag tag)
    {
        if (!iff.enterForm(tag))
            Fatal("Iff: could not enter form %s", tagName(tag).c_str());
    }
    inline void requireChunk(Iff &iff, Tag tag)
    {
        if (!iff.enterChunk(tag))
            Fatal("Iff: could not enter chunk %s", tagName(tag).c_str());
    }
    // enterForm() with no name: "any form" (Iff::enterForm(0, false))
    inline void requireAnyForm(Iff &iff)
    {
        if (iff.atEndOfForm() || !iff.isCurrentForm())
            Fatal("Iff: could not enter any form");
        iff.enterForm();
    }

    inline Vector readVector(Iff &iff)
    {
        const float x = iff.read_float();
        const float y = iff.read_float();
        const float z = iff.read_float();
        return Vector(x, y, z);
    }
    // read_floatTransform: three rows of four floats, translation in column 3 (row-major matrix[y][x])
    inline Transform readTransform(Iff &iff)
    {
        Transform t(Transform::IF_none);
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 4; ++col)
                t.matrix[row][col] = iff.read_float();
        return t;
    }
}

#endif
