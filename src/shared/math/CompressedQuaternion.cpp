// CompressedQuaternion.cpp -- see CompressedQuaternion.h.
#include "CompressedQuaternion.h"
#include "MathCommon.h"
#include "X87Precision.h"

#include <algorithm>
#include <limits>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    // Table.  formatId / baseIndexMask / baseCount / baseSeparation are initialised data in the
    // image; the four factors are computed by install.
    struct FormatPrecisionInfo
    {
        uint8_t formatId;
        uint8_t baseIndexMask;
        int     baseCount;
        float   baseSeparation;
        float   compressFactorElevenBit;
        float   expandFactorElevenBit;
        float   compressFactorTenBit;
        float   expandFactorTenBit;
    };
    SWG_ORIGINAL_LAYOUT(sizeof(FormatPrecisionInfo) == 28, "FormatPrecisionInfo stride 0x1c");

    // MAKE_BASE_SEPARATION(shift) = 2 / ((1 << shift) + 1)
    FormatPrecisionInfo s_formatPrecisionInfo[7] = {
        {0xfe, 0x00,  1, 2.0f / 2.0f,   0, 0, 0, 0},
        {0xfc, 0x01,  2, 2.0f / 3.0f,   0, 0, 0, 0},
        {0xf8, 0x03,  4, 2.0f / 5.0f,   0, 0, 0, 0},
        {0xf0, 0x07,  8, 2.0f / 9.0f,   0, 0, 0, 0},
        {0xe0, 0x0f, 16, 2.0f / 17.0f,  0, 0, 0, 0},
        {0xc0, 0x1f, 32, 2.0f / 33.0f,  0, 0, 0, 0},
        {0x80, 0x3f, 64, 2.0f / 65.0f,  0, 0, 0, 0},
    };
    const int kMaxBaseShiftCount = 6;
    const int kMaxFormatValue = 254;

    // Table (stride 8)
    struct FormatData { float baseValue; uint8_t formatPrecisionIndex; };
    FormatData s_formatData[kMaxFormatValue + 1];
    bool s_installed = false;

    const uint32_t kValueMaskElevenBit = 0x3ff;   // cs_valueMaskElevenBit
    const uint32_t kSignBitElevenBit   = 0x400;
    const uint32_t kValueMaskTenBit    = 0x1ff;
    const uint32_t kSignBitTenBit      = 0x200;
    const uint32_t kXShift = 21, kYShift = 10;

    // range covered by a format with 2^shift bases
    // The original returns the quotient as an x87 extended value (never rounded to float).
    // (`fild; fdivr 4.0f`: rounded to the x87 precision control)
    double calculateRange(int baseShiftCount)
    {
        const X87::Rounder q;
        return q(4.0 / static_cast<double>((1 << (baseShiftCount & 0x1f)) + 1));
    }

}

namespace
{
    // TenBit / ElevenBit.  d = (v - base) or (base - v) is stored to a float; the
    // magnitude used is (0 < d) ? d : 0 (fcomp against 0.0f, so a NaN d becomes 0); the product with the compress
    // factor stays in an x87 register (53-bit) and is truncated by __ftol (int64, low dword used); values >= the
    // clamp are clamped (unsigned "jb").
    uint32_t compressMagnitude(float d, float factor, uint32_t clampValue)
    {
        const X87::Rounder q;
        const float m = (0.0f < d) ? d : 0.0f;
        const uint32_t raw = static_cast<uint32_t>(static_cast<int64_t>(q(static_cast<double>(factor) * m)));   // fmul rounds to the precision control
        return raw < clampValue ? raw : clampValue;
    }

    uint32_t compressTenBit(const FormatData &fd, float v)
    {
        const float factor = s_formatPrecisionInfo[fd.formatPrecisionIndex].compressFactorTenBit;
        if (fd.baseValue <= v)   // "test ah,1 / jne": v < base (or unordered) takes the negative branch
            return compressMagnitude(v - fd.baseValue, factor, 0x1ffu);
        return compressMagnitude(fd.baseValue - v, factor, 0x1ffu) | kSignBitTenBit;
    }

    uint32_t compressElevenBit(const FormatData &fd, float v)
    {
        const float factor = s_formatPrecisionInfo[fd.formatPrecisionIndex].compressFactorElevenBit;
        if (fd.baseValue <= v)
            return compressMagnitude(v - fd.baseValue, factor, 0x3ffu);
        return compressMagnitude(fd.baseValue - v, factor, 0x3ffu) | kSignBitElevenBit;
    }

