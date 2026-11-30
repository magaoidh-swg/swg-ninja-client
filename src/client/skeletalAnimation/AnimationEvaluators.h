// AnimationEvaluators.h -- the keyframe evaluation kernels shared (byte-identical code) by the KFAT and CKAT classes.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_ANIMATIONEVALUATORS_H
#define SWG_CLIENT_SKELETALANIMATION_ANIMATIONEVALUATORS_H

#include "SkeletalAnimationCommon.h"
#include "Quaternion.h"
#include "Transform.h"
#include "Vector.h"
#include <cmath>
#include <climits>
#include <vector>

namespace SkeletalAnimationEvaluators
{
    // CRT ceil followed by __ftol: truncation to int; out of range or NaN gives the x87 "integer indefinite" 0x80000000
    inline int ftolCeil(double value)
    {
        const double c = std::ceil(value);
        if (!(c > -2147483649.0 && c < 2147483648.0))
            return static_cast<int>(0x80000000u);
        return static_cast<int>(c);
    }

    // Key search shared by all evaluators: the cached index is reused only when its key time is <= t (the test is !(keyTime <= t), so NaN
    // restarts at 0 too); then advance while the NEXT key time is <= t, stopping at the last key.
    template <class KeyVector>
    inline int findLowerKeyIndex(const KeyVector &keys, float frameTime, int startKeyIndex)
    {
        if (keys.empty())
            throw SkeletalAnimationError("keyframe evaluation on an empty key vector");
        const int last = static_cast<int>(keys.size()) - 1;
        int lower = startKeyIndex;
        if (lower < 0 || lower > last)
            lower = 0;                                   // (the original would read out of bounds)
        if (!(keys[static_cast<size_t>(lower)].m_frameNumber <= frameTime))
            lower = 0;
        for (; lower < last; ++lower)
            if (frameTime < keys[static_cast<size_t>(lower + 1)].m_frameNumber)
                break;
        return lower;
    }

    // Shared by the KFAT and the CKAT templates: 1/(next.frame - frame), last key 0.
    // fld1; fld next; fsub frame; fdivp; fstp dword
    template <class KeyVector>
    inline void calculateDistanceToNextFrame(KeyVector &keys)
    {
        const size_t keyCount = keys.size();
        if (keyCount == 0)
            throw SkeletalAnimationError("calculateDistanceToNextFrame on an empty key vector");
        for (size_t i = 0; i + 1 < keyCount; ++i)
            keys[i].m_oneOverDistanceToNextKeyframe =
                static_cast<float>(1.0 / (static_cast<double>(keys[i + 1].m_frameNumber) - static_cast<double>(keys[i].m_frameNumber)));
        keys[keyCount - 1].m_oneOverDistanceToNextKeyframe = 0.0f;
    }

    // the evaluation of the original, instruction by instruction:
    //   w  = (upper.frame - t) * oneOver                 (extended)
    //   v  = 1.0 - w                                    (extended)
    //   x  = float( w*lower.x + (double)float(v*upper.x) )
    //   y  = float( w*lower.y + (double)float(v*upper.y) )
    //   z  = float( (double)float(w*lower.z) + v*upper.z )
    template <class VectorKeyVector>
    inline Vector computeVectorFromKeys(const VectorKeyVector &keys, float frameTime, int &startKeyIndex)
    {
        const int lower = findLowerKeyIndex(keys, frameTime, startKeyIndex);
        startKeyIndex = lower;
        const typename VectorKeyVector::value_type &low = keys[static_cast<size_t>(lower)];
        if (low.m_oneOverDistanceToNextKeyframe == 0.0f)
            return low.m_vector;
        const typename VectorKeyVector::value_type &up = keys[static_cast<size_t>(lower + 1)];
        const double w = (static_cast<double>(up.m_frameNumber) - static_cast<double>(frameTime)) * static_cast<double>(low.m_oneOverDistanceToNextKeyframe);
        const double v = 1.0 - w;
        const float ux = static_cast<float>(v * static_cast<double>(up.m_vector.x));
        const float uy = static_cast<float>(v * static_cast<double>(up.m_vector.y));
        const float lz = static_cast<float>(w * static_cast<double>(low.m_vector.z));
        return Vector(static_cast<float>(w * static_cast<double>(low.m_vector.x) + static_cast<double>(ux)),
                      static_cast<float>(w * static_cast<double>(low.m_vector.y) + static_cast<double>(uy)),
                      static_cast<float>(static_cast<double>(lz) + v * static_cast<double>(up.m_vector.z)));
    }

