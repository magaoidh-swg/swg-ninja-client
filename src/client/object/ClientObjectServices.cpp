// ClientObjectServices.cpp -- see ClientObjectServices.h.
#include "ClientObjectServices.h"

#include "AxialBox.h"
#include "ConfigFile.h"
#include "DpvsBridge.h"
#include "IndexedTriangleList.h"
#include "Object.h"
#include "RenderWorld.h"
#include "ShaderHost.h"
#include "Sphere.h"
#include "UtilityDiag.h"

#include <set>
#include <string>

namespace
{
    // ---------------------------------------------------------------------------------------------------------------------------
    // defaults of the host table
    std::set<std::string> s_reported;
    void unimplementedOnce(const char *what)
    {
        if (s_reported.insert(what).second)
            UtilityDiag::unimplemented(what);
    }

    bool defaultAsynchronousLoaderIsEnabled() { return false; }                      // the default for a host that has not bound the asynchronous loader
    void defaultAsynchronousLoaderDisable() {}
    void defaultAsynchronousLoaderEnable() {}
    void defaultAsynchronousLoaderAdd(const char *, void (*)(void *), void *)
    {
        unimplementedOnce("AsynchronousLoader::add: the asynchronous loader is not reconstructed; the caller should not reach it while isEnabled is false");
    }
    void defaultAsynchronousLoaderRemove(void (*)(void *), void *) {}
    bool defaultReadFile(const char *fileName, std::vector<uint8_t> &data)
    {
        return ShaderHost::services().loadFile && ShaderHost::services().loadFile(fileName, data);
    }
    bool defaultFileExists(const char *fileName)
    {
        return ShaderHost::services().fileExists && ShaderHost::services().fileExists(fileName);
    }
    int defaultMemoryManagerGetLimit() { return 2047; }
    void defaultRenderWorldAddObjectNotification(Object *) {}                         // the default for a host that has not bound RenderWorld (its notification does nothing without DPVS)
    bool defaultFalse() { return false; }
    bool defaultTrue() { return true; }
    void *defaultShadowVolumeCreate(bool, const char *)
    {
        unimplementedOnce("ShadowVolume: shadow volumes are out of scope of client-object-appearances");
        return nullptr;
    }
    void defaultShadowVolumeDestroy(void *) {}
    void defaultShadowVolumeAddPrimitive(void *, const StaticVertexBuffer *, const StaticIndexBuffer *) {}
    void defaultShadowVolumeRender(void *, Object *, const MeshAppearance *)
    {
        unimplementedOnce("ShadowVolume::render: shadow volumes are out of scope of client-object-appearances");
    }
    void defaultShadowBlobRender(MeshAppearance *)
    {
        unimplementedOnce("MeshAppearance shadow blob rendering: shadow blobs are out of scope of client-object-appearances");
    }
    void defaultShadowBlobTouchVertex(const float *, float, float)
    {
        unimplementedOnce("ShadowBlob vertex recording: shadow blobs are out of scope of client-object-appearances");
    }

    void *defaultShadowVolumeCreateAnimating(bool, const char *)
    {
        unimplementedOnce("ShadowVolume of a skeletal primitive: no shadow volume factory is bound");
        return nullptr;
    }
    void defaultShadowVolumeAddSystemPrimitive(void *, const SystemVertexBuffer *, const StaticIndexBuffer *) {}
    void defaultShadowVolumeRenderAppearance(void *, Object *, const Appearance *) {}

