// Transform.cpp -- see Transform.h.
//
// Numerical fidelity: see the note in Vector.cpp -- each statement is evaluated in double (the client's x87 at
// 53-bit precision) and rounded to float only where the original stored a float.
#include "Transform.h"
#include "X87Precision.h"
#include "Quaternion.h"
#include "SseMath.h"
#include "ExitChain.h"

#include <cstring>

const Transform Transform::identity;   // static init stub writes the 3x4 identity

namespace
{
    inline double d(float v) { return static_cast<double>(v); }
    inline float f(double v) { return static_cast<float>(v); }

    // void (__cdecl *)(float *out, const float *left, const float *right)
    typedef void (*MultiplyFunction)(float *, const float *, const float *);

    bool s_installed = false;
    bool s_sse = false;

    // SSE 3x4 multiply.
    // Per output row i and column j<3 the machine code computes
    //   ((rhs[1][j]*lhs[i][1]) + (rhs[0][j]*lhs[i][0])) + (rhs[2][j]*lhs[i][2]) + 0
    // and for j == 3 the same followed by "+ lhs[i][3]" (the shufps/addps with the (0,0,0,t) vector).
    // The result is built in a scratch buffer first, so out may alias either operand.
    void multiplySse(float *out, const float *left, const float *right)
    {
        float temp[12];
        for (int i = 0; i < 3; ++i)
        {
            const float l0 = left[i * 4 + 0], l1 = left[i * 4 + 1], l2 = left[i * 4 + 2], l3 = left[i * 4 + 3];
            for (int j = 0; j < 4; ++j)
            {
                float v = right[4 + j] * l1;
                v += right[j] * l0;
                v += right[8 + j] * l2;
                v += (j == 3) ? l3 : 0.0f;
                temp[i * 4 + j] = v;
            }
        }
        std::memcpy(out, temp, sizeof(temp));
    }

    // FPU path.  The x87 keeps intermediates in extended precision, modelled with double and rounded to the precision control after every operation (X87::Rounder).  The summation ORDER is the order of the
    // machine code (identical in the alias branch): every element is
    // ((first product + second product) + third product) [+ lhs translation], e.g. out[0] = ((a2*b8 + a0*b0) + b4*a1).  The order
    // only shows (as a last-bit float difference) when the terms nearly cancel
    // (the world transform of an object whose parent is almost its inverse).  The alias branch of the original (out == left || out == right) loads all operands
    // into temporaries first; the result is identical, so one body serves both.
    void multiplyFpu(float *out, const float *a, const float *b)
    {
        const X87::Rounder q;
        double t[12];
        t[0]  = q.dot3(a[2], b[8], a[0], b[0], b[4], a[1]);
        t[1]  = q.dot3(a[2], b[9], b[1], a[0], a[1], b[5]);
        t[2]  = q.dot3(a[2], b[10], b[2], a[0], a[1], b[6]);
        t[3]  = q(q.dot3(a[2], b[11], b[3], a[0], a[1], b[7]) + a[3]);
        t[4]  = q.dot3(b[8], a[6], b[4], a[5], a[4], b[0]);
        t[5]  = q.dot3(a[4], b[1], a[6], b[9], a[5], b[5]);
        t[6]  = q.dot3(a[4], b[2], a[6], b[10], a[5], b[6]);
        t[7]  = q(q.dot3(a[4], b[3], b[11], a[6], a[5], b[7]) + a[7]);
        t[8]  = q.dot3(a[8], b[0], b[8], a[10], b[4], a[9]);
        t[9]  = q.dot3(a[10], b[9], a[9], b[5], a[8], b[1]);
        t[10] = q.dot3(a[10], b[10], a[9], b[6], a[8], b[2]);
        t[11] = q(q.dot3(a[10], b[11], a[9], b[7], a[8], b[3]) + a[11]);
        for (int i = 0; i < 12; ++i)
            out[i] = static_cast<float>(t[i]);
    }

    MultiplyFunction s_multiply = multiplyFpu;
}

void Transform::install()
{
    s_sse = SseMath::canDoSseMath();
    s_multiply = s_sse ? multiplySse : multiplyFpu;
    s_installed = true;
    ExitChain::add([]() { s_installed = false; }, "Transform", 0, false);   // stub clears
}

bool Transform::isInstalled() { return s_installed; }