    // base +/- (compressed & 0x1ff) * expandFactorTenBit  (x87: float10 product, result as float10)
    // (the result is returned in an x87 register; callers round it when they store it)
    double expandTenBit(const FormatData &fd, uint32_t compressed)
    {
        const X87::Rounder q;
        const double f = s_formatPrecisionInfo[fd.formatPrecisionIndex].expandFactorTenBit;
        const double mag = q(static_cast<double>(compressed & kValueMaskTenBit) * f);
        return (compressed & kSignBitTenBit) ? q(fd.baseValue - mag) : q(mag + fd.baseValue);
    }

    double expandElevenBit(const FormatData &fd, uint32_t compressed)
    {
        const X87::Rounder q;
        const double f = s_formatPrecisionInfo[fd.formatPrecisionIndex].expandFactorElevenBit;
        const double mag = q(static_cast<double>(compressed & kValueMaskElevenBit) * f);
        return (compressed & kSignBitElevenBit) ? q(fd.baseValue - mag) : q(mag + fd.baseValue);
    }

    void findClosestBase(int baseShiftCount, float midpoint, int &baseIndex, float &baseValue)
    {
        const X87::Rounder q;
        const int   baseCount = s_formatPrecisionInfo[baseShiftCount].baseCount;
        const float baseSeparation = s_formatPrecisionInfo[baseShiftCount].baseSeparation;
        float closestDistance = std::numeric_limits<float>::max();
        float closestValue = std::numeric_limits<float>::max();
        int   closestIndex = -1;
        for (int i = 0; i < baseCount; ++i)
        {
            // fild (i+1) / fmul separation / fsub 1.0f; the test value and |test - midpoint| stay in x87
            // registers for the comparison and are rounded to float only when they become the new best.
            const double testValue = q(q(static_cast<double>(i + 1) * baseSeparation) - 1.0);
            const double distance = std::fabs(q(testValue - midpoint));
            if (distance < static_cast<double>(closestDistance))
            {
                closestDistance = static_cast<float>(distance);
                closestValue = static_cast<float>(testValue);
                closestIndex = i;
            }
            else
                break;   // moving away
        }
        baseIndex = closestIndex;
        baseValue = closestValue;
    }

    int findBaseShiftCountCoveringRange(float range)
    {
        for (int shift = kMaxBaseShiftCount; shift >= 0; --shift)
            if (static_cast<double>(range) <= calculateRange(shift))
                return shift;
        return -1;
    }

    bool findFormatForRange(int baseShiftCount, float minValue, float maxValue, uint8_t &format)
    {
        int   baseIndex = -1;
        float baseValue = 0.0f;
        const X87::Rounder q;
        // `fsub; fmul 0.5; fadd` in registers, the midpoint is passed as a float
        findClosestBase(baseShiftCount, static_cast<float>(q(q(q(static_cast<double>(maxValue) - minValue) * 0.5) + minValue)), baseIndex, baseValue);
        const double halfRange = q(calculateRange(baseShiftCount) * 0.5);
        if (!(q(static_cast<double>(baseValue) - halfRange) <= minValue))
            return false;
        if (!(maxValue <= q(static_cast<double>(baseValue) + halfRange)))
            return false;
        format = static_cast<uint8_t>(s_formatPrecisionInfo[baseShiftCount].formatId | static_cast<uint8_t>(baseIndex));
        return true;
    }

    uint32_t doCompress(float w, float x, float y, float z, uint8_t xf, uint8_t yf, uint8_t zf)
    {
        if (w < 0.0f)
        {
            x = -x;
            y = -y;
            z = -z;
        }
        const uint32_t xp = compressElevenBit(s_formatData[xf], x);
        const uint32_t yp = compressElevenBit(s_formatData[yf], y);
        const uint32_t zp = compressTenBit(s_formatData[zf], z);
        return zp | ((xp << 11 | yp) << 10);
    }

    void doExpand(uint32_t data, uint8_t xf, uint8_t yf, uint8_t zf, float &w, float &x, float &y, float &z)
    {
        const X87::Rounder q;
        x = static_cast<float>(expandElevenBit(s_formatData[xf], data >> kXShift));
        y = static_cast<float>(expandElevenBit(s_formatData[yf], data >> kYShift));
        const double zExt = expandTenBit(s_formatData[zf], data);   // z stays extended for the w computation
        z = static_cast<float>(zExt);
        // (x*x + y*y) + z*z, then 1 - sum, fsqrt
        w = static_cast<float>(q(std::sqrt(q(1.0 - q(q(q(static_cast<double>(x) * x) + q(static_cast<double>(y) * y)) + q(zExt * zExt))))));
    }
}