    ClientObjectHost defaults()
    {
        ClientObjectHost h;
        h.asynchronousLoaderIsEnabled = &defaultAsynchronousLoaderIsEnabled;
        h.asynchronousLoaderDisable = &defaultAsynchronousLoaderDisable;
        h.asynchronousLoaderEnable = &defaultAsynchronousLoaderEnable;
        h.asynchronousLoaderAdd = &defaultAsynchronousLoaderAdd;
        h.asynchronousLoaderRemove = &defaultAsynchronousLoaderRemove;
        h.readFile = &defaultReadFile;
        h.fileExists = &defaultFileExists;
        h.memoryManagerGetLimit = &defaultMemoryManagerGetLimit;
        h.dataLintIsEnabled = &defaultFalse;
        h.renderWorldAddObjectNotification = &defaultRenderWorldAddObjectNotification;
        h.shadowRenderShadows = &defaultFalse;
        h.shadowManagerFlag = &defaultTrue;                  // the original's flag is initialised to 1
        h.shadowMeshShadows = &defaultFalse;
        h.shadowSkeletalShadowsIsZero = &defaultTrue;              // the original's value is zero until the option is read
        h.shadowSkeletalShadowsIsOne = &defaultFalse;
        h.shadowVolumetricUsable = &defaultFalse;
        h.shadowVolumeCreate = &defaultShadowVolumeCreate;
        h.shadowVolumeDestroy = &defaultShadowVolumeDestroy;
        h.shadowVolumeAddPrimitive = &defaultShadowVolumeAddPrimitive;
        h.shadowVolumeRender = &defaultShadowVolumeRender;
        h.shadowBlobRender = &defaultShadowBlobRender;
        h.shadowBlobTouchVertex = &defaultShadowBlobTouchVertex;
        h.shadowSkeletalShadowsIsVolumetric = &defaultFalse;
        h.shadowVolumeCreateAnimating = &defaultShadowVolumeCreateAnimating;
        h.shadowVolumeAddSystemPrimitive = &defaultShadowVolumeAddSystemPrimitive;
        h.shadowVolumeRenderAppearance = &defaultShadowVolumeRenderAppearance;
        return h;
    }

    ClientObjectHost &table()
    {
        static ClientObjectHost s_table = defaults();
        return s_table;
    }
}

const ClientObjectHost &ClientObjectHost::get() { return table(); }

void ClientObjectHost::set(const ClientObjectHost &host)
{
    const ClientObjectHost d = defaults();
    ClientObjectHost &t = table();
    t.asynchronousLoaderIsEnabled = host.asynchronousLoaderIsEnabled ? host.asynchronousLoaderIsEnabled : d.asynchronousLoaderIsEnabled;
    t.asynchronousLoaderDisable = host.asynchronousLoaderDisable ? host.asynchronousLoaderDisable : d.asynchronousLoaderDisable;
    t.asynchronousLoaderEnable = host.asynchronousLoaderEnable ? host.asynchronousLoaderEnable : d.asynchronousLoaderEnable;
    t.asynchronousLoaderAdd = host.asynchronousLoaderAdd ? host.asynchronousLoaderAdd : d.asynchronousLoaderAdd;
    t.asynchronousLoaderRemove = host.asynchronousLoaderRemove ? host.asynchronousLoaderRemove : d.asynchronousLoaderRemove;
    t.readFile = host.readFile ? host.readFile : d.readFile;
    t.fileExists = host.fileExists ? host.fileExists : d.fileExists;
    t.memoryManagerGetLimit = host.memoryManagerGetLimit ? host.memoryManagerGetLimit : d.memoryManagerGetLimit;
    t.dataLintIsEnabled = host.dataLintIsEnabled ? host.dataLintIsEnabled : d.dataLintIsEnabled;
    t.renderWorldAddObjectNotification = host.renderWorldAddObjectNotification ? host.renderWorldAddObjectNotification : d.renderWorldAddObjectNotification;
    t.shadowRenderShadows = host.shadowRenderShadows ? host.shadowRenderShadows : d.shadowRenderShadows;
    t.shadowManagerFlag = host.shadowManagerFlag ? host.shadowManagerFlag : d.shadowManagerFlag;
    t.shadowMeshShadows = host.shadowMeshShadows ? host.shadowMeshShadows : d.shadowMeshShadows;
    t.shadowSkeletalShadowsIsZero = host.shadowSkeletalShadowsIsZero ? host.shadowSkeletalShadowsIsZero : d.shadowSkeletalShadowsIsZero;
    t.shadowSkeletalShadowsIsOne = host.shadowSkeletalShadowsIsOne ? host.shadowSkeletalShadowsIsOne : d.shadowSkeletalShadowsIsOne;
    t.shadowVolumetricUsable = host.shadowVolumetricUsable ? host.shadowVolumetricUsable : d.shadowVolumetricUsable;
    t.shadowVolumeCreate = host.shadowVolumeCreate ? host.shadowVolumeCreate : d.shadowVolumeCreate;
    t.shadowVolumeDestroy = host.shadowVolumeDestroy ? host.shadowVolumeDestroy : d.shadowVolumeDestroy;
    t.shadowVolumeAddPrimitive = host.shadowVolumeAddPrimitive ? host.shadowVolumeAddPrimitive : d.shadowVolumeAddPrimitive;
    t.shadowVolumeRender = host.shadowVolumeRender ? host.shadowVolumeRender : d.shadowVolumeRender;
    t.shadowBlobRender = host.shadowBlobRender ? host.shadowBlobRender : d.shadowBlobRender;
    t.shadowBlobTouchVertex = host.shadowBlobTouchVertex ? host.shadowBlobTouchVertex : d.shadowBlobTouchVertex;
    t.shadowSkeletalShadowsIsVolumetric = host.shadowSkeletalShadowsIsVolumetric ? host.shadowSkeletalShadowsIsVolumetric : d.shadowSkeletalShadowsIsVolumetric;
    t.shadowVolumeCreateAnimating = host.shadowVolumeCreateAnimating ? host.shadowVolumeCreateAnimating : d.shadowVolumeCreateAnimating;
    t.shadowVolumeAddSystemPrimitive = host.shadowVolumeAddSystemPrimitive ? host.shadowVolumeAddSystemPrimitive : d.shadowVolumeAddSystemPrimitive;
    t.shadowVolumeRenderAppearance = host.shadowVolumeRenderAppearance ? host.shadowVolumeRenderAppearance : d.shadowVolumeRenderAppearance;
}