void Transform::useSseMultiply(bool sse)
{
    s_sse = sse;
    s_multiply = sse ? multiplySse : multiplyFpu;
}

bool Transform::usingSseMultiply() { return s_multiply == multiplySse; }

void Transform::multiply(const Transform &lhs, const Transform &rhs)
{
    s_multiply(&matrix[0][0], &lhs.matrix[0][0], &rhs.matrix[0][0]);
}

void Transform::debugPrint(const char *header) const
{
    // The original DEBUG_REPORT_PRINT compiles to nothing in the shipped build; kept as an observable no-op.
    (void)header;
}

// rotation about local Y.  The machine code is replayed with the real FPU (inline assembler): fsin / fcos return extended precision values and every
// multiply / add / subtract is rounded to the precision control of the process (24 bit in the retail client, 53 bit in the 53 bit differential
// runs), which no double model reproduces; each stored element is rounded to float by fstp.
void Transform::yaw_l(float radians)
{
#if defined(_M_IX86)
    float t4, t8, tc;
    float *const m = &matrix[0][0];
    __asm
    {
        mov ecx, m
        fld dword ptr [radians]
        mov eax, dword ptr [ecx + 0x10]
        fsin
        mov edx, dword ptr [ecx + 0x18]
        mov dword ptr [t4], eax
        mov eax, dword ptr [ecx + 0x20]
        mov dword ptr [tc], eax
        fld dword ptr [radians]
        fcos
        mov dword ptr [radians], edx
        mov edx, dword ptr [ecx + 0x28]
        mov dword ptr [t8], edx
        fld dword ptr [ecx]
        fld dword ptr [ecx + 8]
        fld st(1)
        fmul st(0), st(3)
        fld st(1)
        fmul st(0), st(5)
        fsubp st(1), st(0)
        fstp dword ptr [ecx]
        fmul st(0), st(2)
        fxch st(1)
        fmul st(0), st(3)
        faddp st(1), st(0)
        fstp dword ptr [ecx + 8]
        fld dword ptr [t4]
        fmul st(0), st(1)
        fld dword ptr [radians]
        fmul st(0), st(3)
        fsubp st(1), st(0)
        fstp dword ptr [ecx + 0x10]
        fld dword ptr [radians]
        fmul st(0), st(1)
        fld dword ptr [t4]
        fmul st(0), st(3)
        faddp st(1), st(0)
        fstp dword ptr [ecx + 0x18]
        fld dword ptr [tc]
        fmul st(0), st(1)
        fld dword ptr [t8]
        fmul st(0), st(3)
        fsubp st(1), st(0)
        fstp dword ptr [ecx + 0x20]
        fld dword ptr [t8]
        fmul st(0), st(1)
        fld dword ptr [tc]
        fmul st(0), st(3)
        faddp st(1), st(0)
        fstp dword ptr [ecx + 0x28]
        fstp st(0)
        fstp st(0)
    }
    (void)t4; (void)t8; (void)tc;
#else
    const double s = std::sin(d(radians));
    const double c = std::cos(d(radians));
    for (int i = 0; i < 3; ++i)
    {
        const double a = matrix[i][0];
        const double k = matrix[i][2];
        matrix[i][0] = f(a * c - k * s);
        matrix[i][2] = f(a * s + k * c);
    }
#endif
}