void CompressedQuaternion::install()
{
    const X87::Rounder q;
    for (int shift = 0; shift <= kMaxBaseShiftCount; ++shift)
    {
        FormatPrecisionInfo &info = s_formatPrecisionInfo[shift];
        const float baseSeparation = info.baseSeparation;
        const double halfRange = q(calculateRange(shift) * 0.5);
        const double inverse = q(1.0 / halfRange);
        info.compressFactorElevenBit = static_cast<float>(q(1023.0 * inverse));
        info.expandFactorElevenBit   = static_cast<float>(q(halfRange * 0.0009775171f));  // float constant ~1/1023
        info.compressFactorTenBit    = static_cast<float>(q(inverse * 511.0));
        info.expandFactorTenBit      = static_cast<float>(q(halfRange * 0.0019569471f));  // float constant ~1/511
        for (int i = 0; i < info.baseCount; ++i)
        {
            FormatData &fd = s_formatData[(i & 0xff) | info.formatId];
            fd.baseValue = static_cast<float>(q(q(static_cast<double>(i + 1) * baseSeparation) - 1.0));
            fd.formatPrecisionIndex = static_cast<uint8_t>(shift);
        }
    }
    s_installed = true;
}

bool CompressedQuaternion::isInstalled() { return s_installed; }

uint8_t CompressedQuaternion::getOptimalCompressionFormat(float minValue, float maxValue)
{
    int shift = findBaseShiftCountCoveringRange(maxValue - minValue);
    uint8_t format = 0xff;
    for (; shift > -1; --shift)
        if (findFormatForRange(shift, minValue, maxValue, format))
            return format;
    return 0xff;
}

void CompressedQuaternion::getOptimalCompressionFormat(const QuaternionVector &src, uint8_t &xFormat, uint8_t &yFormat, uint8_t &zFormat)
{
    if (src.empty())
    {
        xFormat = yFormat = zFormat = s_formatPrecisionInfo[0].formatId;
        return;
    }
    float minX = std::numeric_limits<float>::max(), maxX = -std::numeric_limits<float>::max();
    float minY = minX, maxY = maxX, minZ = minX, maxZ = maxX;
    for (size_t i = 0; i < src.size(); ++i)
    {
        float x = src[i].x, y = src[i].y, z = src[i].z;
        if (src[i].w < 0.0f)
        {
            x = -x;
            y = -y;
            z = -z;
        }
        minX = std::min(minX, x);
        maxX = std::max(maxX, x);
        minY = std::min(minY, y);
        maxY = std::max(maxY, y);
        minZ = std::min(minZ, z);
        maxZ = std::max(maxZ, z);
    }
    xFormat = getOptimalCompressionFormat(minX, maxX);
    yFormat = getOptimalCompressionFormat(minY, maxY);
    zFormat = getOptimalCompressionFormat(minZ, maxZ);
}

void CompressedQuaternion::compressRotations(const QuaternionVector &src, uint8_t xf, uint8_t yf, uint8_t zf, CompressedQuaternionVector &dst)
{
    dst.clear();
    dst.reserve(src.size());
    for (size_t i = 0; i < src.size(); ++i)
        dst.push_back(CompressedQuaternion(src[i], xf, yf, zf));
}

CompressedQuaternion::CompressedQuaternion(const Quaternion &q, uint8_t xf, uint8_t yf, uint8_t zf)
    : m_data(doCompress(q.w, q.x, q.y, q.z, xf, yf, zf)) {}

CompressedQuaternion::CompressedQuaternion(float w, float x, float y, float z, uint8_t xf, uint8_t yf, uint8_t zf)
    : m_data(doCompress(w, x, y, z, xf, yf, zf)) {}

Quaternion CompressedQuaternion::expand(uint8_t xf, uint8_t yf, uint8_t zf) const
{
    float w = 0.0f, x, y, z;
    doExpand(m_data, xf, yf, zf, w, x, y, z);
    return Quaternion(w, x, y, z);
}

// destination is a float[4] = w,x,y,z, i.e. a Quaternion
void CompressedQuaternion::expand(uint8_t xf, uint8_t yf, uint8_t zf, Quaternion &d) const
{
    doExpand(m_data, xf, yf, zf, d.w, d.x, d.y, d.z);
}

void CompressedQuaternion::expand(uint8_t xf, uint8_t yf, uint8_t zf, float &w, float &x, float &y, float &z) const
{
    doExpand(m_data, xf, yf, zf, w, x, y, z);
}
