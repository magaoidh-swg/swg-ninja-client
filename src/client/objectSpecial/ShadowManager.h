// ShadowManager.h -- the shadow options of the client ("ClientObject" machine options renderShadows / shadowDetailLevel / volumetricShadowDistanceLevel / meshShadows /
// skeletalShadows) and the distance tests that decide whether a simple (blob) or volumetric shadow is worth rendering.
//
#ifndef SWG_CLIENT_OBJECTSPECIAL_SHADOWMANAGER_H
#define SWG_CLIENT_OBJECTSPECIAL_SHADOWMANAGER_H

class Camera;
class Vector;

class ShadowManager
{
public:
    static void install();
    static void remove();

    static bool getEnabled();
    static void setEnabled(bool enabled);
    static bool getAllowed();
    static void setAllowed(bool allowed);

    static void setMeshShadowsNone(bool meshShadowsNone);
    static bool getMeshShadowsVolumetric();
    static void setMeshShadowsVolumetric(bool meshShadowsVolumetric);

    static bool getSkeletalShadowsNone();
    static void setSkeletalShadowsNone(bool skeletalShadowsNone);
    static bool getSkeletalShadowsSimple();
    static void setSkeletalShadowsSimple(bool skeletalShadowsSimple);
    static bool getSkeletalShadowsVolumetric();
    static void setSkeletalShadowsVolumetric(bool skeletalShadowsVolumetric);

    static void setVolumetricShadowDistanceLevel(float volumetricShadowDistanceLevel);
    static float getVolumetricShadowDistanceLevel();
    static void setShadowDetailLevel(float shadowDetailLevel);
    static float getShadowDetailLevel();

    static float getSimpleShadowDistance();
    static float getVolumetricShadowDistance();
    static float getMaximumVolumetricShadowDistance();

    static bool simpleShouldRender(const Camera &camera, const Vector &position_w, float radius);
    static bool volumetricShouldRender(const Camera &camera, const Vector &position_w, float radius);

    // the skeletal shadow type values
    enum SkeletalShadowType { SST_none = 0, SST_simple = 1, SST_volumetric = 2 };
    static int getSkeletalShadowType();

    // restores the initial state of the statics (a freshly started process)
    static void resetForTesting();

private:
    ShadowManager();
};

#endif