// rotation about local X.  The machine code is replayed with the real FPU (inline assembler): fsin / fcos return extended precision values and every
// multiply / add / subtract is rounded to the precision control of the process (24 bit in the retail client, 53 bit in the 53 bit differential
// runs), which no double model reproduces; each stored element is rounded to float by fstp.
void Transform::pitch_l(float radians)
{
#if defined(_M_IX86)
    float t4, t8, tc;
    float *const m = &matrix[0][0];
    __asm
    {
        mov ecx, m
        fld dword ptr [radians]
        mov eax, dword ptr [ecx + 0x14]
        fsin
        mov edx, dword ptr [ecx + 0x18]
        mov dword ptr [t4], eax
        mov eax, dword ptr [ecx + 0x24]
        mov dword ptr [tc], eax
        fld dword ptr [radians]
        fcos
        mov dword ptr [radians], edx
        mov edx, dword ptr [ecx + 0x28]
        mov dword ptr [t8], edx
        fld dword ptr [ecx + 4]
        fld dword ptr [ecx + 8]
        fld st(1)
        fmul st(0), st(3)
        fld st(1)
        fmul st(0), st(5)
        faddp st(1), st(0)
        fstp dword ptr [ecx + 4]
        fmul st(0), st(2)
        fxch st(1)
        fmul st(0), st(3)
        fsubp st(1), st(0)
        fstp dword ptr [ecx + 8]
        fld dword ptr [t4]
        fmul st(0), st(1)
        fld dword ptr [radians]
        fmul st(0), st(3)
        faddp st(1), st(0)
        fstp dword ptr [ecx + 0x14]
        fld dword ptr [radians]
        fmul st(0), st(1)
        fld dword ptr [t4]
        fmul st(0), st(3)
        fsubp st(1), st(0)
        fstp dword ptr [ecx + 0x18]
        fld dword ptr [tc]
        fmul st(0), st(1)
        fld dword ptr [t8]
        fmul st(0), st(3)
        faddp st(1), st(0)
        fstp dword ptr [ecx + 0x24]
        fld dword ptr [t8]
        fmul st(0), st(1)
        fld dword ptr [tc]
        fmul st(0), st(3)
        fsubp st(1), st(0)
        fstp dword ptr [ecx + 0x28]
        fstp st(0)
        fstp st(0)
    }
    (void)t4; (void)t8; (void)tc;
#else
    const double s = std::sin(d(radians));
    const double c = std::cos(d(radians));
    for (int i = 0; i < 3; ++i)
    {
        const double b = matrix[i][1];
        const double k = matrix[i][2];
        matrix[i][1] = f(k * s + b * c);
        matrix[i][2] = f(k * c - b * s);
    }
#endif
}

// rotation about local Z.  The machine code is replayed with the real FPU (inline assembler): fsin / fcos return extended precision values and every
// multiply / add / subtract is rounded to the precision control of the process (24 bit in the retail client, 53 bit in the 53 bit differential
// runs), which no double model reproduces; each stored element is rounded to float by fstp.
void Transform::roll_l(float radians)
{
#if defined(_M_IX86)
    float t4, t8, tc;
    float *const m = &matrix[0][0];
    __asm
    {
        mov ecx, m
        fld dword ptr [radians]
        mov eax, dword ptr [ecx + 0x10]
        fsin
        mov edx, dword ptr [ecx + 0x14]
        mov dword ptr [t4], eax
        mov eax, dword ptr [ecx + 0x20]
        mov dword ptr [tc], eax
        fld dword ptr [radians]
        fcos
        mov dword ptr [radians], edx
        mov edx, dword ptr [ecx + 0x24]
        mov dword ptr [t8], edx
        fld dword ptr [ecx]
        fld dword ptr [ecx + 4]
        fld st(1)
        fmul st(0), st(3)
        fld st(1)
        fmul st(0), st(5)
        faddp st(1), st(0)
        fstp dword ptr [ecx]
        fmul st(0), st(2)
        fxch st(1)
        fmul st(0), st(3)
        fsubp st(1), st(0)
        fstp dword ptr [ecx + 4]
        fld dword ptr [t4]
        fmul st(0), st(1)
        fld dword ptr [radians]
        fmul st(0), st(3)
        faddp st(1), st(0)
        fstp dword ptr [ecx + 0x10]
        fld dword ptr [radians]
        fmul st(0), st(1)
        fld dword ptr [t4]
        fmul st(0), st(3)
        fsubp st(1), st(0)
        fstp dword ptr [ecx + 0x14]
        fld dword ptr [tc]
        fmul st(0), st(1)
        fld dword ptr [t8]
        fmul st(0), st(3)
        faddp st(1), st(0)
        fstp dword ptr [ecx + 0x20]
        fld dword ptr [t8]
        fmul st(0), st(1)
        fld dword ptr [tc]
        fmul st(0), st(3)
        fsubp st(1), st(0)
        fstp dword ptr [ecx + 0x24]
        fstp st(0)
        fstp st(0)
    }
    (void)t4; (void)t8; (void)tc;
#else
    const double s = std::sin(d(radians));
    const double c = std::cos(d(radians));
    for (int i = 0; i < 3; ++i)
    {
        const double a = matrix[i][0];
        const double b = matrix[i][1];
        matrix[i][0] = f(b * s + a * c);
        matrix[i][1] = f(b * c - a * s);
    }
#endif
}

