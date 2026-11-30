// Camera.cpp -- see Camera.h.  Every routine follows the x87 operation order of the original.
#include "clientGraphics/Camera.h"

#include "clientGraphics/Graphics.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "X87Precision.h"
#include "Fatal.h"
#include "Plane.h"
#include "Transform.h"

#include <cstring>

namespace
{
    // Constants in the original: 1.0f, 0.5f, -1.0f, -2.0f.
    const float kOne = 1.0f;
    const float kHalf = 0.5f;

    // fld angle; fmul 0.5f; fptan; fstp st(0); fst dword [result]  -- the tangent of half the angle as the binary stores it.  fptan is a
    // transcendental x87 instruction and is evaluated here by the same instruction.
    float x87TanHalf(float angle)
    {
        float result;
        __asm {
            fld   dword ptr [angle]
            fmul  dword ptr [kHalf]
            fptan
            fstp  st(0)
            fstp  dword ptr [result]
        }
        return result;
    }

    // fld angle; fmul 0.5f; fptan; fstp st(0); fdivr dword [1.0f]; fstp dword [result]  -- 1 / tan(angle / 2), the division in x87 precision
    float x87CotHalf(float angle)
    {
        float result;
        __asm {
            fld   dword ptr [angle]
            fmul  dword ptr [kHalf]
            fptan
            fstp  st(0)
            fdivr dword ptr [kOne]
            fstp  dword ptr [result]
        }
        return result;
    }
}

// ======================================================================================================================
void Camera::install()
{
}

Camera::Camera()
    : Object(),
      m_viewportX0(0),
      m_viewportY0(0),
      m_viewportWidth(Graphics::getCurrentRenderTargetWidth()),
      m_viewportHeight(Graphics::getCurrentRenderTargetHeight()),
      m_oneOverViewportWidth(1.0f),
      m_oneOverViewportHeight(1.0f),
      m_nearPlane(1.0f),
      m_farPlane(5000.0f),                                           // 0x459c4000
      m_horizontalFieldOfView(1.04719758f),                          // 0x3f860a92 (pi / 3)
      m_verticalFieldOfView(0.0f),
      m_tanOfHalfHorizontalFov(1.0f),
      m_tanOfHalfVerticalFov(1.0f),
      m_frustumVolume(FP_Max),
      m_frustumVolume_w(FP_Max),
      m_projectionMode(PM_Perspective),
      m_left(0.0f),
      m_top(0.0f),
      m_right(1.0f),
      m_bottom(1.0f)
{
    std::memset(&m_projectionMatrix, 0, sizeof(m_projectionMatrix));
    for (int i = 0; i < FV_Max; ++i)
    {
        m_frustumVertex[i] = Vector(0.0f, 0.0f, 0.0f);
        m_frustumVertex_w[i] = Vector(0.0f, 0.0f, 0.0f);
    }
    Camera::setup();                                                 // a direct (non virtual) call in the constructor
}

// ~Volume x2 then the Object destructor body
Camera::~Camera() {}

