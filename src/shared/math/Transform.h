// Transform.h -- 3x4 row-major rotation+translation matrix (the "o2w" transform every Object carries).
#ifndef SWG_SHARED_MATH_TRANSFORM_H
#define SWG_SHARED_MATH_TRANSFORM_H

#include "Vector.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Transform
{
public:
    enum InitializeFlag { IF_none };
    typedef float matrix_t[3][4];

    static const Transform identity;   // static init stub

    // picks the SSE multiply when SseMath::canDoSseMath (cpuid SSE+FXSR) else the FPU
    // one and registers "Transform" on the ExitChain.  Safe to call more than once.
    static void install();
    static bool isInstalled();
    // Test hooks: force one of the two multiply implementations.
    static void useSseMultiply(bool sse);
    static bool usingSseMultiply();

    Transform() { resetRotateTranslate_l2p(); }
    explicit Transform(InitializeFlag) {}

    void debugPrint(const char *header) const;

    void reorthonormalize();
    // exported as ?multiply@Transform@@QAEXABV1@0@Z; dispatches through the function pointer.
    void multiply(const Transform &lhs, const Transform &rhs);
    // inverse of a pure rotation+translation transform
    void invert(const Transform &t);

    void move_l(const Vector &v) { move_p(rotate_l2p(v)); }
    void move_p(const Vector &v) { matrix[0][3] += v.x; matrix[1][3] += v.y; matrix[2][3] += v.z; }
    void yaw_l(float radians);
    void pitch_l(float radians);
    void roll_l(float radians);

    void resetRotate_l2p()
    {
        matrix[0][0] = 1.0f; matrix[0][1] = 0.0f; matrix[0][2] = 0.0f;
        matrix[1][0] = 0.0f; matrix[1][1] = 1.0f; matrix[1][2] = 0.0f;
        matrix[2][0] = 0.0f; matrix[2][1] = 0.0f; matrix[2][2] = 1.0f;
    }
    void resetRotateTranslate_l2p() { resetRotate_l2p(); matrix[0][3] = matrix[1][3] = matrix[2][3] = 0.0f; }

    Vector getPosition_p() const { return Vector(matrix[0][3], matrix[1][3], matrix[2][3]); }
    void   setPosition_p(const Vector &v) { matrix[0][3] = v.x; matrix[1][3] = v.y; matrix[2][3] = v.z; }
    void   setPosition_p(float x, float y, float z) { matrix[0][3] = x; matrix[1][3] = y; matrix[2][3] = z; }

    Vector getLocalFrameI_p() const { return Vector(matrix[0][0], matrix[1][0], matrix[2][0]); }
    Vector getLocalFrameJ_p() const { return Vector(matrix[0][1], matrix[1][1], matrix[2][1]); }
    Vector getLocalFrameK_p() const { return Vector(matrix[0][2], matrix[1][2], matrix[2][2]); }
    void   setLocalFrameIJK_p(const Vector &i, const Vector &j, const Vector &k)
    {
        matrix[0][0] = i.x; matrix[1][0] = i.y; matrix[2][0] = i.z;
        matrix[0][1] = j.x; matrix[1][1] = j.y; matrix[2][1] = j.z;
        matrix[0][2] = k.x; matrix[1][2] = k.y; matrix[2][2] = k.z;
    }
    void   setLocalFrameKJ_p(const Vector &k, const Vector &j) { setLocalFrameIJK_p(j.cross(k), j, k); }
    Vector getParentFrameI_l() const { return Vector(matrix[0][0], matrix[0][1], matrix[0][2]); }
    Vector getParentFrameJ_l() const { return Vector(matrix[1][0], matrix[1][1], matrix[1][2]); }
    Vector getParentFrameK_l() const { return Vector(matrix[2][0], matrix[2][1], matrix[2][2]); }

    // Single-vector forms: no standalone function exists for rotate_*/p2l except two compiler-emitted copies
    // (rotateTranslate_l2p(Vector) and rotateTranslate_p2l(Vector)); their exact evaluation
    // order is reproduced in Transform.cpp.  rotate_l2p/rotate_p2l(Vector) follow the array forms.
    Vector rotate_l2p(const Vector &v) const;
    Vector rotateTranslate_l2p(const Vector &v) const;
    Vector rotate_p2l(const Vector &v) const;
    Vector rotateTranslate_p2l(const Vector &v) const;

    // compose transform t (in this frame) -- result is reorthonormalized
    Transform rotateTranslate_l2p(const Transform &t) const;
    Transform rotateTranslate_p2l(const Transform &t) const;

    // array forms; source and result may alias
    void rotate_l2p(const Vector *source, Vector *result, int count) const;
    void rotateTranslate_l2p(const Vector *source, Vector *result, int count) const;
    void rotate_p2l(const Vector *source, Vector *result, int count) const;
    void rotateTranslate_p2l(const Vector *source, Vector *result, int count) const;

    // 12 raw dword compares, i.e. bit equality
    bool operator==(const Transform &rhs) const;
    bool operator!=(const Transform &rhs) const;
    bool approximates(const Transform &rhs, float rotDelta = 0.001f, float posEpsilon = 0.001f) const;
    // Release builds inline this to `return true` (realValidate has no callers); see realValidate.
    bool validate(bool allowFail = false) const { (void)allowFail; return true; }
    bool isNaN() const;
    // dead in the shipped client; kept because it is the only user of the Quaternion round trip checks
    bool realValidate(bool allowFail) const;
    bool isYawOnly() const { return std::fabs(matrix[1][1] - 1.0f) < 0.00001f; }
    bool isTranslateOnly() const
    {
        return std::fabs(matrix[0][0] - 1.0f) <= 0.00001f && std::fabs(matrix[1][1] - 1.0f) <= 0.00001f &&
               std::fabs(matrix[2][2] - 1.0f) <= 0.00001f;
    }
    // writes the x/y/z scale on the diagonal and zeroes everything else, including the translation
    void setToScale(const Vector &scaleFactor);
    void scale(float s) { matrix[0][0] *= s; matrix[1][1] *= s; matrix[2][2] *= s; }
    void scalePosition_p(float s) { matrix[0][3] *= s; matrix[1][3] *= s; matrix[2][3] *= s; }

    const matrix_t &getMatrix() const { return matrix; }
    matrix_t &getMatrix() { return matrix; }

    matrix_t matrix;   // public for the Quaternion/SseMath/renderer friends of the original (kept simple here)
};

SWG_PORTABLE_LAYOUT(sizeof(Transform) == 48, "Transform is a 3x4 float matrix (Object::getTransform_o2w)");

// static validate: checks |a| within 1e-4 of 1 and angle(a,b) < 0.05 degrees, Fatal unless allowFail.
// Exposed for the tests.
bool Transform_validateFrame(bool allowFail, const Vector &a, const Vector &b);

#endif