// transpose the 3x3, translation = -R^T * t (evaluated in extended precision, rounded once per element).
void Transform::invert(const Transform &t)
{
    const float(&s)[3][4] = t.matrix;
    float r[3][4];
    r[0][0] = s[0][0]; r[0][1] = s[1][0]; r[0][2] = s[2][0];
    r[1][0] = s[0][1]; r[1][1] = s[1][1]; r[1][2] = s[2][1];
    r[2][0] = s[0][2]; r[2][1] = s[1][2]; r[2][2] = s[2][2];
    const float x = s[0][3], y = s[1][3], z = s[2][3];
    const X87::Rounder rd;     // x87 precision control model (identity at 53 bits, float rounding at 24 bits: see X87Precision.h)
    r[0][3] = f(-rd(rd(rd(d(z) * r[0][2]) + rd(d(x) * r[0][0])) + rd(d(y) * r[0][1])));
    r[1][3] = f(-rd(rd(rd(d(y) * r[1][1]) + rd(d(x) * r[1][0])) + rd(d(z) * r[1][2])));
    r[2][3] = f(-rd(rd(rd(d(z) * r[2][2]) + rd(d(y) * r[2][1])) + rd(d(x) * r[2][0])));
    std::memcpy(matrix, r, sizeof(r));
}

// rebuild from the K and J columns: i = j x k, j = k x i.  After normalising k and j (falling back to
// unitZ / unitY), iz is rounded to float while ix and iy stay in extended precision for the second cross product.
void Transform::reorthonormalize()
{
    Vector k(matrix[0][2], matrix[1][2], matrix[2][2]);
    Vector j(matrix[0][1], matrix[1][1], matrix[2][1]);
    if (!k.normalize())
        k = Vector::unitZ;
    if (!j.normalize())
        j = Vector::unitY;
    const X87::Rounder rd;     // x87 precision control model (identity at 53 bits, float rounding at 24 bits: see X87Precision.h)
    const double ix = rd(rd(d(k.z) * j.y) - rd(d(k.y) * j.z));
    const double iy = rd(rd(d(k.x) * j.z) - rd(d(k.z) * j.x));
    const float iz = f(rd(rd(d(k.y) * j.x) - rd(d(k.x) * j.y)));
    matrix[0][0] = f(ix);
    matrix[1][0] = f(iy);
    matrix[2][0] = iz;
    matrix[0][1] = f(rd(rd(d(k.y) * iz) - rd(d(k.z) * iy)));
    matrix[1][1] = f(rd(rd(d(k.z) * ix) - rd(d(k.x) * iz)));
    matrix[2][1] = f(rd(rd(d(k.x) * iy) - rd(d(k.y) * ix)));
    matrix[0][2] = k.x;
    matrix[1][2] = k.y;
    matrix[2][2] = k.z;
}

// ---- single vector forms --------------------------------------------------------------------------------------
// rotate_l2p(Vector): same shape as the array loop of -> (z*m2 + y*m1) + x*m0
Vector Transform::rotate_l2p(const Vector &v) const
{
    const X87::Rounder q;
    return Vector(f(q.dot3(v.z, matrix[0][2], v.y, matrix[0][1], v.x, matrix[0][0])),
                  f(q.dot3(v.z, matrix[1][2], v.y, matrix[1][1], v.x, matrix[1][0])),
                  f(q.dot3(v.z, matrix[2][2], v.y, matrix[2][1], v.x, matrix[2][0])));
}

// compiler emitted copy of the member: rows are summed in different orders
Vector Transform::rotateTranslate_l2p(const Vector &v) const
{
    const X87::Rounder q;
    return Vector(f(q(q.dot3(matrix[0][2], v.z, matrix[0][1], v.y, v.x, matrix[0][0]) + matrix[0][3])),
                  f(q(q.dot3(matrix[1][2], v.z, matrix[1][0], v.x, matrix[1][1], v.y) + matrix[1][3])),
                  f(q(q.dot3(matrix[2][2], v.z, matrix[2][0], v.x, matrix[2][1], v.y) + matrix[2][3])));
}

