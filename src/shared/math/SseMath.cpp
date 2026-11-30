// SseMath.cpp -- see SseMath.h.
//
// The four transform helpers are SSE code in the client: each loads the three matrix rows (movaps), builds
//   (vector.x, vector.y, vector.z, w) * row_i * scale        (two mulps: every product is rounded to float32)
// in a static scratch area and then sums the lanes with x87 adds (extended precision, the sum
// is rounded once when it is stored).  w is 1 for position terms and 0 for pure rotations.  The order of
// the sum is
//     result = ((lane3 + lane2) + lane1) + lane0        (translation lane first)
// and for the "Add" variant the existing destination value is added right after the translation lane.
#include "SseMath.h"
#include "X87Precision.h"

#if defined(_MSC_VER)
#include <intrin.h>
#endif

namespace
{
    // one lane: float32 product with the vertex component, then float32 product with the scale
    inline float lane(float vertex, float matrix, float scale)
    {
        const float p = vertex * matrix;
        return p * scale;
    }

    // x87 sum of floats: every `fadd dword` rounds to the precision control (extended precision modelled with double, rounded per operation),
    // the sum is rounded to float once when it is stored
    inline float sum3(const X87::Rounder &q, float a, float b, float c) { return static_cast<float>(q(q(static_cast<double>(a) + b) + c)); }
    inline float sum4(const X87::Rounder &q, float a, float b, float c, float d) { return static_cast<float>(q(q(q(static_cast<double>(a) + b) + c) + d)); }
    inline float sum5(const X87::Rounder &q, float a, float b, float c, float d, float e) { return static_cast<float>(q(q(q(q(static_cast<double>(a) + b) + c) + d) + e)); }
}

bool SseMath::canDoSseMath()
{
#if defined(_MSC_VER)
    int info[4];
    __cpuid(info, 1);
    const unsigned edx = static_cast<unsigned>(info[3]);
    return ((edx >> 25) & 1u) != 0 && ((edx >> 24) & 1u) != 0;
#else
    return false;
#endif
}

Vector SseMath::rotateTranslateScale_l2p(const Transform &t, const Vector &v, float scale)
{
    const X87::Rounder q;
    const float(&m)[3][4] = t.matrix;
    Vector r;
    float *out[3] = {&r.x, &r.y, &r.z};
    for (int i = 0; i < 3; ++i)
        *out[i] = sum4(q, lane(1.0f, m[i][3], scale), lane(v.z, m[i][2], scale), lane(v.y, m[i][1], scale), lane(v.x, m[i][0], scale));
    return r;
}

// w = 0: the translation lane is not summed
Vector SseMath::rotateScale_l2p(const Transform &t, const Vector &v, float scale)
{
    const X87::Rounder q;
    const float(&m)[3][4] = t.matrix;
    Vector r;
    float *out[3] = {&r.x, &r.y, &r.z};
    for (int i = 0; i < 3; ++i)
        *out[i] = sum3(q, lane(v.z, m[i][2], scale), lane(v.y, m[i][1], scale), lane(v.x, m[i][0], scale));
    return r;
}

// position with translation, normal rotation only
void SseMath::skinPositionNormal_l2p(const Transform &t, const Vector &p, const Vector &n, float scale, Vector &destPosition, Vector &destNormal)
{
    destPosition = rotateTranslateScale_l2p(t, p, scale);
    destNormal = rotateScale_l2p(t, n, scale);
}

// accumulate into the destination (it joins the sum right after the translation lane for the position
// and after the z lane for the normal)
void SseMath::skinPositionNormalAdd_l2p(const Transform &t, const Vector &p, const Vector &n, float scale, Vector &destPosition, Vector &destNormal)
{
    const X87::Rounder q;
    const float(&m)[3][4] = t.matrix;
    float *pos[3] = {&destPosition.x, &destPosition.y, &destPosition.z};
    float *nor[3] = {&destNormal.x, &destNormal.y, &destNormal.z};
    for (int i = 0; i < 3; ++i)
        *pos[i] = sum5(q, lane(1.0f, m[i][3], scale), *pos[i], lane(p.z, m[i][2], scale), lane(p.y, m[i][1], scale), lane(p.x, m[i][0], scale));
    for (int i = 0; i < 3; ++i)
        *nor[i] = sum4(q, lane(n.z, m[i][2], scale), *nor[i], lane(n.y, m[i][1], scale), lane(n.x, m[i][0], scale));
}