// ======================================================================================================================
void Camera::setup()
{
    const X87::Rounder r;
    float *const m = &m_projectionMatrix.matrix[0][0];     // m[0] = +0xa0 ... m[15] = +0xdc
    if (m_projectionMode == PM_Perspective)
    {
        const int w = m_viewportWidth;
        const int h = m_viewportHeight;
        if (w != 0)
            m_oneOverViewportWidth = static_cast<float>(r(1.0 / static_cast<double>(w)));       // fild; fdivr 1.0f; fstp
        else
            m_oneOverViewportWidth = 3.4028234663852886e+38f;                                    // 0x7f7fffff
        if (h != 0)
            m_oneOverViewportHeight = static_cast<float>(r(1.0 / static_cast<double>(h)));
        else
            m_oneOverViewportHeight = 3.4028234663852886e+38f;

        // fild h; fmul hfov; fidiv w; fst/fstp float
        m_verticalFieldOfView = static_cast<float>(r(r(static_cast<double>(h) * static_cast<double>(m_horizontalFieldOfView)) / static_cast<double>(w)));
        m_tanOfHalfHorizontalFov = x87TanHalf(m_horizontalFieldOfView);
        m_tanOfHalfVerticalFov = x87TanHalf(m_verticalFieldOfView);

        const float xTan = m_tanOfHalfHorizontalFov;
        const float yTan = m_tanOfHalfVerticalFov;
        const float xNear = static_cast<float>(r(static_cast<double>(xTan) * m_nearPlane));
        const float yNear = static_cast<float>(r(static_cast<double>(yTan) * m_nearPlane));
        const float xFar = static_cast<float>(r(static_cast<double>(xTan) * m_farPlane));
        const float yFar = static_cast<float>(r(static_cast<double>(yTan) * m_farPlane));

        m_frustumVertex[FV_NearUpperLeft]  = Vector(-xNear,  yNear, m_nearPlane);
        m_frustumVertex[FV_NearUpperRight] = Vector( xNear,  yNear, m_nearPlane);
        m_frustumVertex[FV_NearLowerRight] = Vector( xNear, -yNear, m_nearPlane);
        m_frustumVertex[FV_NearLowerLeft]  = Vector(-xNear, -yNear, m_nearPlane);
        m_frustumVertex[FV_FarUpperLeft]   = Vector(-xFar,   yFar,  m_farPlane);
        m_frustumVertex[FV_FarUpperRight]  = Vector( xFar,   yFar,  m_farPlane);
        m_frustumVertex[FV_FarLowerRight]  = Vector( xFar,  -yFar,  m_farPlane);
        m_frustumVertex[FV_FarLowerLeft]   = Vector(-xFar,  -yFar,  m_farPlane);

        m_frustumVolume.setPlane(FP_Near,   Plane(Vector::negativeUnitZ, m_nearPlane));
        m_frustumVolume.setPlane(FP_Far,    Plane(Vector::unitZ, -m_farPlane));
        m_frustumVolume.setPlane(FP_Top,    Plane(Vector::zero, m_frustumVertex[FV_FarUpperLeft],  m_frustumVertex[FV_FarUpperRight]));
        m_frustumVolume.setPlane(FP_Right,  Plane(Vector::zero, m_frustumVertex[FV_FarUpperRight], m_frustumVertex[FV_FarLowerRight]));
        m_frustumVolume.setPlane(FP_Bottom, Plane(Vector::zero, m_frustumVertex[FV_FarLowerRight], m_frustumVertex[FV_FarLowerLeft]));
        m_frustumVolume.setPlane(FP_Left,   Plane(Vector::zero, m_frustumVertex[FV_FarLowerLeft],  m_frustumVertex[FV_FarUpperLeft]));

        // Q = far / (far - near): fld far; fsub near; fdivr far -- kept on the x87 stack; c8 stores a float copy (fst), cc multiplies the register
        const double q = r(static_cast<double>(m_farPlane) / r(static_cast<double>(m_farPlane) - static_cast<double>(m_nearPlane)));
        m[1] = 0.0f; m[2] = 0.0f; m[3] = 0.0f;                         // +0xa4 +0xa8 +0xac
        m[4] = 0.0f;                                                   // +0xb0
        m[6] = 0.0f; m[7] = 0.0f;                                      // +0xb8 +0xbc
        m[8] = 0.0f; m[9] = 0.0f;                                      // +0xc0 +0xc4
        m[12] = 0.0f; m[13] = 0.0f;                                    // +0xd0 +0xd4
        m[14] = 1.0f;                                                  // +0xd8
        m[15] = 0.0f;                                                  // +0xdc
        m[0] = x87CotHalf(m_horizontalFieldOfView);                    // +0xa0
        m[5] = x87CotHalf(m_verticalFieldOfView);                      // +0xb4
        m[10] = static_cast<float>(q);                                 // +0xc8
        m[11] = static_cast<float>(-r(q * static_cast<double>(m_nearPlane)));   // +0xcc
    }
    else if (m_projectionMode == PM_Parallel)
    {
        m[1] = 0.0f; m[2] = 0.0f; m[4] = 0.0f; m[6] = 0.0f;           // +0xa4 +0xa8 +0xb0 +0xb8
        m[8] = 0.0f; m[9] = 0.0f; m[12] = 0.0f; m[13] = 0.0f; m[14] = 0.0f;   // +0xc0 +0xc4 +0xd0 +0xd4 +0xd8
        m[15] = 1.0f;                                                  // +0xdc

        const double oodx = r(1.0 / r(static_cast<double>(m_right) - static_cast<double>(m_left)));
        const double oody = r(1.0 / r(static_cast<double>(m_bottom) - static_cast<double>(m_top)));
        const float oodz = static_cast<float>(r(1.0 / r(static_cast<double>(m_farPlane) - static_cast<double>(m_nearPlane))));
        m[10] = oodz;                                                  // +0xc8
        m[0] = static_cast<float>(r(oodx + oodx));                     // +0xa0
        m[3] = static_cast<float>(r(r(r(oodx * static_cast<double>(m_left)) * -2.0) - 1.0));   // +0xac
        m[5] = static_cast<float>(r(-2.0 * oody));                     // +0xb4
        {
            const double t = r(oody * static_cast<double>(m_top));
            m[7] = static_cast<float>(r(r(t + t) + 1.0));              // +0xbc
        }
        m[11] = static_cast<float>(-r(static_cast<double>(oodz) * static_cast<double>(m_nearPlane)));   // +0xcc

        m_frustumVertex[FV_NearUpperLeft]  = Vector(m_left,  m_top,    m_nearPlane);
        m_frustumVertex[FV_NearUpperRight] = Vector(m_right, m_top,    m_nearPlane);
        m_frustumVertex[FV_NearLowerRight] = Vector(m_right, m_bottom, m_nearPlane);
        m_frustumVertex[FV_NearLowerLeft]  = Vector(m_left,  m_bottom, m_nearPlane);
        m_frustumVertex[FV_FarUpperLeft]   = Vector(m_left,  m_top,    m_farPlane);
        m_frustumVertex[FV_FarUpperRight]  = Vector(m_right, m_top,    m_farPlane);
        m_frustumVertex[FV_FarLowerRight]  = Vector(m_right, m_bottom, m_farPlane);
        m_frustumVertex[FV_FarLowerLeft]   = Vector(m_left,  m_bottom, m_farPlane);

        m_frustumVolume.setPlane(FP_Near,   Plane(Vector::negativeUnitZ, m_nearPlane));
        m_frustumVolume.setPlane(FP_Far,    Plane(Vector::unitZ, -m_farPlane));
        m_frustumVolume.setPlane(FP_Top,    Plane(Vector::unitY, -m_top));
        m_frustumVolume.setPlane(FP_Bottom, Plane(Vector::negativeUnitY, m_bottom));
        m_frustumVolume.setPlane(FP_Right,  Plane(Vector::unitX, m_right));
        m_frustumVolume.setPlane(FP_Left,   Plane(Vector::negativeUnitX, -m_left));
    }
    else
    {
        Fatal("unknown projection mode [%u]", static_cast<unsigned>(m_projectionMode));
    }
    _updateWorldFrustumVolume();
}