void ClientObjectHost::reset()
{
    table() = defaults();
    s_reported.clear();
}

// =============================================================================================================================
// ClientObjectDpvs
// =============================================================================================================================

// The model / object factories are RenderWorld's (src/client/graphics/renderWorld); these wrappers only add the NULL results
// for a process without an initialised DPVS library (or, for the shared model, without an installed RenderWorld).

bool ClientObjectDpvs::isAvailable() { return DpvsBridge::isInitialized(); }

// a reference to the shared model, the unit sphere RenderWorld::install creates
DPVS::Model *ClientObjectDpvs::getEmptyModel()
{
    if (!isAvailable() || !RenderWorld::isInstalled())
        return nullptr;
    return RenderWorld::getInfiniteModel();
}

DPVS::Model *ClientObjectDpvs::createBoxModel(const AxialBox &box)
{
    return isAvailable() ? RenderWorld::createObbModel(box) : nullptr;
}

DPVS::Model *ClientObjectDpvs::createSphereModel(const Sphere &sphere)
{
    return isAvailable() ? RenderWorld::createSphereModel(sphere) : nullptr;
}

DPVS::Model *ClientObjectDpvs::createMeshModel(const IndexedTriangleList &mesh, bool backfaceCulling)
{
    return isAvailable() ? RenderWorld::createMeshModel(mesh, backfaceCulling) : nullptr;
}

DPVS::Object *ClientObjectDpvs::createObject(void *userPointer, DPVS::Model *model)
{
    if (!isAvailable() || !model)
        return nullptr;
    return RenderWorld::createObject(userPointer, model);
}

DPVS::Object *ClientObjectDpvs::createObject(void *userPointer, const AxialBox &box)
{
    return isAvailable() ? RenderWorld::createObject(userPointer, box) : nullptr;
}

DPVS::Object *ClientObjectDpvs::createGlobalObject(void *userPointer)
{
    return isAvailable() ? RenderWorld::createGlobalObject(userPointer) : nullptr;
}

DPVS::Object *ClientObjectDpvs::createSphereObject(void *userPointer, float radius)
{
    return isAvailable() ? RenderWorld::createObject(userPointer, radius) : nullptr;
}

void ClientObjectDpvs::release(DPVS::Model *model)
{
    if (model && isAvailable())
        model->release();
}

void ClientObjectDpvs::release(DPVS::Object *object)
{
    if (object && isAvailable())
        object->release();
}

void ClientObjectDpvs::addReference(DPVS::Model *model)
{
    if (model && isAvailable())
        model->addReference();
}

void ClientObjectDpvs::setTestModel(DPVS::Object *object, DPVS::Model *model)
{
    if (object && isAvailable())
        object->setTestModel(model);
}

