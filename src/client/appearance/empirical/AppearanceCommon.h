// AppearanceCommon.h -- shared helpers for the static-appearance loaders (strict IFF reading).
// Math types (Vector, Sphere, AxialBox, Transform, IndexedTriangleList) are the sharedMath classes (src/shared/math).
#ifndef SWG_APPEARANCE_COMMON_H
#define SWG_APPEARANCE_COMMON_H

#include "Iff.h"
#include "../../../shared/sharedFile/strict/StrictIff.h"
#include "AxialBox.h"
#include "IndexedTriangleList.h"
#include "Sphere.h"
#include "Transform.h"
#include "Vector.h"
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace swg_empirical {

struct AppearanceError : std::runtime_error
{
    explicit AppearanceError(const std::string &m) : std::runtime_error(m) {}
};

namespace ApprIff
{
    // The enter / exit / tag / version helpers are forwarding shims over the one strict reader in sharedFile
    // (src/shared/sharedFile/strict/StrictIff.h); this library only supplies its failure style (AppearanceError).
    inline const StrictIff::Policy &policy()
    {
        static const StrictIff::Policy s_policy = {
            [](const std::string &message) { throw AppearanceError(message); },
            nullptr
        };
        return s_policy;
    }

    // version digits of a 4-character version tag ("0005" -> 5); throws if not four digits
    inline int versionOf(Tag t) { return StrictIff::versionOf(t, policy()); }
    inline std::string describe(Tag t) { return StrictIff::describe(t); }

    inline void enterForm(Iff &iff, Tag name) { StrictIff::enterForm(iff, name, policy()); }                      // required FORM `name`
    inline bool enterOptionalForm(Iff &iff, Tag name) { return StrictIff::enterOptionalForm(iff, name); }        // enters if the next child is FORM `name`
    inline int  enterVersionForm(Iff &iff) { return StrictIff::enterVersionForm(iff, policy()); }                // enters the next child, which must be a FORM with a numeric version tag; returns the version
    inline void exitForm(Iff &iff) { StrictIff::exitForm(iff, policy()); }                                        // throws if children remain
    inline void enterChunk(Iff &iff, Tag name) { StrictIff::enterChunk(iff, name, policy()); }                    // required chunk
    inline bool enterOptionalChunk(Iff &iff, Tag name) { return StrictIff::enterOptionalChunk(iff, name); }
    inline void exitChunk(Iff &iff) { StrictIff::exitChunk(iff, policy()); }                                      // throws if payload bytes remain

    Tag         readTag(Iff &iff);                      // tag stored little-endian in chunk data (e.g. bytes "NIAM" == Tag MAIN)
    Vector      readVector(Iff &iff);
    Transform   readTransform(Iff &iff);                // 3x4 floats, read order: row y, column x
    // FORM IDTL 0000 (VERT + INDX): the triangle soup of radar/test/write shapes and mesh extents (CMSH)
    IndexedTriangleList readIndexedTriangleList(Iff &iff);
    std::string readString(Iff &iff, bool lenient = false);   // NUL terminated; lenient: may run to the end of the chunk
    std::string normalizePath(const std::string &s);          // '\' -> '/', lower case
    // FileName(P_appearance, name): references inside .apt/.lod/.cmp are relative to "appearance/" unless they already start with it
    std::string appearancePath(const std::string &name);
}

} // namespace swg_empirical

#endif