// ======================================================================================================================
void Camera::_updateWorldFrustumVolume()
{
    const X87::Rounder r;
    const Transform &t = getTransform_o2w();
    m_frustumVolume_w.transform(m_frustumVolume, t);
    for (int i = 0; i < FV_Max; ++i)
    {
        const double x = m_frustumVertex[i].x;
        const double y = m_frustumVertex[i].y;
        const double z = m_frustumVertex[i].z;
        // x87 order of the original: ((y*m01 + z*m02) + x*m00) + m03 etc.
        const float xw = static_cast<float>(r(r(r(r(y * t.matrix[0][1]) + r(z * t.matrix[0][2])) + r(x * t.matrix[0][0])) + t.matrix[0][3]));
        const float yw = static_cast<float>(r(r(r(r(z * t.matrix[1][2]) + r(y * t.matrix[1][1])) + r(x * t.matrix[1][0])) + t.matrix[1][3]));
        const float zw = static_cast<float>(r(r(r(r(static_cast<double>(t.matrix[2][2]) * z) + r(x * t.matrix[2][0])) + r(y * t.matrix[2][1])) + t.matrix[2][3]));
        m_frustumVertex_w[i] = Vector(xw, yw, zw);
    }
}

void Camera::positionChanged(bool dueToParentChange, const Vector &oldPosition)
{
    _updateWorldFrustumVolume();
    Object::positionChanged(dueToParentChange, oldPosition);
}