    // blend of two scalar keys in extended precision, rounded to float by the caller (fstp dword)
    template <class RealKeyVector>
    inline float computeFloatFromKeys(const RealKeyVector &keys, float frameTime, int &startKeyIndex)
    {
        const int lower = findLowerKeyIndex(keys, frameTime, startKeyIndex);
        startKeyIndex = lower;
        const typename RealKeyVector::value_type &low = keys[static_cast<size_t>(lower)];
        if (static_cast<double>(low.m_oneOverDistanceToNextKeyframe) == 0.0)
            return low.m_keyValue;
        const typename RealKeyVector::value_type &up = keys[static_cast<size_t>(lower + 1)];
        const double w = (static_cast<double>(up.m_frameNumber) - static_cast<double>(frameTime)) * static_cast<double>(low.m_oneOverDistanceToNextKeyframe);
        return static_cast<float>(w * static_cast<double>(low.m_keyValue) + (1.0 - w) * static_cast<double>(up.m_keyValue));
    }

    // Slerp weight argument: fld t; fsub lower.frame; fmul oneOver; fstp dword (pushed as the float argument of Quaternion::slerp)
    inline float slerpWeight(float frameTime, float lowerFrame, float oneOver)
    {
        return static_cast<float>((static_cast<double>(frameTime) - static_cast<double>(lowerFrame)) * static_cast<double>(oneOver));
    }

    // fld a; fsub b; fstp dword : difference of two floats rounded through the 53-bit stack to float
    inline float fsubStore(float a, float b) { return static_cast<float>(static_cast<double>(a) - static_cast<double>(b)); }

    // Tail of the rotation+translation locomotion functions: delta position (float deltas) rotated into object space
    // with the inlined transpose multiply of the end rotation's matrix (Quaternion::getTransformPreserveTranslation).
    // Instruction order (all products/sums in the 53-bit stack, one fstp dword per component):
    //   x = (m10*dy + m20*dz) + dx*m00      y = (m01*dx + m11*dy) + m21*dz      z = (m02*dx + m12*dy) + m22*dz
    inline Vector rotateDeltaIntoObjectSpace(const Quaternion &endRotation, const Vector &beginPosition, const Vector &endPosition)
    {
        const float dz = fsubStore(endPosition.z, beginPosition.z);
        const float dy = fsubStore(endPosition.y, beginPosition.y);
        const float dx = fsubStore(endPosition.x, beginPosition.x);
        Transform t(Transform::IF_none);
        endRotation.getTransformPreserveTranslation(&t);
        const float(&m)[3][4] = t.matrix;
        const double ddx = dx, ddy = dy, ddz = dz;
        Vector result;
        result.x = static_cast<float>((static_cast<double>(m[1][0]) * ddy + static_cast<double>(m[2][0]) * ddz) + ddx * static_cast<double>(m[0][0]));
        result.y = static_cast<float>((static_cast<double>(m[0][1]) * ddx + static_cast<double>(m[1][1]) * ddy) + static_cast<double>(m[2][1]) * ddz);
        result.z = static_cast<float>((static_cast<double>(m[0][2]) * ddx + static_cast<double>(m[1][2]) * ddy) + static_cast<double>(m[2][2]) * ddz);
        return result;
    }
}

#endif
