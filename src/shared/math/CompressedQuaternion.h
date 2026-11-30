// CompressedQuaternion.h -- 32-bit packed unit quaternion used by skeletal animation (x:11 y:11 z:10 bits, w derived).
#ifndef SWG_SHARED_MATH_COMPRESSEDQUATERNION_H
#define SWG_SHARED_MATH_COMPRESSEDQUATERNION_H

#include "Quaternion.h"
#include <cstdint>
#include <vector>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class CompressedQuaternion
{
public:
    typedef std::vector<Quaternion>           QuaternionVector;
    typedef std::vector<CompressedQuaternion> CompressedQuaternionVector;

    // idempotent: recomputes the factor/base tables
    static void install();
    static bool isInstalled();

    static uint8_t getOptimalCompressionFormat(float minValue, float maxValue);
    static void getOptimalCompressionFormat(const QuaternionVector &sourceRotations, uint8_t &xFormat, uint8_t &yFormat, uint8_t &zFormat);
    static void compressRotations(const QuaternionVector &sourceRotations, uint8_t xFormat, uint8_t yFormat, uint8_t zFormat, CompressedQuaternionVector &compressedRotations);

    explicit CompressedQuaternion(uint32_t compressedValue = 0) : m_data(compressedValue) {}
    CompressedQuaternion(const Quaternion &q, uint8_t xFormat, uint8_t yFormat, uint8_t zFormat);
    CompressedQuaternion(float w, float x, float y, float z, uint8_t xFormat, uint8_t yFormat, uint8_t zFormat);

    Quaternion expand(uint8_t xFormat, uint8_t yFormat, uint8_t zFormat) const;
    void expand(uint8_t xFormat, uint8_t yFormat, uint8_t zFormat, Quaternion &destination) const;
    void expand(uint8_t xFormat, uint8_t yFormat, uint8_t zFormat, float &w, float &x, float &y, float &z) const;
    uint32_t getCompressedValue() const { return m_data; }

private:
    uint32_t m_data;
};

SWG_PORTABLE_LAYOUT(sizeof(CompressedQuaternion) == 4, "CompressedQuaternion is one packed dword");

#endif
