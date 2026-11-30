// ClientObjectServices.h -- the seams between the clientObject appearance classes (MeshAppearance, DetailAppearance, ComponentAppearance and their
// templates) and the neighbouring subsystems that are NOT part of this package, plus the "ClientObject" configuration the classes read.
//
#ifndef SWG_CLIENT_OBJECT_CLIENTOBJECTSERVICES_H
#define SWG_CLIENT_OBJECT_CLIENTOBJECTSERVICES_H

#include <cstdint>
#include <vector>

class Appearance;
class AxialBox;
class ConfigFile;
class IndexedTriangleList;
class MeshAppearance;
class Object;
class Sphere;
class StaticIndexBuffer;
class StaticVertexBuffer;
class SystemVertexBuffer;
namespace DPVS { class Model; class Object; }

struct ClientObjectHost
{
    // ---- AsynchronousLoader (default "disabled") ---------------------------------------------------------------------------------
    bool (*asynchronousLoaderIsEnabled)();
    void (*asynchronousLoaderDisable)();
    void (*asynchronousLoaderEnable)();
    void (*asynchronousLoaderAdd)(const char *fileName, void (*callback)(void *), void *data);
    void (*asynchronousLoaderRemove)(void (*callback)(void *), void *data);                  // cancels the pending request of that callback / data pair

    // ---- sharedFile -----------------------------------------------------------------------------------------------------------------------------
    // Iff::open(fileName, optional = false): the whole file; false when it does not exist.  Default: ShaderHost::services().loadFile.
    bool (*readFile)(const char *fileName, std::vector<uint8_t> &data);
    // TreeFile::exists.  Default: ShaderHost::services.fileExists.
    bool (*fileExists)(const char *fileName);

    // ---- sharedFoundation / sharedDebug --------------------------------------------------------------------------------------------------------
    int  (*memoryManagerGetLimit)();
    bool (*dataLintIsEnabled)();                                                             // DataLint::isEnabled (the data validation tool mode), default false

    // ---- RenderWorld ----------------------------------------------------------------------------------------------------------------------------
    // if (!object->hasNotification(RenderWorldNotification)) object->addNotification(RenderWorldNotification).  Default: nothing (no RenderWorld).
    void (*renderWorldAddObjectNotification)(Object *object);

    // ---- shadows (out of scope: ShadowManager / ShadowVolume / ShadowBlob) ----------------------------------------------------------------------------
    bool (*shadowRenderShadows)();                                                           // option "ClientObject:renderShadows", default false
    bool (*shadowManagerFlag)();                                                             // initial true; read next to renderShadows
    bool (*shadowMeshShadows)();                                                             // option "meshShadows", default false
    bool (*shadowSkeletalShadowsIsZero)();
    bool (*shadowSkeletalShadowsIsOne)();
    bool (*shadowVolumetricUsable)();
    // ShadowVolume (0x44 bytes) owned by the MeshAppearanceTemplate; the pointer is opaque here
    void *(*shadowVolumeCreate)(bool usesVertexShader, const char *name);
    void  (*shadowVolumeDestroy)(void *shadowVolume);                                        // operator delete
    void  (*shadowVolumeAddPrimitive)(void *shadowVolume, const StaticVertexBuffer *vertexBuffer, const StaticIndexBuffer *indexBuffer);
    void  (*shadowVolumeRender)(void *shadowVolume, Object *owner, const MeshAppearance *appearance);
    // MeshAppearance shadow blob rendering (the blob manager lists ...)
    void  (*shadowBlobRender)(MeshAppearance *appearance);
    // called by MeshAppearanceTemplate::renderShadowBlob for every vertex of a triangle inside the blob: appends the vertex (x, y, z)
    // with the blob texture coordinates (u, v) -- two floats -- to the blob manager's vertex list (20 byte entries)
    void  (*shadowBlobTouchVertex)(const float *vertex, float u, float v);
    // the skeletal (animating) shadow volume of SoftwareBlendSkeletalShaderPrimitive::prepareToDraw
    bool  (*shadowSkeletalShadowsIsVolumetric)();
    void *(*shadowVolumeCreateAnimating)(bool usesVertexShader, const char *name);           // creates a shadow volume with the primitive type 1 (animating)
    void  (*shadowVolumeAddSystemPrimitive)(void *shadowVolume, const SystemVertexBuffer *vertexBuffer, const StaticIndexBuffer *indexBuffer);
    void  (*shadowVolumeRenderAppearance)(void *shadowVolume, Object *owner, const Appearance *appearance);   // renders the shadow volume for any appearance

