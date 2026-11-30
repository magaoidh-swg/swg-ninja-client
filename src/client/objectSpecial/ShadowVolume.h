// ShadowVolume.h -- stencil shadow volumes of the meshes (and skeletal creatures): the silhouette edges of a mesh seen from the light are extruded to a point far away and drawn into
// the stencil buffer with one-sided (increment / decrement passes) or two-sided stencil; a screen sized alpha quad then darkens the stenciled pixels.
//
// Improvement (new code, no original counterpart): with [ClientImprovements] cachedShadowVolumes
// (default on; enabled=0 turns every improvement off) extrudeShadowVolume keeps per primitive what it computed -- the face tests, the margins of the face tests and the
// extruded silhouette triangles -- and redoes only what the new light direction can change: the same direction tests no face; a direction that moved a little tests
// only the faces whose test is close to the light's terminator (a proven error bound decides which; the others keep their side); when no face changed sides the cap
// lists stay as they are and the recorded silhouette triangles go into the edge buffer with the new far point.  The results -- face tests, cap lists, edge buffers --
// are bit identical to the original's for every call.  An animating volume whose skinned positions did not change since its last addPrimitive keeps its face normals.
// With the key off every function runs the original code.
#ifndef SWG_CLIENT_OBJECTSPECIAL_SHADOWVOLUME_H
#define SWG_CLIENT_OBJECTSPECIAL_SHADOWVOLUME_H

#include "Colors.h"
#include "Transform.h"
#include "Vector.h"
#include "clientGraphics/IndexBuffers.h"
#include "clientGraphics/ShaderPrimitive.h"
#include "clientGraphics/VertexBufferIterator.h"

#include <vector>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Appearance;
class Camera;
class ConfigFile;
class Object;
class Shader;
class StaticIndexBuffer;
class StaticVertexBuffer;
class SystemIndexBuffer;
class SystemVertexBuffer;

class ShadowVolume
{
public:
    enum PrimitiveType
    {
        PT_static,
        PT_animating
    };

    enum ShaderType
    {
        ST_fixedFunction,
        ST_vertexShader
    };

    enum CapMode
    {
        CM_front,
        CM_back
    };

    // 0x14 bytes
    struct Edge
    {
        int v0;
        int v1;
        int numberOfFaces;
        int face[2];
    };

    struct Metrics
    {
        int minimumShadowVolumeVertices;
        int maximumShadowVolumeVertices;
        int minimumShadowVolumeIndices;
        int maximumShadowVolumeIndices;
    };

    // 0x40 bytes: the compact (shared vertices) copy of one mesh primitive with its face normals, edge list and the index lists the caps are drawn from
    struct ShadowPrimitive
    {
        Vector             *compactVertexArray;                // +0x00
        int                 compactVertexCount;                // +0x04
        Index              *compactIndexArray;                 // +0x08
        Index              *compactIndexArrayToIndexArrayMap;  // +0x0c
        int                 compactIndexCount;                 // +0x10
        Vector             *compactFaceNormalArray;            // +0x14
        bool               *compactFaceDotTestArray;           // +0x18
        int                 compactFaceCount;                  // +0x1c
        Edge               *compactEdgeArray;                  // +0x20
        int                 compactEdgeCount;                  // +0x24
        bool                computedEdgeConnectivity;          // +0x28
        SystemVertexBuffer *shadowVertexBuffer;                // +0x2c
        SystemIndexBuffer  *shadowFrontIndexBuffer;            // +0x30
        int                 shadowFrontIndexCount;             // +0x34
        SystemIndexBuffer  *shadowBackIndexBuffer;             // +0x38
        int                 shadowBackIndexCount;              // +0x3c

        ShadowPrimitive();
        bool isEmpty() const { return compactIndexCount == 0; }
    };

    typedef std::vector<ShadowPrimitive *> ShadowPrimitiveList;

    // ---- the primitives that draw the extruded edges and the caps (RTTI "ShadowVolume::LocalShaderPrimitiveRender*") ---------------------------------------------------
    class LocalShaderPrimitiveRenderEdgesOneSided : public ShaderPrimitive      // size 0x10
    {
    public:
        LocalShaderPrimitiveRenderEdgesOneSided(const Shader &shader, const ShadowVolume &shadowVolume, int cullMode);
        virtual ~LocalShaderPrimitiveRenderEdgesOneSided();
        virtual const StaticShader &prepareToView() const;
        virtual const Vector getPosition_w() const;
        virtual float getDepthSquaredSortKey() const;
        virtual int getVertexBufferSortKey() const;
        virtual void prepareToDraw() const;
        virtual void draw() const;
    private:
        const Shader       &m_shader;        // +4
        const ShadowVolume &m_shadowVolume;  // +8
        int                 m_cullMode;      // +0xc
    };

