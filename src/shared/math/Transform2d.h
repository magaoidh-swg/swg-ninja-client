// Transform2d.h -- 2x3 row-major rotation+translation matrix (terrain/map space).
#ifndef SWG_SHARED_MATH_TRANSFORM2D_H
#define SWG_SHARED_MATH_TRANSFORM2D_H

#include "Vector2d.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Transform2d
{
public:
    static const Transform2d identity;

    Transform2d() { resetRotateTranslate_l2p(); }

    void move_l(const Vector2d &v);
    void move_p(const Vector2d &v);
    void yaw_l(float radians);
    void resetRotate_l2p() { m_matrix[0][0] = 1; m_matrix[0][1] = 0; m_matrix[1][0] = 0; m_matrix[1][1] = 1; }
    void resetRotateTranslate_l2p() { resetRotate_l2p(); m_matrix[0][2] = 0; m_matrix[1][2] = 0; }
    Vector2d getPosition_p() const;
    void setPosition_p(const Vector2d &v);
    void setPosition_p(float x, float y);
    Vector2d rotate_l2p(const Vector2d &v) const;
    Vector2d rotateTranslate_l2p(const Vector2d &v) const;
    Vector2d rotate_p2l(const Vector2d &v) const;
    Vector2d rotateTranslate_p2l(const Vector2d &v) const;
    bool operator==(const Transform2d &r) const;
    bool operator!=(const Transform2d &r) const { return !(*this == r); }

private:
    float m_matrix[2][3];
};

SWG_PORTABLE_LAYOUT(sizeof(Transform2d) == 24, "Transform2d is 2x3 floats");

#endif