    static const ClientObjectHost &get();
    static void set(const ClientObjectHost &host);       // a NULL member restores that member's default
    static void reset();
};

// DPVS (the dpvs.dll bridge, src/client/graphics/dpvs) wrappers the original reaches through RenderWorld; the factories forward to RenderWorld
// (src/client/graphics/renderWorld).  Without a loaded and initialised DPVS library every
// create function returns NULL and every use is guarded (the original always has DPVS; the tests do not).
namespace ClientObjectDpvs
{
    // True when the DPVS library is loaded and initialised (DpvsBridge::isInitialized).
    bool isAvailable();

    DPVS::Model  *getEmptyModel();                                          // RenderWorld::getInfiniteModel: a reference to the unit sphere of RenderWorld::install; NULL without RenderWorld
    DPVS::Model  *createBoxModel(const AxialBox &box);                      // OBBModel; an inverted box becomes +-0.05, a flat axis is widened by 0.05
    DPVS::Model  *createSphereModel(const Sphere &sphere);
    DPVS::Model  *createMeshModel(const IndexedTriangleList &mesh, bool backfaceCulling);
    DPVS::Object *createObject(void *userPointer, DPVS::Model *model);      // DPVS::Object::create + setUserPointer
    DPVS::Object *createObject(void *userPointer, const AxialBox &box);     // box model, created object, model released
    // the two RenderWorld object factories the sky (src/client/environment/sky) and the space visuals (src/client/game/spaceVisuals) appearances
    // use; they had one identical wrapper each (SkyDpvs, SpaceVisualsDpvs)
    DPVS::Object *createGlobalObject(void *userPointer);                    // RenderWorld::createGlobalObject (infinite model, property 7); NULL without DPVS
    DPVS::Object *createSphereObject(void *userPointer, float radius);      // RenderWorld::createObject(userPointer, radius); NULL without DPVS
    void          release(DPVS::Model *model);                              // DPVS::ReferenceCount::release (NULL tolerant)
    void          release(DPVS::Object *object);
    void          addReference(DPVS::Model *model);                         // DPVS::ReferenceCount::addReference (NULL tolerant)
    void          setTestModel(DPVS::Object *object, DPVS::Model *model);   // NULL tolerant
    void          setWriteModel(DPVS::Object *object, DPVS::Model *model);
    void          setProperty(DPVS::Object *object, int property, bool value);
    void          setVisibilityParent(DPVS::Object *object, DPVS::Object *parent);
    void          shutdown();                                               // nothing to drop: the shared model is RenderWorld's (RenderWorld::remove)
}

// The "ClientObject" configuration block.
namespace ClientObjectConfig
{
    void install(const ConfigFile &config);
    bool  getForceLowDetailLevels();
    bool  getForceHighDetailLevels();
    float getDetailLevelBias();
    float getDetailLevelStretch();
    float getDetailOverlapFraction();
    float getDetailOverlapCap();
    bool  getPreloadDetailLevels();
    bool  getDetailAppearancesWithoutSprites();
    float getInteriorShadowAlpha();
    const char *getScreenShader();
    bool  getDisableMeshTestShapes();

    const char *getSection();                                               // "ClientObject"
}

#endif