    class LocalShaderPrimitiveRenderCapsOneSided : public ShaderPrimitive       // size 0x14
    {
    public:
        LocalShaderPrimitiveRenderCapsOneSided(const Shader &shader, const ShadowVolume &shadowVolume, int cullMode, CapMode capMode);
        virtual ~LocalShaderPrimitiveRenderCapsOneSided();
        virtual const StaticShader &prepareToView() const;
        virtual const Vector getPosition_w() const;
        virtual float getDepthSquaredSortKey() const;
        virtual int getVertexBufferSortKey() const;
        virtual void prepareToDraw() const;
        virtual void draw() const;
    private:
        const Shader       &m_shader;        // +4
        const ShadowVolume &m_shadowVolume;  // +8
        int                 m_cullMode;      // +0xc
        CapMode             m_capMode;       // +0x10
    };

    class LocalShaderPrimitiveRenderEdgesTwoSided : public ShaderPrimitive      // size 0xc
    {
    public:
        LocalShaderPrimitiveRenderEdgesTwoSided(const Shader &shader, const ShadowVolume &shadowVolume);
        virtual ~LocalShaderPrimitiveRenderEdgesTwoSided();
        virtual const StaticShader &prepareToView() const;
        virtual const Vector getPosition_w() const;
        virtual float getDepthSquaredSortKey() const;
        virtual int getVertexBufferSortKey() const;
        virtual void prepareToDraw() const;
        virtual void draw() const;
    private:
        const Shader       &m_shader;        // +4
        const ShadowVolume &m_shadowVolume;  // +8
    };

    class LocalShaderPrimitiveRenderCapsTwoSided : public ShaderPrimitive       // size 0x10
    {
    public:
        LocalShaderPrimitiveRenderCapsTwoSided(const Shader &shader, const ShadowVolume &shadowVolume, CapMode capMode);
        virtual ~LocalShaderPrimitiveRenderCapsTwoSided();
        virtual const StaticShader &prepareToView() const;
        virtual const Vector getPosition_w() const;
        virtual float getDepthSquaredSortKey() const;
        virtual int getVertexBufferSortKey() const;
        virtual void prepareToDraw() const;
        virtual void draw() const;
    private:
        const Shader       &m_shader;        // +4
        const ShadowVolume &m_shadowVolume;  // +8
        CapMode             m_capMode;       // +0xc
    };

public:
    ShadowVolume(ShaderType shaderType, PrimitiveType primitiveType, const char *debugName);
    ~ShadowVolume();

    // for static primitives this is done once per primitive; animating primitives call it every time the primitive changes
    void addPrimitive(const StaticVertexBuffer *vertexBuffer, const StaticIndexBuffer *indexBuffer);
    void addPrimitive(const SystemVertexBuffer *vertexBuffer, const StaticIndexBuffer *indexBuffer);
    void addPrimitive(const VertexBufferReadIterator &vertexBufferReadIterator, int numberOfVertices, const Index *indexArray, int numberOfIndices);
    void render(const Object *object, const Appearance *appearance) const;
    int getMemorySize() const;

    // face orientation tests, the cap index lists and the extruded silhouette quads (triangles) for a light direction in object space
    void extrudeShadowVolume(const Vector &directionToLight_o) const;
    void renderShadowVolumeCaps(CapMode capMode) const;
    static void renderShadowVolumeEdges();

    PrimitiveType getPrimitiveType() const { return m_primitiveType; }
    ShaderType getShaderType() const { return m_shaderType; }
    const char *getDebugName() const { return m_debugName; }
    const ShadowPrimitiveList &getShadowPrimitiveList() const { return *m_shadowPrimitiveList; }
    const Metrics &getMetrics() const { return m_metrics; }

public:
    static void install();
    static void remove();
    static bool isInstalled();

