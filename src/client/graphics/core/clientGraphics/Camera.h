// Camera (sizeof 0x1f4, derives from sharedObject Object)
// Camera.h
//
// Every floating point routine follows the x87 operation order of the original; intermediates that stay on the x87 stack are modelled in double
// (PC_53 convention).
#ifndef SWG_CLIENT_GRAPHICS_CORE_CAMERA_H
#define SWG_CLIENT_GRAPHICS_CORE_CAMERA_H

#include "GraphicsApi.h"
#include "Object.h"
#include "Sphere.h"
#include "Vector.h"
#include "Volume.h"
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

#pragma pack(push, 4)
class Camera : public Object
{
public:
    enum FrustumVertex
    {
        FV_NearUpperLeft  = 0,
        FV_NearUpperRight = 1,
        FV_NearLowerRight = 2,
        FV_NearLowerLeft  = 3,
        FV_FarUpperLeft   = 4,
        FV_FarUpperRight  = 5,
        FV_FarLowerRight  = 6,
        FV_FarLowerLeft   = 7,
        FV_Max            = 8
    };

    enum FrustumPlane
    {
        FP_Near   = 0,
        FP_Far    = 1,
        FP_Top    = 2,
        FP_Right  = 3,
        FP_Bottom = 4,
        FP_Left   = 5,
        FP_Max    = 6
    };

    enum ProjectionMode
    {
        PM_Perspective,
        PM_Parallel
    };

public:
    static void install();                                                   // empty in this build

    Camera();
    virtual ~Camera();

    void applyState() const;
    void renderScene() const;

    bool testVisibility_c(const Sphere &sphere) const;
    bool testVisibility_w(const Sphere &sphere) const;

    // thiscall in the binary: (vector, x*, y*, z*, testSides) / (vector, x&, y&, z*, projectedX&, projectedY&, projectedOk&)
    bool projectInCameraSpace(const Vector &vector, float *x, float *y, float *z, bool testSides = true) const;
    bool projectInCameraSpace(const Vector &vector, float &x, float &y, float *z, float &projectedX, float &projectedY, bool &projectedOk) const;
    bool projectInWorldSpace(const Vector &vector, float *x, float *y, float *z, bool testSides = true) const
    {
        return projectInCameraSpace(rotateTranslate_w2o(vector), x, y, z, testSides);
    }
    bool projectInWorldSpace(const Vector &vector, float &x, float &y, float *z, float &projectedX, float &projectedY, bool &projectedOk) const
    {
        return projectInCameraSpace(rotateTranslate_w2o(vector), x, y, z, projectedX, projectedY, projectedOk);
    }
    bool computeRadiusInScreenSpace(const Vector &vector, float radius, float &screenRadius) const;

    const Vector reverseProjectInViewportSpace(int x, int y) const;
    const Vector reverseProjectInScreenSpace(int x, int y) const { return reverseProjectInViewportSpace(x - m_viewportX0, y - m_viewportY0); }
    const Vector reverseProjectInViewportSpace(float xViewport, float yViewport, float zCamera) const;
    const Vector reverseProjectInScreenSpace(float xViewport, float yViewport, float zCamera) const
    {
        return reverseProjectInViewportSpace(xViewport - static_cast<float>(m_viewportX0), yViewport - static_cast<float>(m_viewportY0), zCamera);
    }

    int   getViewportX0() const { return m_viewportX0; }
    int   getViewportY0() const { return m_viewportY0; }
    int   getViewportWidth() const { return m_viewportWidth; }
    int   getViewportHeight() const { return m_viewportHeight; }
    void  getViewport(int &x0, int &y0, int &x1, int &y1) const;
    void  getViewport(float &x0, float &y0, float &x1, float &y1) const;
    void  setViewport(int x0, int y0, int width, int height);

    void  setNearPlane(float newNearPlane);
    void  setFarPlane(float newFarPlane);
    float getNearPlane() const { return m_nearPlane; }
    float getFarPlane() const { return m_farPlane; }
    void  setHorizontalFieldOfView(float newFieldOfView);
    float getHorizontalFieldOfView() const { return m_horizontalFieldOfView; }
    float getVerticalFieldOfView() const { return m_verticalFieldOfView; }
    float getTanOfHalfHorizontalFov() const { return m_tanOfHalfHorizontalFov; }
    float getTanOfHalfVerticalFov() const { return m_tanOfHalfVerticalFov; }
    float getOneOverViewportWidth() const { return m_oneOverViewportWidth; }
    float getOneOverViewportHeight() const { return m_oneOverViewportHeight; }

    const Vector &getFrustumVertex(FrustumVertex which) const { return m_frustumVertex[which]; }
    const Vector *getFrustumVertices() const { return m_frustumVertex; }
    int           getNumberOfFrustumVertices() const { return FV_Max; }
    const Vector &getFrustumVertex_w(FrustumVertex which) const { return m_frustumVertex_w[which]; }
    const Vector *getFrustumVertices_w() const { return m_frustumVertex_w; }
    const Volume &getFrustumVolume() const { return m_frustumVolume; }
    const Volume &getWorldFrustumVolume() const { return m_frustumVolume_w; }

    void           setParallelProjection(float newLeft, float newTop, float newRight, float newBottom);
    ProjectionMode getProjectionMode() const { return static_cast<ProjectionMode>(m_projectionMode); }
    const GlMatrix4x4 &getProjectionMatrix() const { return m_projectionMatrix; }

protected:
    virtual void beginScene() const;
    virtual void drawScene() const = 0;                                      // slot 24
    virtual void endScene() const;

    virtual void positionChanged(bool dueToParentChange, const Vector &oldPosition);
    virtual void rotationChanged(bool dueToParentChange);
    virtual void positionAndRotationChanged(bool dueToParentChange, const Vector &oldPosition);

    virtual void setup();
    void _updateWorldFrustumVolume();

private:
    Camera(const Camera &);
    Camera &operator=(const Camera &);

    GlMatrix4x4  m_projectionMatrix;            // +0x0a0
    int          m_viewportX0;                  // +0x0e0
    int          m_viewportY0;                  // +0x0e4
    int          m_viewportWidth;               // +0x0e8
    int          m_viewportHeight;              // +0x0ec
    float        m_oneOverViewportWidth;        // +0x0f0
    float        m_oneOverViewportHeight;       // +0x0f4
    float        m_nearPlane;                   // +0x0f8
    float        m_farPlane;                    // +0x0fc
    float        m_horizontalFieldOfView;       // +0x100
    float        m_verticalFieldOfView;         // +0x104
    float        m_tanOfHalfHorizontalFov;      // +0x108
    float        m_tanOfHalfVerticalFov;        // +0x10c
    Vector       m_frustumVertex[FV_Max];       // +0x110
    Volume       m_frustumVolume;               // +0x170
    mutable Vector m_frustumVertex_w[FV_Max];   // +0x178
    mutable Volume m_frustumVolume_w;           // +0x1d8
    int          m_projectionMode;              // +0x1e0
    float        m_left;                        // +0x1e4
    float        m_top;                         // +0x1e8
    float        m_right;                       // +0x1ec
    float        m_bottom;                      // +0x1f0
};
#pragma pack(pop)

SWG_ORIGINAL_LAYOUT(sizeof(Camera) == 0x1f4, "Camera is 0x1f4 bytes (Object 0xa0 + 0x154)");

#endif
