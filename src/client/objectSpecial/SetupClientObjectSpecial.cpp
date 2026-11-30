// SetupClientObjectSpecial.cpp -- see SetupClientObjectSpecial.h (SetupClientObject::install).
#include "SetupClientObjectSpecial.h"

#include "BeamAppearance.h"
#include "BeamAppearanceTemplate.h"
#include "ClientObjectServices.h"
#include "HardpointObject.h"
#include "MarkerAppearance.h"
#include "MarkerAppearanceTemplate.h"
#include "MeshAppearance.h"
#include "RibbonAppearance.h"
#include "RibbonTrailAppearance.h"
#include "ShadowBlobManager.h"
#include "ShadowManager.h"
#include "ShadowVolume.h"
#include "SpriteAppearance.h"
#include "SpriteAppearanceTemplate.h"
#include "TimerObject.h"
#include "TrailAppearance.h"
#include "Vector.h"

namespace
{
    // the ClientObjectHost seams (the originals call these directly)
    bool seamRenderShadows() { return ShadowManager::getEnabled(); }
    bool seamManagerFlag() { return ShadowManager::getAllowed(); }
    bool seamMeshShadows() { return ShadowManager::getMeshShadowsVolumetric(); }
    bool seamSkeletalShadowsIsZero() { return ShadowManager::getSkeletalShadowsNone(); }
    bool seamSkeletalShadowsIsOne() { return ShadowManager::getSkeletalShadowsSimple(); }
    bool seamVolumetricUsable() { return ShadowVolume::getEnabled(); }

    void *seamShadowVolumeCreate(bool usesVertexShader, const char *name)
    {
        return new ShadowVolume(usesVertexShader ? ShadowVolume::ST_vertexShader : ShadowVolume::ST_fixedFunction, ShadowVolume::PT_static, name);
    }
    void seamShadowVolumeDestroy(void *shadowVolume) { delete static_cast<ShadowVolume *>(shadowVolume); }
    void seamShadowVolumeAddPrimitive(void *shadowVolume, const StaticVertexBuffer *vertexBuffer, const StaticIndexBuffer *indexBuffer)
    {
        static_cast<ShadowVolume *>(shadowVolume)->addPrimitive(vertexBuffer, indexBuffer);
    }
    void seamShadowVolumeRender(void *shadowVolume, Object *owner, const MeshAppearance *appearance)
    {
        static_cast<ShadowVolume *>(shadowVolume)->render(owner, appearance);
    }
    // the skeletal (animating) volume of SoftwareBlendSkeletalShaderPrimitive::prepareToDraw
    bool seamSkeletalShadowsIsVolumetric() { return ShadowManager::getSkeletalShadowsVolumetric(); }
    void *seamShadowVolumeCreateAnimating(bool usesVertexShader, const char *name)                              // the primitive type is 1 (animating)
    {
        return new ShadowVolume(usesVertexShader ? ShadowVolume::ST_vertexShader : ShadowVolume::ST_fixedFunction, ShadowVolume::PT_animating, name);
    }
    void seamShadowVolumeAddSystemPrimitive(void *shadowVolume, const SystemVertexBuffer *vertexBuffer, const StaticIndexBuffer *indexBuffer)
    {
        static_cast<ShadowVolume *>(shadowVolume)->addPrimitive(vertexBuffer, indexBuffer);
    }
    void seamShadowVolumeRenderAppearance(void *shadowVolume, Object *owner, const Appearance *appearance)
    {
        static_cast<ShadowVolume *>(shadowVolume)->render(owner, appearance);
    }
    void seamShadowBlobRender(MeshAppearance *appearance) { ShadowBlobManager::renderShadowBlobs(*appearance); }
    void seamShadowBlobTouchVertex(const float *vertex, float u, float v)
    {
        ShadowBlobManager::addVertex(Vector(vertex[0], vertex[1], vertex[2]), u, v);
    }
}

void SetupClientObjectSpecial::installBeforeDetail()
{
    TimerObject::install();
    HardpointObject::install();
    SpriteAppearance::install();
    SpriteAppearanceTemplate::install();
}

void SetupClientObjectSpecial::installBeams()
{
    BeamAppearance::install();
    BeamAppearanceTemplate::install();
    MarkerAppearance::install();
    MarkerAppearanceTemplate::install();
}

void SetupClientObjectSpecial::installShadows()
{
    ShadowManager::install();
    ShadowVolume::install();
}

void SetupClientObjectSpecial::installTrails()
{
    TrailAppearance::install();
    RibbonAppearance::install();
    RibbonTrailAppearance::install();
}

void SetupClientObjectSpecial::installShadowBlobs()
{
    ShadowBlobManager::install();
}

void SetupClientObjectSpecial::installAll()
{
    installBeforeDetail();
    installBeams();
    installShadows();
    installTrails();
    installShadowBlobs();
}

void SetupClientObjectSpecial::bindClientObjectHost()
{
    ClientObjectHost host = ClientObjectHost::get();
    host.shadowRenderShadows = &seamRenderShadows;
    host.shadowManagerFlag = &seamManagerFlag;
    host.shadowMeshShadows = &seamMeshShadows;
    host.shadowSkeletalShadowsIsZero = &seamSkeletalShadowsIsZero;
    host.shadowSkeletalShadowsIsOne = &seamSkeletalShadowsIsOne;
    host.shadowVolumetricUsable = &seamVolumetricUsable;
    host.shadowVolumeCreate = &seamShadowVolumeCreate;
    host.shadowVolumeDestroy = &seamShadowVolumeDestroy;
    host.shadowVolumeAddPrimitive = &seamShadowVolumeAddPrimitive;
    host.shadowVolumeRender = &seamShadowVolumeRender;
    host.shadowBlobRender = &seamShadowBlobRender;
    host.shadowBlobTouchVertex = &seamShadowBlobTouchVertex;
    host.shadowSkeletalShadowsIsVolumetric = &seamSkeletalShadowsIsVolumetric;
    host.shadowVolumeCreateAnimating = &seamShadowVolumeCreateAnimating;
    host.shadowVolumeAddSystemPrimitive = &seamShadowVolumeAddSystemPrimitive;
    host.shadowVolumeRenderAppearance = &seamShadowVolumeRenderAppearance;
    ClientObjectHost::set(host);
}