    static bool getEnabled();
    static void setEnabled(bool enabled);
    static void setShowExtrudedEdges(bool showExtrudedEdges);
    static bool getShowExtrudedEdges();
    static void setShowNonManifoldEdges(bool showNonManifoldEdges);
    static bool getShowNonManifoldEdges();
    static void setDirectionToLight(const Vector &directionToLight, bool viewer = false);
    static const Vector &getDirectionToLight();
    static void setShadowColor(const VectorArgb &shadowColor);
    static void renderShadowAlpha(const Camera *camera);
    static void setAllowShadowSubmissions(bool allowShadowSubmissions);
    static void clearProxyLocalShaderPrimitiveList();

    // test support (no original counterpart): cumulative since the process start
    struct DrawStatistics
    {
        int volumesSubmitted;        // ShadowVolume::render calls that put the volume's primitives into the sorter
        int animatingSubmitted;      // ... of animating (skeletal) volumes
        int screenAlphaDrawn;        // renderShadowAlpha passes that drew the screen quad
    };
    static const DrawStatistics &getDrawStatistics();

    static bool getRenderShadowsThisFrame();
    static bool getViewer();
    static bool getPermanentlyDisabled();
    static int getNumberOfProxyLocalShaderPrimitives();
    static int getNumberOfShadowEdgePrimitives();
    static int getMaximumVertexBufferSize();
    static int getShadowEdgeVertexCount(int index);
    static int getShadowEdgeIndexCount(int index);
    static const SystemVertexBuffer *getShadowEdgeVertexBuffer(int index);
    static const SystemIndexBuffer *getShadowEdgeIndexBuffer(int index);
    static void addEdge(Edge *edgeList, int &numberOfEdges, int v0, int v1, int face);
    static Index findOrAdd(Vector *vertexList, int &numberOfVertices, const Vector &vector);
    // test support: the state of install() without the shaders / options / debug flags: the given shaders are used as they are (not released by remove)
    static void installForTesting(const Shader *increment, const Shader *decrement, const Shader *twoSided, const Shader *screenAlpha, bool twoSidedStencil, int maximumVertexBufferSize);
    static void resetForTesting();

    // ---- improvement (no original counterpart): cached shadow volumes -------------------------------------------------------------------------------------
    // [ClientImprovements] enabled && cachedShadowVolumes (both default on; no ConfigFile: on).  install() reads the process-wide ConfigFile
    // (OptionManager::getConfigFile, the one ClientMain loads); off, every function runs the original code.
    static void configureCache(const ConfigFile *config);
    static void setCacheEnabledForTesting(bool enabled);
    static bool isCacheEnabled();
    // tests: the original code for this call, whatever the cache's state (the reference the cached results are compared with; it leaves the caches alone)
    void extrudeShadowVolumeUncachedForTesting(const Vector &directionToLight_o) const;
    // the cache's bookkeeping since the process start (tests and the statistics): extrusions of a primitive by kind, face tests computed
    struct CacheStatistics
    {
        unsigned primitives;             // primitive extrusions with the cache on
        unsigned sameDirection;          //   the direction of the previous call: no face tested
        unsigned nearFaces;              //   only the faces near the terminator tested
        unsigned allFaces;               //   every face tested (first use, new geometry, the light moved beyond the near limit)
        unsigned edgesRebuilt;           //   some face changed sides: cap lists and silhouette triangles made again
        unsigned uncached;               //   primitives whose silhouette could overflow an edge buffer: the original code
        unsigned faceTests;              // dot products computed
        unsigned animatingKept;          // animating addPrimitive calls with unchanged positions (face normals kept)
    };
    static CacheStatistics getCacheStatistics();
    static int getNumberOfCachedVolumes();

private:
    bool extrudeShadowVolumeCached(const Vector &directionToLight_o) const;   // improvement: false (nothing done) when a primitive needs the original code
    void extrudeShadowVolumeUncached(const Vector &directionToLight_o) const;
    ShadowVolume(const ShadowVolume &);
    ShadowVolume &operator=(const ShadowVolume &);