void Camera::rotationChanged(bool dueToParentChange)
{
    _updateWorldFrustumVolume();
    Object::rotationChanged(dueToParentChange);
}

void Camera::positionAndRotationChanged(bool dueToParentChange, const Vector &oldPosition)
{
    _updateWorldFrustumVolume();
    Object::positionChanged(dueToParentChange, oldPosition);                                   // sic: not positionAndRotationChanged
}

// ======================================================================================================================
void Camera::getViewport(int &x0, int &y0, int &x1, int &y1) const
{
    x0 = m_viewportX0;
    y0 = m_viewportY0;
    x1 = m_viewportWidth - 1 + x0;
    y1 = m_viewportHeight - 1 + y0;
}

void Camera::getViewport(float &x0, float &y0, float &x1, float &y1) const
{
    x0 = static_cast<float>(m_viewportX0);
    y0 = static_cast<float>(m_viewportY0);
    const X87::Rounder r;
    x1 = static_cast<float>(r(static_cast<double>(m_viewportWidth - 1) + static_cast<double>(x0)));    // fild; fadd st, [x0]
    y1 = static_cast<float>(r(static_cast<double>(m_viewportHeight - 1) + static_cast<double>(y0)));
}

void Camera::setViewport(int x0, int y0, int width, int height)
{
    m_viewportX0 = x0;
    m_viewportY0 = y0;
    m_viewportWidth = width;
    m_viewportHeight = height;
    setup();                                                                                    // vtable +0x68
}

void Camera::setNearPlane(float newNearPlane)
{
    m_nearPlane = newNearPlane;
    setup();
}

void Camera::setFarPlane(float newFarPlane)
{
    m_farPlane = newFarPlane;
    setup();
}

void Camera::setHorizontalFieldOfView(float newFieldOfView)
{
    m_horizontalFieldOfView = newFieldOfView;
    setup();
}

void Camera::setParallelProjection(float newLeft, float newTop, float newRight, float newBottom)
{
    m_left = newLeft;
    m_top = newTop;
    m_right = newRight;
    m_bottom = newBottom;
    m_projectionMode = PM_Parallel;
    setup();
}

// ======================================================================================================================
bool Camera::testVisibility_c(const Sphere &sphere) const { return m_frustumVolume.intersects(sphere); }
bool Camera::testVisibility_w(const Sphere &sphere) const { return m_frustumVolume_w.intersects(sphere); }

namespace
{
    inline bool inRange(float v) { return v >= -1.0f && v <= 1.0f; }     // fcomp -1.0f / fcomp 1.0f (NaN fails)
}

