// ShadowManager.cpp -- see ShadowManager.h.
#include "ShadowManager.h"

#include "DebugFlags.h"
#include "ExitChain.h"
#include "LocalMachineOptionManager.h"
#include "ShadowBlobManager.h"
#include "ShadowVolume.h"
#include "SpecialSupport.h"
#include "Transform.h"
#include "Vector.h"
#include "clientGraphics/Camera.h"
#include "clientGraphics/Graphics.h"

namespace
{
    // the statics of the original
    bool  s_renderShadows;
    bool  s_allowed = true;
    bool  s_debugReport;
    float s_volumetricShadowDistanceLevel;
    float s_shadowDetailLevel;
    bool  s_meshShadows;
    int   s_skeletalShadows;                      // 0 none, 1 simple, 2 volumetric
    float s_simpleShadowDistance;
    float s_maximumVolumetricShadowDistance;
    float s_volumetricShadowDistance;

    const float cms_minimumVolumetricShadowDistance = 128.0f;
    const float cms_maximumVolumetricShadowDistance = 512.0f;
    const float cms_minimumSimpleShadowDistance = 32.0f;
    const float cms_maximumSimpleShadowDistance = 256.0f;
    const float cms_ignoreRatio = 10.0f / 800.0f;

    void updateShadows()
    {
        ShadowBlobManager::setEnabled(s_skeletalShadows == 1);
        ShadowVolume::setEnabled(s_meshShadows || s_skeletalShadows == 2);
    }

    // clamp to [0, 1] as the original does: a negative value becomes 0, a value above 1 becomes 1, anything else (NaN included) is kept
    float clampUnit(float v)
    {
        if (v < 0.0f)
            return 0.0f;
        if (v > 1.0f)
            return 1.0f;
        return v;
    }

    bool shouldRender(const Camera &camera, const Vector &position_w, float radius, float maximumDistance)
    {
        using SpecialSupport::d;
        using SpecialSupport::f;
        if (!s_renderShadows)
            return false;

        const X87::Rounder rd;
        // smallest screen radius worth a shadow: __ftol(render target width * 10/800)
        const double scaledWidth = rd(static_cast<double>(Graphics::getCurrentRenderTargetWidth()) * cms_ignoreRatio);
        const int ignoreSize = static_cast<int>(scaledWidth);
        float screenRadius = 0.0f;

        const Transform &cameraTransform = camera.getTransform_o2w();
        const float (*m)[4] = cameraTransform.matrix;
        const double dx = rd(d(position_w.x) - m[0][3]);
        const double dy = rd(d(position_w.y) - m[1][3]);
        const double dz = rd(d(position_w.z) - m[2][3]);
        const Vector local = SpecialSupport::inverseRotate(cameraTransform, dx, dy, dz, rd);
        const bool onScreen = camera.computeRadiusInScreenSpace(local, radius, screenRadius);
        if (onScreen && static_cast<double>(ignoreSize) > static_cast<double>(screenRadius))
            return false;

        // distance: dx is stored as a float, dy / dz stay in registers, (dz*dz + dy*dy) + dx*dx against the squared maximum
        const float cx = f(rd(d(m[0][3]) - position_w.x));
        const double cy = rd(d(m[1][3]) - position_w.y);
        const double cz = rd(d(m[2][3]) - position_w.z);
        const double squared = rd(rd(rd(cz * cz) + rd(cy * cy)) + rd(d(cx) * cx));
        const double limit = rd(d(maximumDistance) * maximumDistance);
        return !(limit < squared);                                                   // false only when limit < squared (an unordered value gives true)
    }
}

void ShadowManager::install()
{
    LocalMachineOptionManager::registerOption(s_renderShadows, "ClientObject", "renderShadows");
    LocalMachineOptionManager::registerOption(s_shadowDetailLevel, "ClientObject", "shadowDetailLevel");
    setShadowDetailLevel(s_shadowDetailLevel);
    LocalMachineOptionManager::registerOption(s_volumetricShadowDistanceLevel, "ClientObject", "volumetricShadowDistanceLevel");
    setVolumetricShadowDistanceLevel(s_volumetricShadowDistanceLevel);
    LocalMachineOptionManager::registerOption(s_meshShadows, "ClientObject", "meshShadows");
    LocalMachineOptionManager::registerOption(s_skeletalShadows, "ClientObject", "skeletalShadows");
    updateShadows();
    DebugFlags::registerFlag(s_debugReport, "ClientObject", "reportShadowManager");
    ExitChain::add(&ShadowManager::remove, "ShadowManagerNamespace::remove", 0, false);
}