// rotate_p2l(Vector): shape of the array loop
Vector Transform::rotate_p2l(const Vector &v) const
{
    const X87::Rounder q;
    return Vector(f(q.dot3(v.z, matrix[2][0], v.y, matrix[1][0], v.x, matrix[0][0])),
                  f(q.dot3(v.z, matrix[2][1], v.y, matrix[1][1], v.x, matrix[0][1])),
                  f(q.dot3(v.z, matrix[2][2], v.y, matrix[1][2], v.x, matrix[0][2])));
}

// compiler emitted copy of the member: the differences x/y/z - translation are rounded to float
// except the one used by the z row, which is recomputed in extended precision
Vector Transform::rotateTranslate_p2l(const Vector &v) const
{
    const X87::Rounder rd;     // x87 precision control model (identity at 53 bits, float rounding at 24 bits: see X87Precision.h)
    const float dx = f(rd(d(v.x) - matrix[0][3]));
    const float dy = f(rd(d(v.y) - matrix[1][3]));
    const double dzExtended = rd(d(v.z) - matrix[2][3]);
    const float dz = f(dzExtended);
    return Vector(f(rd(rd(rd(d(dz) * matrix[2][0]) + rd(d(dy) * matrix[1][0])) + rd(d(dx) * matrix[0][0]))),
                  f(rd(rd(rd(d(dz) * matrix[2][1]) + rd(d(dy) * matrix[1][1])) + rd(d(dx) * matrix[0][1]))),
                  f(rd(rd(rd(dzExtended * matrix[2][2]) + rd(d(dy) * matrix[1][2])) + rd(d(dx) * matrix[0][2]))));
}

void Transform::rotate_l2p(const Vector *source, Vector *result, int count) const
{
    const X87::Rounder q;
    for (; count != 0; --count, ++source, ++result)
    {
        const float x = source->x, y = source->y, z = source->z;
        result->x = f(q.dot3(z, matrix[0][2], y, matrix[0][1], x, matrix[0][0]));
        result->y = f(q.dot3(z, matrix[1][2], y, matrix[1][1], x, matrix[1][0]));
        result->z = f(q.dot3(z, matrix[2][2], y, matrix[2][1], x, matrix[2][0]));
    }
}

void Transform::rotateTranslate_l2p(const Vector *source, Vector *result, int count) const
{
    const X87::Rounder q;
    for (; count != 0; --count, ++source, ++result)
    {
        const float x = source->x, y = source->y, z = source->z;
        result->x = f(q(q.dot3(z, matrix[0][2], y, matrix[0][1], x, matrix[0][0]) + matrix[0][3]));
        result->y = f(q(q.dot3(z, matrix[1][2], y, matrix[1][1], x, matrix[1][0]) + matrix[1][3]));
        result->z = f(q(q.dot3(z, matrix[2][2], y, matrix[2][1], x, matrix[2][0]) + matrix[2][3]));
    }
}

void Transform::rotate_p2l(const Vector *source, Vector *result, int count) const
{
    const X87::Rounder q;
    for (; count != 0; --count, ++source, ++result)
    {
        const float x = source->x, y = source->y, z = source->z;
        result->x = f(q.dot3(z, matrix[2][0], y, matrix[1][0], x, matrix[0][0]));
        result->y = f(q.dot3(z, matrix[2][1], y, matrix[1][1], x, matrix[0][1]));
        result->z = f(q.dot3(z, matrix[2][2], y, matrix[1][2], x, matrix[0][2]));
    }
}

void Transform::rotateTranslate_p2l(const Vector *source, Vector *result, int count) const
{
    const X87::Rounder q;
    for (; count != 0; --count, ++source, ++result)
    {
        const double x = q(d(source->x) - matrix[0][3]);
        const double y = q(d(source->y) - matrix[1][3]);
        const double z = q(d(source->z) - matrix[2][3]);
        result->x = f(q.dot3(z, matrix[2][0], y, matrix[1][0], x, matrix[0][0]));
        result->y = f(q.dot3(z, matrix[2][1], y, matrix[1][1], x, matrix[0][1]));
        result->z = f(q.dot3(z, matrix[2][2], y, matrix[1][2], x, matrix[0][2]));
    }
}

