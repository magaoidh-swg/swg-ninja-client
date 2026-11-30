// SkeletalAnimationCommon.h -- shared helpers of the clientSkeletalAnimation data library.
//
//
// Strict IFF reading: the original leaves unread children/bytes of a FORM/chunk behind when it exits (Iff::exitForm /
// exitChunk skip them).  Every shipped file is consumed completely, so these helpers REQUIRE full consumption: that is how
// the full-population test proves that the loaders understand every byte of every .skt/.ans file.  Since they are forwarding shims over
// the one strict reader in sharedFile (src/shared/sharedFile/strict/StrictIff.h); this library only supplies its failure style (SkeletalAnimationError).
//
// DEVIATION (KFAT 0002/0003 and CKAT 0001 loaders): "<count> with no data" -- an INFO channel/static count > 0 whose AROT/SROT/ATRN/STRN block
// is absent throws here.
// the vector empty, so a later channel lookup reads out of bounds).  No shipped file triggers it (verified by the census).
#ifndef SWG_CLIENT_SKELETALANIMATION_COMMON_H
#define SWG_CLIENT_SKELETALANIMATION_COMMON_H

#include "Iff.h"
#include "../../shared/sharedFile/strict/StrictIff.h"
#include "Quaternion.h"
#include "Vector.h"
#include "Transform.h"
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

struct SkeletalAnimationError : std::runtime_error
{
    explicit SkeletalAnimationError(const std::string &m) : std::runtime_error(m) {}
};

namespace SkelIff
{
    // the failure style of this library: SkeletalAnimationError, full consumption always required
    inline const StrictIff::Policy &policy()
    {
        static const StrictIff::Policy s_policy = {
            [](const std::string &message) { throw SkeletalAnimationError(message); },
            nullptr
        };
        return s_policy;
    }

    // 4 characters of a version tag ("0003"), '?' for non-printables (isprint loop in every version Fatal)
    inline std::string describe(Tag t) { return StrictIff::describe(t); }

    inline void enterForm(Iff &iff, Tag name) { StrictIff::enterForm(iff, name, policy()); }                     // required FORM `name`      (Iff::enterForm(name) default non-optional)
    inline bool enterOptionalForm(Iff &iff, Tag name) { return StrictIff::enterOptionalForm(iff, name); }       // Iff::enterForm(name, true)
    inline void exitForm(Iff &iff) { StrictIff::exitForm(iff, policy()); }                                       // throws if children remain
    inline void enterChunk(Iff &iff, Tag name) { StrictIff::enterChunk(iff, name, policy()); }                   // required chunk
    inline bool enterOptionalChunk(Iff &iff, Tag name) { return StrictIff::enterOptionalChunk(iff, name); }     // Iff::enterChunk(name, true)
    inline void exitChunk(Iff &iff) { StrictIff::exitChunk(iff, policy()); }                                     // throws if payload bytes remain

    // Iff::read_floatQuaternion: four floats in the order w, x, y, z
    Quaternion readQuaternion(Iff &iff);
    // Iff::read_floatVector: three floats x, y, z
    Vector readVector(Iff &iff);
    // Iff::read_floatTransform: 3 rows of 4 floats (row-major matrix[3][4])
    Transform readTransform(Iff &iff);
    // Iff::read_string
    std::string readString(Iff &iff);

    // The original opens template files through the global TreeFile (Iff(const char *fileName) -> TreeFile::open).
    // The reconstruction keeps the VFS out of this library: the application installs a reader once (SkeletalAnimationFiles).
    typedef bool (*FileReader)(const char *logicalPath, std::vector<uint8_t> &bytes);
    void setFileReader(FileReader reader);
    FileReader getFileReader();
    // Reads `logicalPath` through the installed reader; throws SkeletalAnimationError when none is installed or the file is missing.
    std::vector<uint8_t> readFile(const std::string &logicalPath);
}

#endif