void ShadowManager::remove() { DebugFlags::unregisterFlag(s_debugReport); }

bool ShadowManager::getEnabled() { return s_renderShadows; }
void ShadowManager::setEnabled(bool enabled) { s_renderShadows = enabled; }
bool ShadowManager::getAllowed() { return s_allowed; }
void ShadowManager::setAllowed(bool allowed) { s_allowed = allowed; }

void ShadowManager::setMeshShadowsNone(bool meshShadowsNone)
{
    if (meshShadowsNone)
        s_meshShadows = false;
    updateShadows();
}

bool ShadowManager::getMeshShadowsVolumetric() { return s_meshShadows; }

void ShadowManager::setMeshShadowsVolumetric(bool meshShadowsVolumetric)
{
    if (meshShadowsVolumetric)
        s_meshShadows = true;
    updateShadows();
}

bool ShadowManager::getSkeletalShadowsNone() { return s_skeletalShadows == 0; }
void ShadowManager::setSkeletalShadowsNone(bool skeletalShadowsNone)
{
    if (skeletalShadowsNone)
        s_skeletalShadows = 0;
    updateShadows();
}
bool ShadowManager::getSkeletalShadowsSimple() { return s_skeletalShadows == 1; }
void ShadowManager::setSkeletalShadowsSimple(bool skeletalShadowsSimple)
{
    if (skeletalShadowsSimple)
        s_skeletalShadows = 1;
    updateShadows();
}
bool ShadowManager::getSkeletalShadowsVolumetric() { return s_skeletalShadows == 2; }
void ShadowManager::setSkeletalShadowsVolumetric(bool skeletalShadowsVolumetric)
{
    if (skeletalShadowsVolumetric)
        s_skeletalShadows = 2;
    updateShadows();
}
int ShadowManager::getSkeletalShadowType() { return s_skeletalShadows; }

// maximum volumetric distance = (512 - 128) * level + 128
void ShadowManager::setVolumetricShadowDistanceLevel(float volumetricShadowDistanceLevel)
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;
    s_volumetricShadowDistanceLevel = clampUnit(volumetricShadowDistanceLevel);
    s_maximumVolumetricShadowDistance =
        f(rd(rd(rd(d(cms_maximumVolumetricShadowDistance) - cms_minimumVolumetricShadowDistance) * s_volumetricShadowDistanceLevel) + cms_minimumVolumetricShadowDistance));
    setShadowDetailLevel(s_shadowDetailLevel);
}

float ShadowManager::getVolumetricShadowDistanceLevel() { return s_volumetricShadowDistanceLevel; }
float ShadowManager::getMaximumVolumetricShadowDistance() { return s_maximumVolumetricShadowDistance; }

// simple = (256 - 32) * detail + 32, volumetric = (maximum - 128) * detail + 128
void ShadowManager::setShadowDetailLevel(float shadowDetailLevel)
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const X87::Rounder rd;
    s_shadowDetailLevel = clampUnit(shadowDetailLevel);
    s_simpleShadowDistance =
        f(rd(rd(rd(d(cms_maximumSimpleShadowDistance) - cms_minimumSimpleShadowDistance) * s_shadowDetailLevel) + cms_minimumSimpleShadowDistance));
    s_volumetricShadowDistance =
        f(rd(rd(rd(d(s_maximumVolumetricShadowDistance) - cms_minimumVolumetricShadowDistance) * s_shadowDetailLevel) + cms_minimumVolumetricShadowDistance));
}

float ShadowManager::getShadowDetailLevel() { return s_shadowDetailLevel; }
float ShadowManager::getSimpleShadowDistance() { return s_simpleShadowDistance; }
float ShadowManager::getVolumetricShadowDistance() { return s_volumetricShadowDistance; }

bool ShadowManager::simpleShouldRender(const Camera &camera, const Vector &position_w, float radius)
{
    return shouldRender(camera, position_w, radius, s_simpleShadowDistance);
}

bool ShadowManager::volumetricShouldRender(const Camera &camera, const Vector &position_w, float radius)
{
    return shouldRender(camera, position_w, radius, s_volumetricShadowDistance);
}

void ShadowManager::resetForTesting()
{
    s_renderShadows = false;
    s_allowed = true;
    s_debugReport = false;
    s_volumetricShadowDistanceLevel = 0.0f;
    s_shadowDetailLevel = 0.0f;
    s_meshShadows = false;
    s_skeletalShadows = 0;
    s_simpleShadowDistance = 0.0f;
    s_maximumVolumetricShadowDistance = 0.0f;
    s_volumetricShadowDistance = 0.0f;
}