bool Camera::projectInCameraSpace(const Vector &v, float *x, float *y, float *z, bool testSides) const
{
    const X87::Rounder r;
    const float *m = &m_projectionMatrix.matrix[0][0];
    if (v.z < m_nearPlane)
        return false;
    if (v.z > m_farPlane)
        return false;
    const double vx = v.x, vy = v.y, vz = v.z;
    // w = ((m30*x + m32*z) + m31*y) + m33 (+0xd0, +0xd8, +0xd4, +0xdc)
    const float ooW = static_cast<float>(r(1.0 / r(r(r(r(m[12] * vx) + r(m[14] * vz)) + r(m[13] * vy)) + m[15])));
    const float px = static_cast<float>(r(r(r(r(r(m[0] * vx) + r(m[2] * vz)) + r(m[1] * vy)) + m[3]) * ooW));
    const float py = static_cast<float>(r(r(r(r(r(m[4] * vx) + r(m[6] * vz)) + r(m[5] * vy)) + m[7]) * ooW));
    if (testSides)
    {
        if (!inRange(px) || !inRange(py))
            return false;
    }
    const double halfW = r(static_cast<double>(m_viewportWidth) * 0.5);
    const double halfH = r(static_cast<double>(m_viewportHeight) * 0.5);
    *x = static_cast<float>(r(r(r(halfW * px) + m_viewportX0) + halfW));
    *y = static_cast<float>(r(r(-r(py * halfH) + m_viewportY0) + halfH));
    if (z)
        *z = static_cast<float>(r(r(r(r(r(m[8] * vx) + r(m[10] * vz)) + r(m[9] * vy)) + m[11]) * ooW));
    return true;
}

bool Camera::projectInCameraSpace(const Vector &v, float &x, float &y, float *z, float &projectedX, float &projectedY, bool &projectedOk) const
{
    const X87::Rounder r;
    const float *m = &m_projectionMatrix.matrix[0][0];
    projectedOk = false;
    if (v.z < m_nearPlane)
        return false;
    if (v.z > m_farPlane)
        return false;
    const double vx = v.x, vy = v.y, vz = v.z;
    // w = ((m32*z + m31*y) + m30*x) + m33
    const float ooW = static_cast<float>(r(1.0 / r(r(r(r(m[14] * vz) + r(m[13] * vy)) + r(m[12] * vx)) + m[15])));
    projectedX = static_cast<float>(r(r(r(r(r(m[2] * vz) + r(m[1] * vy)) + r(m[0] * vx)) + m[3]) * ooW));
    projectedY = static_cast<float>(r(r(r(r(r(m[6] * vz) + r(m[5] * vy)) + r(m[4] * vx)) + m[7]) * ooW));
    projectedOk = true;
    const bool xOk = inRange(projectedX);
    const bool yOk = inRange(projectedY);
    if (!xOk && !yOk)
        return false;
    const double halfW = r(static_cast<double>(m_viewportWidth) * 0.5);
    const double halfH = r(static_cast<double>(m_viewportHeight) * 0.5);
    x = static_cast<float>(r(r(r(halfW * projectedX) + m_viewportX0) + halfW));
    y = static_cast<float>(r(r(-r(halfH * projectedY) + m_viewportY0) + halfH));
    if (z)
        *z = static_cast<float>(r(r(r(r(r(m[10] * vz) + r(m[9] * vy)) + r(m[8] * vx)) + m[11]) * ooW));
    return xOk && yOk;
}

bool Camera::computeRadiusInScreenSpace(const Vector &vector, float radius, float &screenRadius) const
{
    const X87::Rounder r;
    Vector position = vector;
    if (position.z < m_nearPlane)
        position.z = static_cast<float>(r(static_cast<double>(position.z) + radius));
    else if (position.z > m_farPlane)
        position.z = static_cast<float>(r(static_cast<double>(position.z) - radius));

    float screenX0 = 0.0f;
    float screenY = 0.0f;
    if (!projectInCameraSpace(position, &screenX0, &screenY, nullptr, false))
        return false;

    Vector position2 = vector;
    position2.x = static_cast<float>(r(static_cast<double>(position2.x) + radius));
    // the binary reuses the radius argument slot for screenX1: when the second projection fails (z outside near/far) nothing is written and the
    // result is |radius - screenX0|
    float screenX1 = radius;
    projectInCameraSpace(position2, &screenX1, &screenY, nullptr, false);
    const double delta = r(static_cast<double>(screenX1) - static_cast<double>(screenX0));
    screenRadius = static_cast<float>(delta < 0 ? -delta : delta);
    return true;
}