// The three frame vectors of `t` are rotated with row specific summation orders, the position goes
// through rotateTranslate_l2p(Vector), then the result is reorthonormalised.
Transform Transform::rotateTranslate_l2p(const Transform &t) const
{
    const float(&m)[3][4] = matrix;
    const Vector I = t.getLocalFrameI_p(), J = t.getLocalFrameJ_p(), K = t.getLocalFrameK_p();
    const X87::Rounder q;
    Transform tmp;
    tmp.matrix[0][0] = f(q.dot3(I.z, m[0][2], I.y, m[0][1], I.x, m[0][0]));
    tmp.matrix[1][0] = f(q.dot3(I.y, m[1][1], I.z, m[1][2], I.x, m[1][0]));
    tmp.matrix[2][0] = f(q.dot3(I.y, m[2][1], I.z, m[2][2], I.x, m[2][0]));
    tmp.matrix[0][1] = f(q.dot3(J.z, m[0][2], J.y, m[0][1], J.x, m[0][0]));
    tmp.matrix[1][1] = f(q.dot3(J.y, m[1][1], J.z, m[1][2], J.x, m[1][0]));
    tmp.matrix[2][1] = f(q.dot3(J.y, m[2][1], J.z, m[2][2], J.x, m[2][0]));
    tmp.matrix[0][2] = f(q.dot3(K.z, m[0][2], K.y, m[0][1], K.x, m[0][0]));
    tmp.matrix[1][2] = f(q.dot3(K.y, m[1][1], K.z, m[1][2], K.x, m[1][0]));
    tmp.matrix[2][2] = f(q.dot3(K.y, m[2][1], K.z, m[2][2], K.x, m[2][0]));
    tmp.setPosition_p(rotateTranslate_l2p(t.getPosition_p()));
    tmp.reorthonormalize();
    return tmp;
}

Transform Transform::rotateTranslate_p2l(const Transform &t) const
{
    const float(&m)[3][4] = matrix;
    const Vector I = t.getLocalFrameI_p(), J = t.getLocalFrameJ_p(), K = t.getLocalFrameK_p();
    const X87::Rounder q;
    Transform tmp;
    tmp.matrix[0][0] = f(q.dot3(I.z, m[2][0], I.y, m[1][0], I.x, m[0][0]));
    tmp.matrix[1][0] = f(q.dot3(I.y, m[1][1], I.z, m[2][1], I.x, m[0][1]));
    tmp.matrix[2][0] = f(q.dot3(I.y, m[1][2], I.z, m[2][2], I.x, m[0][2]));
    tmp.matrix[0][1] = f(q.dot3(J.z, m[2][0], J.y, m[1][0], J.x, m[0][0]));
    tmp.matrix[1][1] = f(q.dot3(J.y, m[1][1], J.z, m[2][1], J.x, m[0][1]));
    tmp.matrix[2][1] = f(q.dot3(J.y, m[1][2], J.z, m[2][2], J.x, m[0][2]));
    tmp.matrix[0][2] = f(q.dot3(K.z, m[2][0], K.y, m[1][0], K.x, m[0][0]));
    tmp.matrix[1][2] = f(q.dot3(K.y, m[1][1], K.z, m[2][1], K.x, m[0][1]));
    tmp.matrix[2][2] = f(q.dot3(K.y, m[1][2], K.z, m[2][2], K.x, m[0][2]));
    tmp.setPosition_p(rotateTranslate_p2l(t.getPosition_p()));
    tmp.reorthonormalize();
    return tmp;
}

// the compare loop walks 12 dwords (integer compare)
bool Transform::operator==(const Transform &rhs) const
{
    return std::memcmp(matrix, rhs.matrix, sizeof(matrix)) == 0;
}

bool Transform::operator!=(const Transform &rhs) const { return !(*this == rhs); }

bool Transform::approximates(const Transform &rhs, float rotDelta, float posEpsilon) const
{
    const float rot = 1.0f - rotDelta;
    const float posSq = posEpsilon * posEpsilon;
    float dot[3];
    for (int i = 0; i < 3; ++i)
        dot[i] = matrix[0][i] * rhs.matrix[0][i] + matrix[1][i] * rhs.matrix[1][i] + matrix[2][i] * rhs.matrix[2][i];
    const float dx = matrix[0][3] - rhs.matrix[0][3];
    const float dy = matrix[1][3] - rhs.matrix[1][3];
    const float dz = matrix[2][3] - rhs.matrix[2][3];
    for (int i = 0; i < 3; ++i)
        if (dot[i] < rot)
            return false;
    return dx * dx + dy * dy + dz * dz <= posSq;
}

