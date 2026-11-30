// X87ClientSequences.h -- the x87 sequences of the client's game / camera / space / UI code as callable routines on x86 AND x64.
//
//
// x86: the inline assembly below -- the blocks of the product files, copied verbatim (the x86 product code keeps its own blocks, so the x86 object code of the
// client is unchanged; these copies give the golden test the x86 reference on the same API).  x64: MSVC has no inline assembly there, so the same
// instructions are ml64 routines (X87ClientSequences_x64.asm), computing under the thread's software x87 word (X87::controlWord()), with the
// pattern of X87Instructions.h: the caller's word is loaded back at the end, the x87 stack is empty on return.
#ifndef SWG_SHARED_FOUNDATION_X87CLIENTSEQUENCES_H
#define SWG_SHARED_FOUNDATION_X87CLIENTSEQUENCES_H

#include "X87Instructions.h"

extern "C"
{
    double swg_client_radar_norm_root(double a, double b, double big);
    double swg_client_radar_ext_mul(double a, double b);
    float swg_client_tan_half(float angle, unsigned controlWord);
    float swg_client_cot_half(float angle, unsigned controlWord);
    float swg_client_wander_degrees_to_radians(double degrees, unsigned controlWord);
    float swg_client_fild_mul_to_float(int delta, float factor, unsigned controlWord);
    void swg_client_curve_point(int shape, float *io, unsigned controlWord);
    float swg_client_yaw_correction(const float *v, unsigned controlWord);
    float swg_client_compute_pitch(const float *v, unsigned controlWord);
    float swg_client_turns(float x, float y, float divisor, unsigned controlWord);
    __int64 swg_client_heading_truncated(const float *v, unsigned controlWord);
}

namespace X87Client
{
    inline double radarNormRoot(double a, double b, double big) { return swg_client_radar_norm_root(a, b, big); }
    inline double radarExtMul(double a, double b) { return swg_client_radar_ext_mul(a, b); }
    inline float tanHalf(float angle) { return swg_client_tan_half(angle, X87::controlWord()); }
    inline float cotHalf(float angle) { return swg_client_cot_half(angle, X87::controlWord()); }
    inline float wanderDegreesToRadians(double degrees) { return swg_client_wander_degrees_to_radians(degrees, X87::controlWord()); }
    inline float fildMulToFloat(int delta, float factor) { return swg_client_fild_mul_to_float(delta, factor, X87::controlWord()); }
    inline void curvePoint(int shape, float *io) { swg_client_curve_point(shape, io, X87::controlWord()); }
    inline float yawCorrection(const float *v) { return swg_client_yaw_correction(v, X87::controlWord()); }
    inline float computePitch(const float *v) { return swg_client_compute_pitch(v, X87::controlWord()); }
    inline float turns(float x, float y, float divisor) { return swg_client_turns(x, y, divisor, X87::controlWord()); }
    inline __int64 headingTruncated(const float *v) { return swg_client_heading_truncated(v, X87::controlWord()); }
}

#endif