    ShaderType     m_shaderType;                                                    // +0
    PrimitiveType  m_primitiveType;                                                 // +4
    const char    *m_debugName;                                                     // +8
    LocalShaderPrimitiveRenderEdgesOneSided *m_edgesOneSidedCullClockwise;          // +0xc
    LocalShaderPrimitiveRenderEdgesOneSided *m_edgesOneSidedCullCounterClockwise;   // +0x10
    LocalShaderPrimitiveRenderCapsOneSided  *m_frontCapsOneSidedCullClockwise;      // +0x14
    LocalShaderPrimitiveRenderCapsOneSided  *m_frontCapsOneSidedCullCounterClockwise;   // +0x18
    LocalShaderPrimitiveRenderCapsOneSided  *m_backCapsOneSidedCullClockwise;       // +0x1c
    LocalShaderPrimitiveRenderCapsOneSided  *m_backCapsOneSidedCullCounterClockwise;    // +0x20
    LocalShaderPrimitiveRenderEdgesTwoSided *m_edgesTwoSided;                       // +0x24
    LocalShaderPrimitiveRenderCapsTwoSided  *m_frontCapsTwoSided;                   // +0x28
    LocalShaderPrimitiveRenderCapsTwoSided  *m_backCapsTwoSided;                    // +0x2c
    mutable ShadowPrimitiveList *m_shadowPrimitiveList;                             // +0x30
    mutable Metrics m_metrics;                                                      // +0x34
};

// RTTI "ProxyLocalShaderPrimitive" (base ShaderPrimitive), vtable: 0 deleting dtor  3 prepareToView  4 getPosition_w (zero)
// 5 getDepthSquaredSortKey (0)  6 getVertexBufferSortKey (0)  7 prepareToDraw  8 draw (empty).  It is sorted ahead of the edge / cap
// primitives of the volume and, when drawn, sets the transform and (extrude mode) extrudes the volume for the light direction.  Pool "ProxyLocalShaderPrimitive::ms_memoryBlockManager"
// (not shared, 0x1c byte elements, 0x100 per block, 1 minimum block).
class ProxyLocalShaderPrimitive : public ShaderPrimitive
{
public:
    enum Mode
    {
        M_extrude,
        M_prepareFarCap
    };

    static void install();
    static void remove();
    static void *operator new(size_t size);
    static void *operator new(size_t size, void *place);
    static void operator delete(void *pointer);
    static void operator delete(void *pointer, void *place);

    ProxyLocalShaderPrimitive(const Shader &shader, const ShadowVolume &shadowVolume, const Object &object, const Appearance &appearance, bool isInWorldCell, Mode mode);
    virtual ~ProxyLocalShaderPrimitive();

    virtual const StaticShader &prepareToView() const;
    virtual const Vector getPosition_w() const;
    virtual float getDepthSquaredSortKey() const;
    virtual int getVertexBufferSortKey() const;
    virtual void prepareToDraw() const;
    virtual void draw() const;

    // the light direction in the space of the object (the argument of extrudeShadowVolume) and the world transform handed to Graphics
    Vector computeExtrudeDirection() const;
    Transform computeFarCapTransform() const;

private:
    ProxyLocalShaderPrimitive();
    ProxyLocalShaderPrimitive(const ProxyLocalShaderPrimitive &);
    ProxyLocalShaderPrimitive &operator=(const ProxyLocalShaderPrimitive &);

    const Shader       &m_shader;          // +4
    const ShadowVolume &m_shadowVolume;    // +8
    const Object       &m_object;          // +0xc
    const Appearance   &m_appearance;      // +0x10
    bool                m_isInWorldCell;   // +0x14
    Mode                m_mode;            // +0x18
};

SWG_ORIGINAL_LAYOUT(sizeof(ShadowVolume) == 0x44, "ShadowVolume is 0x44 bytes (operator new in the MeshAppearanceTemplate caller, constructor)");
SWG_ORIGINAL_LAYOUT(sizeof(ShadowVolume::Edge) == 0x14, "an edge is 0x14 bytes");
SWG_ORIGINAL_LAYOUT(sizeof(ShadowVolume::ShadowPrimitive) == 0x40, "a shadow primitive is 0x40 bytes");
SWG_ORIGINAL_LAYOUT(sizeof(ShadowVolume::LocalShaderPrimitiveRenderEdgesOneSided) == 0x10 && sizeof(ShadowVolume::LocalShaderPrimitiveRenderCapsOneSided) == 0x14 &&
                    sizeof(ShadowVolume::LocalShaderPrimitiveRenderEdgesTwoSided) == 0xc && sizeof(ShadowVolume::LocalShaderPrimitiveRenderCapsTwoSided) == 0x10,
                    "the render primitives are 0x10 / 0x14 / 0xc / 0x10 bytes (operator new sizes)");
SWG_ORIGINAL_LAYOUT(sizeof(ProxyLocalShaderPrimitive) == 0x1c, "ProxyLocalShaderPrimitive is 0x1c bytes (pool)");

#endif
