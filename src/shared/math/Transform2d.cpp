// Transform2d.cpp -- see Transform2d.h.  Evaluation orders and float store points follow the original
// (numerical fidelity note in Vector.cpp).
#include "Transform2d.h"
#include "X87Precision.h"

#include <cstring>

namespace
{
    inline double d(float v) { return static_cast<double>(v); }
    inline float f(double v) { return static_cast<float>(v); }
}

const Transform2d Transform2d::identity;

// rotate the offset into the parent frame, then add
void Transform2d::move_l(const Vector2d &v) { move_p(rotate_l2p(v)); }

void Transform2d::move_p(const Vector2d &v)
{
    m_matrix[0][2] = v.x + m_matrix[0][2];
    m_matrix[1][2] = v.y + m_matrix[1][2];
}

// sin/cos in extended precision
void Transform2d::yaw_l(float radians)
{
    const X87::Rounder q;
    const double s = std::sin(d(radians));
    const double c = std::cos(d(radians));
    const double a = m_matrix[0][0], b = m_matrix[0][1], cc = m_matrix[1][0], dd = m_matrix[1][1];
    m_matrix[0][0] = f(q(q(a * c) - q(b * s)));
    m_matrix[0][1] = f(q(q(b * c) + q(a * s)));
    m_matrix[1][0] = f(q(q(cc * c) - q(dd * s)));
    m_matrix[1][1] = f(q(q(dd * c) + q(cc * s)));
}

Vector2d Transform2d::getPosition_p() const { return Vector2d(m_matrix[0][2], m_matrix[1][2]); }
void Transform2d::setPosition_p(const Vector2d &v) { m_matrix[0][2] = v.x; m_matrix[1][2] = v.y; }
void Transform2d::setPosition_p(float x, float y) { m_matrix[0][2] = x; m_matrix[1][2] = y; }

Vector2d Transform2d::rotate_l2p(const Vector2d &v) const
{
    const X87::Rounder q;
    return Vector2d(f(q(q(d(m_matrix[0][1]) * v.y) + q(d(v.x) * m_matrix[0][0]))),
                    f(q(q(d(m_matrix[1][0]) * v.x) + q(d(m_matrix[1][1]) * v.y))));
}

Vector2d Transform2d::rotateTranslate_l2p(const Vector2d &v) const
{
    const X87::Rounder q;
    return Vector2d(f(q(q(q(d(m_matrix[0][1]) * v.y) + q(d(v.x) * m_matrix[0][0])) + m_matrix[0][2])),
                    f(q(q(q(d(m_matrix[1][0]) * v.x) + q(d(m_matrix[1][1]) * v.y)) + m_matrix[1][2])));
}

Vector2d Transform2d::rotate_p2l(const Vector2d &v) const
{
    const X87::Rounder q;
    return Vector2d(f(q(q(d(m_matrix[1][0]) * v.y) + q(d(v.x) * m_matrix[0][0]))),
                    f(q(q(d(m_matrix[0][1]) * v.x) + q(d(m_matrix[1][1]) * v.y))));
}

// the y difference is rounded to float for the x row only
Vector2d Transform2d::rotateTranslate_p2l(const Vector2d &v) const
{
    const X87::Rounder q;
    const double dxExt = q(d(v.x) - m_matrix[0][2]);
    const double dyExt = q(d(v.y) - m_matrix[1][2]);
    const float dy = f(dyExt);                                     // the original stores a rounded float copy here
    return Vector2d(f(q(q(d(dy) * m_matrix[1][0]) + q(dxExt * m_matrix[0][0]))),
                    f(q(q(dyExt * m_matrix[1][1]) + q(dxExt * m_matrix[0][1]))));
}

bool Transform2d::operator==(const Transform2d &r) const
{
    return std::memcmp(m_matrix, r.m_matrix, sizeof(m_matrix)) == 0;
}