const Vector Camera::reverseProjectInViewportSpace(int x, int y) const
{
    const X87::Rounder r;
    const float deltaX = static_cast<float>(r(r(static_cast<double>(x) + 0.5) / static_cast<double>(m_viewportWidth)));    // fild; fadd 0.5f; fidiv; fstp
    const float deltaY = static_cast<float>(r(r(static_cast<double>(y) + 0.5) / static_cast<double>(m_viewportHeight)));
    if (m_projectionMode == PM_Perspective)
    {
        const Vector &ul = m_frustumVertex[FV_NearUpperLeft];
        const Vector &ur = m_frustumVertex[FV_NearUpperRight];
        const Vector &ll = m_frustumVertex[FV_NearLowerLeft];
        const float rx = static_cast<float>(r(r(r(static_cast<double>(ur.x) - ul.x) * deltaX) + ul.x));
        const float ry = static_cast<float>(r(r(r(static_cast<double>(ll.y) - ul.y) * deltaY) + ul.y));
        return Vector(rx, ry, m_nearPlane);
    }
    if (m_projectionMode == PM_Parallel)
    {
        const float rx = static_cast<float>(r(r(r(static_cast<double>(m_right) - m_left) * deltaX) + m_left));
        const float ry = static_cast<float>(r(r(r(static_cast<double>(m_bottom) - m_top) * deltaY) + m_top));
        return Vector(rx, ry, m_nearPlane);
    }
    return Vector::zero;
}

const Vector Camera::reverseProjectInViewportSpace(float xViewport, float yViewport, float zCamera) const
{
    if (m_projectionMode == PM_Perspective)
    {
        const X87::Rounder r;
        const double ySide = r(r(static_cast<double>(yViewport) + 0.5) * 2.0);                              // fld y; fadd 0.5f; fadd st0,st0
        const double yFraction = r(r(static_cast<double>(m_viewportHeight) - ySide) * m_oneOverViewportHeight);
        const double xSide = r(r(r(static_cast<double>(xViewport) + 0.5) * 2.0) - static_cast<double>(m_viewportWidth));
        const double xFraction = r(xSide * m_oneOverViewportWidth);
        const float rx = static_cast<float>(r(xFraction * r(static_cast<double>(zCamera) * m_tanOfHalfHorizontalFov)));
        const float ry = static_cast<float>(r(yFraction * r(static_cast<double>(zCamera) * m_tanOfHalfVerticalFov)));
        return Vector(rx, ry, zCamera);
    }
    return Vector::zero;
}

// ======================================================================================================================
void Camera::applyState() const
{
    const Transform &objectToWorld = getTransform_o2w();
    Transform worldToCamera(Transform::IF_none);
    worldToCamera.invert(objectToWorld);
    const Vector position(objectToWorld.matrix[0][3], objectToWorld.matrix[1][3], objectToWorld.matrix[2][3]);
    Graphics::setWorldToCameraTransform(worldToCamera, position);
    Graphics::setProjectionMatrix(m_projectionMatrix);
    Graphics::setViewport(m_viewportX0, m_viewportY0, m_viewportWidth, m_viewportHeight, 0.0f, 1.0f);
}

void Camera::beginScene() const
{
    applyState();
    ShaderPrimitiveSorter::setCurrentCamera(*this);
}

void Camera::endScene() const
{
    ShaderPrimitiveSorter::clearCurrentCamera();
}

void Camera::renderScene() const
{
    if (isActive())
    {
        beginScene();                                                                          // vtable +0x5c
        drawScene();                                                                           // vtable +0x60
        endScene();                                                                            // vtable +0x64
    }
}