void Transform::setToScale(const Vector &s)
{
    matrix[0][0] = s.x; matrix[0][1] = 0; matrix[0][2] = 0; matrix[0][3] = 0;
    matrix[1][0] = 0; matrix[1][1] = s.y; matrix[1][2] = 0; matrix[1][3] = 0;
    matrix[2][0] = 0; matrix[2][1] = 0; matrix[2][2] = s.z; matrix[2][3] = 0;
}

// _isnan over the 12 elements
bool Transform::isNaN() const
{
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 4; ++j)
            if (std::isnan(static_cast<double>(matrix[i][j])))
                return true;
    return false;
}

namespace
{
    // the static ValidateBad counter object created on first realValidate call.
    // Its destructor reports "%d transforms checked" through Report (Report::setFlags(2) + printf); the Report
    // facility belongs to sharedDebug and is not part of this package, so it is logged instead.
    struct ValidateBad
    {
        int checked = 0;
        ~ValidateBad() { if (checked != 0) Warning("%d transforms checked", checked); }
    };
    // cos(PI * (0.05/180)) -> static init stub (PI * 0.000277777784...)
    const float s_dotThreshold = static_cast<float>(std::cos(static_cast<double>(SharedMath::PI) * static_cast<double>(0.00027777778450399637f)));
    const double s_magnitudeThreshold = 9.999999747378752e-05;   // 0.0001f
}

// a| must be within 1e-4 of 1, and the normalized a must be within 0.05 degrees of b.
bool Transform_validateFrame(bool allowFail, const Vector &a, const Vector &b)
{
    const X87::Rounder q;
    // fld x,z,y; (y*y + z*z) + x*x; fsqrt; fstp dword -- every operation rounds to the precision control
    const float magnitude = static_cast<float>(q(std::sqrt(q(q(q(static_cast<double>(a.y) * a.y) + q(static_cast<double>(a.z) * a.z)) + q(static_cast<double>(a.x) * a.x)))));
    const double lo = q(1.0 - s_magnitudeThreshold);
    const double hi = q(s_magnitudeThreshold + 1.0);
    if (!(lo <= magnitude) || hi < magnitude)
    {
        if (!allowFail)
            Fatal("Transform magnitude %0.12f", static_cast<double>(magnitude));
        return false;
    }
    Vector n = a;
    n.normalize();
    // fst dword [ebp+0xc] stores a rounded copy; the comparison (fcomp) uses the register value
    const double dotExtended = q(q(q(static_cast<double>(n.y) * b.y) + q(static_cast<double>(n.z) * b.z)) + q(static_cast<double>(n.x) * b.x));
    const float dot = static_cast<float>(dotExtended);
    // `fcomp dword; test ah, 5; jp`: taken when C0 and C2 are both clear (dot >= threshold) or both set
    // (unordered), so a NaN dot (a NaN in b) passes like the original
    if (!(dotExtended < s_dotThreshold))
        return true;
    if (!allowFail)
        Fatal("Transform angle off %0.12f", static_cast<double>(dot));
    return false;
}

bool Transform::realValidate(bool allowFail) const
{
    static ValidateBad vb;
    ++vb.checked;

    (void)isNaN();

    Transform t = *this;
    t.reorthonormalize();
    t.reorthonormalize();
    t.reorthonormalize();

    if (!Transform_validateFrame(allowFail, getLocalFrameI_p(), t.getLocalFrameI_p())) return false;
    if (!Transform_validateFrame(allowFail, getLocalFrameJ_p(), t.getLocalFrameJ_p())) return false;
    if (!Transform_validateFrame(allowFail, getLocalFrameK_p(), t.getLocalFrameK_p())) return false;

    const Quaternion q(*this);
    Transform u(IF_none);
    q.getTransform(&u);
    if (!Transform_validateFrame(allowFail, u.getLocalFrameI_p(), t.getLocalFrameI_p())) return false;
    if (!Transform_validateFrame(allowFail, u.getLocalFrameJ_p(), t.getLocalFrameJ_p())) return false;
    if (!Transform_validateFrame(allowFail, u.getLocalFrameK_p(), t.getLocalFrameK_p())) return false;
    return true;
}
