// SkeletalAnimationCommon.cpp -- see SkeletalAnimationCommon.h.
#include "SkeletalAnimationCommon.h"

// the enter / exit family and describe() are inline forwarders to the shared strict reader (SkeletalAnimationCommon.h)

Quaternion SkelIff::readQuaternion(Iff &iff)
{
    const float w = iff.read_float();
    const float x = iff.read_float();
    const float y = iff.read_float();
    const float z = iff.read_float();
    return Quaternion(w, x, y, z);
}

Vector SkelIff::readVector(Iff &iff)
{
    const float x = iff.read_float();
    const float y = iff.read_float();
    const float z = iff.read_float();
    return Vector(x, y, z);
}

Transform SkelIff::readTransform(Iff &iff)
{
    Transform t;
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 4; ++column)
            t.matrix[row][column] = iff.read_float();
    return t;
}

std::string SkelIff::readString(Iff &iff) { return iff.read_string(); }

namespace
{
    SkelIff::FileReader s_fileReader = nullptr;
}

void SkelIff::setFileReader(FileReader reader) { s_fileReader = reader; }
SkelIff::FileReader SkelIff::getFileReader() { return s_fileReader; }

std::vector<uint8_t> SkelIff::readFile(const std::string &logicalPath)
{
    if (!s_fileReader)
        throw SkeletalAnimationError("no file reader installed (SkelIff::setFileReader) while opening " + logicalPath);
    std::vector<uint8_t> bytes;
    if (!s_fileReader(logicalPath.c_str(), bytes))
        throw SkeletalAnimationError("cannot open " + logicalPath);
    return bytes;
}