void ClientObjectDpvs::setWriteModel(DPVS::Object *object, DPVS::Model *model)
{
    if (object && isAvailable())
        object->setWriteModel(model);
}

void ClientObjectDpvs::setProperty(DPVS::Object *object, int property, bool value)
{
    if (object && isAvailable())
        object->set(static_cast<DPVS::Object::Property>(property), value);
}

void ClientObjectDpvs::setVisibilityParent(DPVS::Object *object, DPVS::Object *parent)
{
    if (object && isAvailable())
        object->setVisibilityParent(parent);
}

void ClientObjectDpvs::shutdown()
{
    // the shared model belongs to RenderWorld (released by RenderWorld::remove); nothing is cached here
}

// =============================================================================================================================
// ClientObjectConfig
// =============================================================================================================================

namespace
{
    bool  s_forceLowDetailLevels = false;
    bool  s_forceHighDetailLevels = false;
    float s_detailLevelBias = 1.0f;
    float s_detailLevelStretch = 10.0f;
    float s_detailOverlapFraction = 0.1f;
    float s_detailOverlapCap = 25.0f;
    bool  s_preloadDetailLevels = false;
    bool  s_detailAppearancesWithoutSprites = false;
    float s_interiorShadowAlpha = 0.1f;
    std::string s_screenShader;                         // a string: is ConfigFile::getKeyString, default NULL
    bool  s_hasScreenShader = false;
    bool  s_disableMeshTestShapes = false;
}

const char *ClientObjectConfig::getSection() { return "ClientObject"; }

void ClientObjectConfig::install(const ConfigFile &config)
{
    const char *const section = getSection();
    s_forceLowDetailLevels = config.getKeyBool(section, "forceLowDetailLevels", 0, false);
    s_forceHighDetailLevels = config.getKeyBool(section, "forceHighDetailLevels", 0, false);
    s_detailLevelBias = config.getKeyFloat(section, "detailLevelBias", 0, 1.0f);
    s_detailLevelStretch = config.getKeyFloat(section, "detailLevelStretch", 0, 10.0f);
    s_detailOverlapFraction = config.getKeyFloat(section, "detailOverlapFraction", 0, 0.1f);
    s_detailOverlapCap = config.getKeyFloat(section, "detailOverlapCap", 0, 25.0f);
    s_preloadDetailLevels = config.getKeyBool(section, "preloadDetailLevels", 0, false);
    s_detailAppearancesWithoutSprites = config.getKeyBool(section, "detailAppearancesWithoutSprites", 0, false);
    s_interiorShadowAlpha = config.getKeyFloat(section, "interiorShadowAlpha", 0, 0.1f);
    // reads the key as a STRING (returns the value text), default NULL
    s_hasScreenShader = config.getKeyCount(section, "screenShader") > 0;
    s_screenShader = s_hasScreenShader ? config.getKeyString(section, "screenShader", 0, "") : std::string();
    s_disableMeshTestShapes = config.getKeyBool(section, "disableMeshTestShapes", 0, false);
}

bool ClientObjectConfig::getForceLowDetailLevels() { return s_forceLowDetailLevels; }
bool ClientObjectConfig::getForceHighDetailLevels() { return s_forceHighDetailLevels; }
float ClientObjectConfig::getDetailLevelBias() { return s_detailLevelBias; }
float ClientObjectConfig::getDetailLevelStretch() { return s_detailLevelStretch; }
float ClientObjectConfig::getDetailOverlapFraction() { return s_detailOverlapFraction; }
float ClientObjectConfig::getDetailOverlapCap() { return s_detailOverlapCap; }
bool ClientObjectConfig::getPreloadDetailLevels() { return s_preloadDetailLevels; }
bool ClientObjectConfig::getDetailAppearancesWithoutSprites() { return s_detailAppearancesWithoutSprites; }
float ClientObjectConfig::getInteriorShadowAlpha() { return s_interiorShadowAlpha; }
const char *ClientObjectConfig::getScreenShader() { return s_hasScreenShader ? s_screenShader.c_str() : nullptr; }
bool ClientObjectConfig::getDisableMeshTestShapes() { return s_disableMeshTestShapes; }
