// ShadowVolume.cpp -- see ShadowVolume.h (clientObject/ShadowVolume.cpp).
//
// Behaviour notes taken from the machine code:
//  * the face normals are NOT normalised (only their sign against the light direction is used);
//  * the volume is extruded to ONE point (-lightDirection * 256) for every silhouette edge, so the back caps are never needed (their slots stay null);
//  * when the pool of edge buffers overflows (more silhouette edges than the vertex buffer holds), the original copies the next pool entry over the current one (4 words) and goes
//    on with the triangle counter that was not reset -- the reconstruction keeps that sequence (the original also keeps a pointer into the pool vector across the push_back that
//    can reallocate it; the reconstruction addresses the entry by index instead).
#include "ShadowVolume.h"

#include "Appearance.h"
#include "ClientObjectServices.h"
#include "CrashReportInformation.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "ObjectExternals.h"
#include "Object.h"
#include "ContainedByProperty.h"
#include "CellProperty.h"
#include "Report.h"
#include "ShaderTemplateList.h"
#include "ShadowManager.h"
#include "SpecialPool.h"
#include "SpecialSupport.h"
#include "Shader.h"
#include "Sphere.h"
#include "Transform.h"
#include "X87Precision.h"
#include "clientGraphics/Camera.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/Graphics.h"
#include "GraphicsApi.h"
#include "clientGraphics/IndexBuffers.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "clientGraphics/StaticVertexBuffer.h"
#include "clientGraphics/SystemVertexBuffer.h"
#include "clientGraphics/VertexBufferFormat.h"
#include "clientGraphics/VertexBufferDescriptor.h"
#include "clientGraphics/BatchShadowStatistics.h"
#include "ClientImprovements.h"                     // [ClientImprovements] cachedShadowVolumes
#include "ConfigFile.h"
#include "Log.h"
#include "OptionManager.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <unordered_map>

namespace
{
    // one entry of the edge buffer pool: vector of 0x10 byte records {vertex buffer, vertex count, index buffer, index count}
    struct EdgeBuffer
    {
        SystemVertexBuffer *vertexBuffer;
        int                 vertexCount;
        SystemIndexBuffer  *indexBuffer;
        int                 indexCount;
    };

    std::vector<ProxyLocalShaderPrimitive *> s_proxyList;
    bool                     s_proxyListExists;
    const Shader            *s_shaderScreenAlpha;
    const Shader            *s_shaderTwoSided;
    const Shader            *s_shaderDecrement;
    const Shader            *s_shaderIncrement;
    bool                     s_twoSided;
    VectorArgb               s_shadowColor(0.0f, 0.0f, 0.0f, 0.0f);
    Vector                   s_directionToLight(0.0f, 0.0f, 0.0f);
    bool                     s_showNonManifoldEdges;
    bool                     s_showExtrudedEdges;
    bool                     s_enabled;
    bool                     s_report;
    Vector                   s_defaultInteriorDirection(0.05f, 0.95f, 0.05f);   // function local static: 0x3d4ccccd, 0x3f733333, 0x3d4ccccd
    int                      s_numberOfEdgeBuffersUsed;
    std::vector<EdgeBuffer>  s_edgeBuffers;
    char                     s_crashText[0x207];
    VectorArgb               s_interiorShadowColor(0.0f, 0.0f, 0.0f, 0.0f);
    bool                     s_viewer;
    bool                     s_permanentlyDisabled;
    bool                     s_allowShadowSubmissions;
    int                      s_maximumVertexBufferSize;
    bool                     s_shadowColorVisible;
    bool                     s_installed;
    SpecialPool              s_proxyPool;
    ShadowVolume::DrawStatistics s_drawStatistics = { 0, 0, 0 };

    const float cms_extrudeDistance = 256.0f;

    VertexBufferFormat positionOnlyFormat()
    {
        VertexBufferFormat format;
        format.setFlags(1);
        return format;
    }

    EdgeBuffer createEdgeBuffer()
    {
        EdgeBuffer entry;
        entry.vertexBuffer = new SystemVertexBuffer(positionOnlyFormat(), s_maximumVertexBufferSize);
        entry.vertexCount = 0;
        entry.indexBuffer = new SystemIndexBuffer((s_maximumVertexBufferSize + ((s_maximumVertexBufferSize >> 31) & 3)) / 4 * 6);
        entry.indexCount = 0;
        return entry;
    }

    // frees the pool.  After an overflow of the edge buffers (see extrudeShadowVolume) two records share the buffers of one: the original frees every record and releases
    // them twice; the reconstruction frees every buffer once.
    void destroyEdgeBuffers()
    {
        std::set<SystemVertexBuffer *> vertexBuffers;
        std::set<SystemIndexBuffer *> indexBuffers;
        for (size_t i = 0; i < s_edgeBuffers.size(); ++i)
        {
            vertexBuffers.insert(s_edgeBuffers[i].vertexBuffer);
            indexBuffers.insert(s_edgeBuffers[i].indexBuffer);
        }
        for (std::set<SystemVertexBuffer *>::iterator i = vertexBuffers.begin(); i != vertexBuffers.end(); ++i)
            delete *i;
        for (std::set<SystemIndexBuffer *>::iterator i = indexBuffers.begin(); i != indexBuffers.end(); ++i)
            delete *i;
        s_edgeBuffers.clear();
    }

    void destroyShadowPrimitive(ShadowVolume::ShadowPrimitive *primitive)
    {
        delete[] reinterpret_cast<unsigned char *>(primitive->compactVertexArray);
        primitive->compactVertexArray = nullptr;
        primitive->compactVertexCount = 0;
        delete[] reinterpret_cast<unsigned char *>(primitive->compactIndexArray);
        primitive->compactIndexArray = nullptr;
        delete[] reinterpret_cast<unsigned char *>(primitive->compactIndexArrayToIndexArrayMap);
        primitive->compactIndexArrayToIndexArrayMap = nullptr;
        primitive->compactIndexCount = 0;
        delete[] reinterpret_cast<unsigned char *>(primitive->compactFaceNormalArray);
        primitive->compactFaceNormalArray = nullptr;
        delete[] reinterpret_cast<unsigned char *>(primitive->compactFaceDotTestArray);
        primitive->compactFaceDotTestArray = nullptr;
        primitive->compactFaceCount = 0;
        delete[] reinterpret_cast<unsigned char *>(primitive->compactEdgeArray);
        primitive->compactEdgeArray = nullptr;
        primitive->compactEdgeCount = 0;
        delete primitive->shadowVertexBuffer;
        primitive->shadowVertexBuffer = nullptr;
        delete primitive->shadowFrontIndexBuffer;
        primitive->shadowFrontIndexBuffer = nullptr;
        delete primitive->shadowBackIndexBuffer;
        primitive->shadowBackIndexBuffer = nullptr;
    }

    // copies the first `count` vertices of a system vertex buffer into a fresh dynamic vertex buffer and makes it current
    void setVertexBufferFromSystem(const SystemVertexBuffer *systemVertexBuffer, int count)
    {
        DynamicVertexBuffer dynamicVertexBuffer(systemVertexBuffer->getFormat());
        dynamicVertexBuffer.lock(count);
        const int size = systemVertexBuffer->getVertexDescriptor().vertexSize * count;
        const VertexBufferReadIterator source = systemVertexBuffer->beginReadOnly();
        VertexBufferWriteIterator destination = dynamicVertexBuffer.begin();
        std::memcpy(destination.rawData(), source.rawData(), static_cast<size_t>(size));
        dynamicVertexBuffer.unlock();
        Graphics::setVertexBuffer(dynamicVertexBuffer);
    }

    // the same for an index array
    void setIndexBufferFromSystem(const SystemIndexBuffer *systemIndexBuffer, int count)
    {
        DynamicIndexBuffer dynamicIndexBuffer;
        dynamicIndexBuffer.lock(count);
        dynamicIndexBuffer.copyIndices(0, systemIndexBuffer->beginReadOnly(), 0, count);
        dynamicIndexBuffer.unlock();
        Graphics::setIndexBuffer(dynamicIndexBuffer);
    }

    // ---- improvement (new code, no counterpart in the original): cached shadow volumes -----------------------------------------------------------------------
    //
    // The face test is t(d) = 0 <= rd(rd(rd(nz*dz) + rd(ny*dy)) + rd(nx*dx)) with the x87 rounding of the precision control.  Each of its five operations
    // rounds with a relative error of at most u = 2^-24 (the retail 24 bit precision; 2^-53 at 53 bit) plus, for results below the normal float range, an absolute
    // error of at most 2^-150, so the computed value c(d) is within gamma * S(d) + eps of the exact n.d, where S(d) = |nx dx| + |ny dy| + |nz dz| <= N * max|d|,
    // N = |nx| + |ny| + |nz|, gamma = 3u / (1 - 3u) < 2e-7 and eps <= 5 * 2^-150.  For a new direction d', |n.d' - n.d| <= N * max|d' - d|.  So when
    //     |c(d)| > N * (max|d' - d| + gamma * (max|d| + max|d'|)) + 2 eps
    // c(d') has the sign of c(d) and the face keeps its side.  The cache stores per face the margin |c(d)| / N (rounded down) for a reference direction d, and per call
    // tests only the faces whose margin is not above T = max|d' - d| + gamma * (max|d| + max|d'|) + 2 eps / N (N >= 1e-30, else the face is always tested): exactly the
    // original expression, so every face test equals the original's.  The faces that can come into question while T stays below cs_nearLimit are listed once; beyond it
    // every face is tested again and the reference moves to the new direction.
    bool s_cacheConfigured = false;                  // [ClientImprovements] enabled && cachedShadowVolumes
    bool s_cacheActive = false;                      // the state the caches were made in (the A/B measurement switches it; a switch forgets every cache)
    const double cs_gamma = 2.0e-7;
    const double cs_tiny = 1.0e-14;                  // >= 2 eps / 1e-30 (eps <= 5 * 2^-150 = 3.5e-45)
    const double cs_minimumNormalSum = 1.0e-30;
    const double cs_nearLimit = 1.0 / 64.0;          // about 0.9 degrees of light movement before every face is tested again
    const double cs_marginRoundDown = 1.0 - 1.0e-6;  // covers the rounding of |c| * (1 / N) and of the stored float

    struct PrimitiveCache
    {
        bool                 valid = false;          // the face data below belong to the primitive's current face normals
        Vector               lastDirection;          // the direction of the previous extrusion (its face tests are in compactFaceDotTestArray)
        Vector               referenceDirection;     // the direction the margins were computed for
        double               referenceMaximum = 0.0; // max |component| of it
        std::vector<float>   inverseNormalSum;       // per face 1 / N, 0 when N is below cs_minimumNormalSum or not finite (always tested)
        std::vector<float>   margin;                 // per face |c(reference)| / N rounded down, -1 = always tested
        std::vector<uint8_t> referenceLit;           // per face the test at the reference direction
        std::vector<int>     nearFaces;              // the faces whose margin is not above cs_nearLimit
        bool                 edgesValid = false;     // edgeVertices / edgeIndices and the cap lists were made from the face tests in compactFaceDotTestArray
        Vector               edgeDirection;          // the direction whose far point edgeVertices hold
        std::vector<Vector>  edgeVertices;           // (v0, v1, far point) per silhouette edge, as written into the edge buffer
        std::vector<Index>   edgeIndices;
    };

    struct VolumeCache
    {
        std::vector<PrimitiveCache> primitives;      // by the index in the volume's primitive list
    };

    std::unordered_map<const ShadowVolume *, VolumeCache> s_volumeCaches;
    ShadowVolume::CacheStatistics s_cacheStatistics = {0, 0, 0, 0, 0, 0, 0, 0};

    bool sameBits(const Vector &a, const Vector &b) { return std::memcmp(&a, &b, sizeof(Vector)) == 0; }

    double maximumComponent(const Vector &v)
    {
        const double x = std::fabs(static_cast<double>(v.x)), y = std::fabs(static_cast<double>(v.y)), z = std::fabs(static_cast<double>(v.z));
        return x > y ? (x > z ? x : z) : (y > z ? y : z);
    }

    // the improvement for this call: the configuration, and the window of the A/B measurement (SWG_W34_03_ALTERNATE); a change forgets every cache
    bool cacheActive()
    {
        bool active = s_cacheConfigured;
        if (active && BatchShadowStatistics::alternatePhase() == 0)
            active = false;
        if (active != s_cacheActive)
        {
            s_volumeCaches.clear();
            s_cacheActive = active;
        }
        return active;
    }

    // the face test (the original expression; also the uncached path's)
    inline bool faceLit(const Vector &n, const Vector &directionToLight_o, const X87::Rounder &rd)
    {
        using SpecialSupport::d;
        const double dot = rd(rd(rd(d(n.z) * directionToLight_o.z) + rd(d(n.y) * directionToLight_o.y)) + rd(d(n.x) * directionToLight_o.x));
        return 0.0 <= dot;
    }

    // stores a face test the way the original does (bool), reports whether the stored byte changed (the array starts uninitialised: compared as bytes)
    inline bool storeFaceTest(ShadowVolume::ShadowPrimitive &primitive, int face, bool lit)
    {
        uint8_t &stored = reinterpret_cast<uint8_t *>(primitive.compactFaceDotTestArray)[face];
        const uint8_t value = lit ? 1u : 0u;
        if (stored == value)
            return false;
        stored = value;
        return true;
    }

    // every face tested at `direction`, which becomes the reference of the margins; true when a stored test changed
    bool testAllFaces(ShadowVolume::ShadowPrimitive &primitive, PrimitiveCache &primitiveCache, const Vector &direction, const X87::Rounder &rd)
    {
        using SpecialSupport::d;
        const int faces = primitive.compactFaceCount;
        if (!primitiveCache.valid)
        {
            primitiveCache.inverseNormalSum.resize(static_cast<size_t>(faces));
            for (int face = 0; face < faces; ++face)
            {
                const Vector &n = primitive.compactFaceNormalArray[face];
                const double sum = std::fabs(d(n.x)) + std::fabs(d(n.y)) + std::fabs(d(n.z));
                primitiveCache.inverseNormalSum[static_cast<size_t>(face)] = (sum >= cs_minimumNormalSum && sum <= 1.0e30) ? static_cast<float>(1.0 / sum) : 0.0f;
            }
            primitiveCache.margin.resize(static_cast<size_t>(faces));
            primitiveCache.referenceLit.resize(static_cast<size_t>(faces));
        }
        primitiveCache.nearFaces.clear();
        bool changed = false;
        for (int face = 0; face < faces; ++face)
        {
            const Vector &n = primitive.compactFaceNormalArray[face];
            const double dot = rd(rd(rd(d(n.z) * direction.z) + rd(d(n.y) * direction.y)) + rd(d(n.x) * direction.x));
            const bool lit = 0.0 <= dot;
            changed |= storeFaceTest(primitive, face, lit);
            primitiveCache.referenceLit[static_cast<size_t>(face)] = lit ? 1u : 0u;
            const float inverse = primitiveCache.inverseNormalSum[static_cast<size_t>(face)];
            float margin = -1.0f;
            if (inverse > 0.0f)
            {
                const double m = std::fabs(dot) * static_cast<double>(inverse) * cs_marginRoundDown;
                if (m < 1.0e30)                                          // a NaN or an overflow stays -1: always tested
                    margin = static_cast<float>(m);
            }
            primitiveCache.margin[static_cast<size_t>(face)] = margin;
            if (!(static_cast<double>(margin) > cs_nearLimit))
                primitiveCache.nearFaces.push_back(face);
        }
        s_cacheStatistics.faceTests += static_cast<unsigned>(faces);
        BatchShadowStatistics::add(BatchShadowStatistics::C_shadowFaceTests, static_cast<unsigned>(faces));
        primitiveCache.referenceDirection = direction;
        primitiveCache.referenceMaximum = maximumComponent(direction);
        primitiveCache.valid = true;
        ++s_cacheStatistics.allFaces;
        BatchShadowStatistics::add(BatchShadowStatistics::C_shadowAllFaces);
        return changed;
    }

    // the face tests of `direction` in compactFaceDotTestArray, testing as few faces as the bound allows; true when a stored test changed
    bool updateFaceTests(ShadowVolume::ShadowPrimitive &primitive, PrimitiveCache &primitiveCache, const Vector &direction, const X87::Rounder &rd)
    {
        if (primitiveCache.valid && sameBits(direction, primitiveCache.lastDirection))
        {
            ++s_cacheStatistics.sameDirection;
            BatchShadowStatistics::add(BatchShadowStatistics::C_shadowSameDirection);
            return false;
        }
        if (!primitiveCache.valid)
            return testAllFaces(primitive, primitiveCache, direction, rd);
        const Vector &r = primitiveCache.referenceDirection;
        const double dx = std::fabs(static_cast<double>(direction.x) - r.x);
        const double dy = std::fabs(static_cast<double>(direction.y) - r.y);
        const double dz = std::fabs(static_cast<double>(direction.z) - r.z);
        const double delta = (dx > dy ? (dx > dz ? dx : dz) : (dy > dz ? dy : dz)) * (1.0 + 1.0e-12);
        const double threshold = delta + cs_gamma * (maximumComponent(direction) + primitiveCache.referenceMaximum) + cs_tiny;
        if (!(threshold <= cs_nearLimit))                               // moved too far (or not finite): every face, a new reference
            return testAllFaces(primitive, primitiveCache, direction, rd);
        bool changed = false;
        unsigned tests = 0;
        for (size_t i = 0; i < primitiveCache.nearFaces.size(); ++i)
        {
            const int face = primitiveCache.nearFaces[i];
            bool lit;
            if (static_cast<double>(primitiveCache.margin[static_cast<size_t>(face)]) > threshold)
                lit = primitiveCache.referenceLit[static_cast<size_t>(face)] != 0;    // proven to be on the reference's side
            else
            {
                lit = faceLit(primitive.compactFaceNormalArray[face], direction, rd);
                ++tests;
            }
            changed |= storeFaceTest(primitive, face, lit);
        }
        s_cacheStatistics.faceTests += tests;
        BatchShadowStatistics::add(BatchShadowStatistics::C_shadowFaceTests, tests);
        ++s_cacheStatistics.nearFaces;
        BatchShadowStatistics::add(BatchShadowStatistics::C_shadowNearFaces);
        return changed;
    }

    // the far point (the volume is extruded to one point)
    Vector farPointOf(const Vector &directionToLight_o, float extrudeDistance)
    {
        const float far3 = directionToLight_o.z * extrudeDistance;
        const float far2 = directionToLight_o.y * extrudeDistance;
        const float far1 = directionToLight_o.x * extrudeDistance;
        return Vector(-far1, -far2, -far3);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// ShadowPrimitive

ShadowVolume::ShadowPrimitive::ShadowPrimitive()
: compactVertexArray(nullptr),
  compactVertexCount(0),
  compactIndexArray(nullptr),
  compactIndexArrayToIndexArrayMap(nullptr),
  compactIndexCount(0),
  compactFaceNormalArray(nullptr),
  compactFaceDotTestArray(nullptr),
  compactFaceCount(0),
  compactEdgeArray(nullptr),
  compactEdgeCount(0),
  computedEdgeConnectivity(false),
  shadowVertexBuffer(nullptr),
  shadowFrontIndexBuffer(nullptr),
  shadowFrontIndexCount(0),
  shadowBackIndexBuffer(nullptr),
  shadowBackIndexCount(0)
{
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the render primitives

ShadowVolume::LocalShaderPrimitiveRenderEdgesOneSided::LocalShaderPrimitiveRenderEdgesOneSided(const Shader &shader, const ShadowVolume &shadowVolume, int cullMode)
: ShaderPrimitive(), m_shader(shader), m_shadowVolume(shadowVolume), m_cullMode(cullMode)
{
}
ShadowVolume::LocalShaderPrimitiveRenderEdgesOneSided::~LocalShaderPrimitiveRenderEdgesOneSided() {}
const StaticShader &ShadowVolume::LocalShaderPrimitiveRenderEdgesOneSided::prepareToView() const { return m_shader.prepareToView(); }
const Vector ShadowVolume::LocalShaderPrimitiveRenderEdgesOneSided::getPosition_w() const { return Vector::zero; }
float ShadowVolume::LocalShaderPrimitiveRenderEdgesOneSided::getDepthSquaredSortKey() const { return 0.0f; }
int ShadowVolume::LocalShaderPrimitiveRenderEdgesOneSided::getVertexBufferSortKey() const { return 0; }
void ShadowVolume::LocalShaderPrimitiveRenderEdgesOneSided::prepareToDraw() const {}
void ShadowVolume::LocalShaderPrimitiveRenderEdgesOneSided::draw() const
{
    Graphics::setCullMode(static_cast<GlCullMode>(m_cullMode));
    ShadowVolume::renderShadowVolumeEdges();
}

ShadowVolume::LocalShaderPrimitiveRenderCapsOneSided::LocalShaderPrimitiveRenderCapsOneSided(const Shader &shader, const ShadowVolume &shadowVolume, int cullMode, CapMode capMode)
: ShaderPrimitive(), m_shader(shader), m_shadowVolume(shadowVolume), m_cullMode(cullMode), m_capMode(capMode)
{
}
ShadowVolume::LocalShaderPrimitiveRenderCapsOneSided::~LocalShaderPrimitiveRenderCapsOneSided() {}
const StaticShader &ShadowVolume::LocalShaderPrimitiveRenderCapsOneSided::prepareToView() const { return m_shader.prepareToView(); }
const Vector ShadowVolume::LocalShaderPrimitiveRenderCapsOneSided::getPosition_w() const { return Vector::zero; }
float ShadowVolume::LocalShaderPrimitiveRenderCapsOneSided::getDepthSquaredSortKey() const { return 0.0f; }
int ShadowVolume::LocalShaderPrimitiveRenderCapsOneSided::getVertexBufferSortKey() const { return 0; }
void ShadowVolume::LocalShaderPrimitiveRenderCapsOneSided::prepareToDraw() const {}
void ShadowVolume::LocalShaderPrimitiveRenderCapsOneSided::draw() const
{
    Graphics::setCullMode(static_cast<GlCullMode>(m_cullMode));
    m_shadowVolume.renderShadowVolumeCaps(m_capMode);
}

ShadowVolume::LocalShaderPrimitiveRenderEdgesTwoSided::LocalShaderPrimitiveRenderEdgesTwoSided(const Shader &shader, const ShadowVolume &shadowVolume)
: ShaderPrimitive(), m_shader(shader), m_shadowVolume(shadowVolume)
{
}
ShadowVolume::LocalShaderPrimitiveRenderEdgesTwoSided::~LocalShaderPrimitiveRenderEdgesTwoSided() {}
const StaticShader &ShadowVolume::LocalShaderPrimitiveRenderEdgesTwoSided::prepareToView() const { return m_shader.prepareToView(); }
const Vector ShadowVolume::LocalShaderPrimitiveRenderEdgesTwoSided::getPosition_w() const { return Vector::zero; }
float ShadowVolume::LocalShaderPrimitiveRenderEdgesTwoSided::getDepthSquaredSortKey() const { return 0.0f; }
int ShadowVolume::LocalShaderPrimitiveRenderEdgesTwoSided::getVertexBufferSortKey() const { return 0; }
void ShadowVolume::LocalShaderPrimitiveRenderEdgesTwoSided::prepareToDraw() const {}
void ShadowVolume::LocalShaderPrimitiveRenderEdgesTwoSided::draw() const
{
    const GlCullMode cullMode = Graphics::getCullMode();
    Graphics::setCullMode(GCM_none);
    ShadowVolume::renderShadowVolumeEdges();
    Graphics::setCullMode(cullMode);
}

ShadowVolume::LocalShaderPrimitiveRenderCapsTwoSided::LocalShaderPrimitiveRenderCapsTwoSided(const Shader &shader, const ShadowVolume &shadowVolume, CapMode capMode)
: ShaderPrimitive(), m_shader(shader), m_shadowVolume(shadowVolume), m_capMode(capMode)
{
}
ShadowVolume::LocalShaderPrimitiveRenderCapsTwoSided::~LocalShaderPrimitiveRenderCapsTwoSided() {}
const StaticShader &ShadowVolume::LocalShaderPrimitiveRenderCapsTwoSided::prepareToView() const { return m_shader.prepareToView(); }
const Vector ShadowVolume::LocalShaderPrimitiveRenderCapsTwoSided::getPosition_w() const { return Vector::zero; }
float ShadowVolume::LocalShaderPrimitiveRenderCapsTwoSided::getDepthSquaredSortKey() const { return 0.0f; }
int ShadowVolume::LocalShaderPrimitiveRenderCapsTwoSided::getVertexBufferSortKey() const { return 0; }
void ShadowVolume::LocalShaderPrimitiveRenderCapsTwoSided::prepareToDraw() const {}
void ShadowVolume::LocalShaderPrimitiveRenderCapsTwoSided::draw() const
{
    const GlCullMode cullMode = Graphics::getCullMode();
    Graphics::setCullMode(GCM_none);
    m_shadowVolume.renderShadowVolumeCaps(m_capMode);
    Graphics::setCullMode(cullMode);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// ProxyLocalShaderPrimitive

void ProxyLocalShaderPrimitive::install() { s_proxyPool.install("ProxyLocalShaderPrimitive::ms_memoryBlockManager", memoryBlockElementSize<ProxyLocalShaderPrimitive>(0x1c), false, 0x100, 1, 0); }
void ProxyLocalShaderPrimitive::remove() { s_proxyPool.remove(); }
void *ProxyLocalShaderPrimitive::operator new(size_t) { return s_proxyPool.allocate("ProxyLocalShaderPrimitive"); }
void *ProxyLocalShaderPrimitive::operator new(size_t, void *place) { return place; }
void ProxyLocalShaderPrimitive::operator delete(void *pointer) { s_proxyPool.free(pointer); }
void ProxyLocalShaderPrimitive::operator delete(void *, void *) {}

ProxyLocalShaderPrimitive::ProxyLocalShaderPrimitive(const Shader &shader, const ShadowVolume &shadowVolume, const Object &object, const Appearance &appearance, bool isInWorldCell, Mode mode)
: ShaderPrimitive(), m_shader(shader), m_shadowVolume(shadowVolume), m_object(object), m_appearance(appearance), m_isInWorldCell(isInWorldCell), m_mode(mode)
{
}

ProxyLocalShaderPrimitive::~ProxyLocalShaderPrimitive() {}
const StaticShader &ProxyLocalShaderPrimitive::prepareToView() const { return m_shader.prepareToView(); }
const Vector ProxyLocalShaderPrimitive::getPosition_w() const { return Vector::zero; }
float ProxyLocalShaderPrimitive::getDepthSquaredSortKey() const { return 0.0f; }
int ProxyLocalShaderPrimitive::getVertexBufferSortKey() const { return 0; }
void ProxyLocalShaderPrimitive::draw() const {}

// the light direction (world space) rotated into the space of the object: x = (dz*m20 + dy*m10) + dx*m00 ...
Vector ProxyLocalShaderPrimitive::computeExtrudeDirection() const
{
    const Vector &light = (!s_viewer && !m_isInWorldCell) ? s_defaultInteriorDirection : ShadowVolume::getDirectionToLight();
    const Transform o2c = m_object.getTransform_o2c();
    const X87::Rounder rd;
    return SpecialSupport::inverseRotate(o2c, light.x, light.y, light.z, rd);
}

// mode 1: the appearance transform moved by -lightDirection * 256
Transform ProxyLocalShaderPrimitive::computeFarCapTransform() const
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    Transform transform = m_appearance.getTransform_w();
    const X87::Rounder rd;
    const Vector &light = ShadowVolume::getDirectionToLight();
    const float x = f(rd(-d(light.x) * cms_extrudeDistance));
    const double y = rd(-d(light.y) * cms_extrudeDistance);
    const float negZ = -light.z;
    const double z = rd(d(negZ) * cms_extrudeDistance);
    transform.matrix[0][3] = f(rd(d(transform.matrix[0][3]) + x));
    transform.matrix[1][3] = f(rd(d(transform.matrix[1][3]) + y));
    transform.matrix[2][3] = f(rd(d(transform.matrix[2][3]) + z));
    return transform;
}

void ProxyLocalShaderPrimitive::prepareToDraw() const
{
    const Vector &scale = (m_shadowVolume.getPrimitiveType() == ShadowVolume::PT_static) ? m_appearance.getScale() : Vector::xyz111;
    if (m_mode == M_extrude)
    {
        Graphics::setObjectToWorldTransformAndScale(m_appearance.getTransform_w(), scale);
        m_shadowVolume.extrudeShadowVolume(computeExtrudeDirection());
    }
    else if (m_mode == M_prepareFarCap)
    {
        Graphics::setObjectToWorldTransformAndScale(computeFarCapTransform(), scale);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// ShadowVolume statics

void ShadowVolume::install()
{
    ProxyLocalShaderPrimitive::install();
    s_installed = true;
    s_permanentlyDisabled = ClientObjectHost::get().memoryManagerGetLimit() < 375;               // MemoryManager::getLimit
    DebugFlags::registerFlag(s_permanentlyDisabled, "ClientObject", "permanentlyDisableShadowVolumes");
    if (s_permanentlyDisabled)
    {
        Report::setFlags(2);
        Report::printf("ShadowVolume: permanently disabled\n");
    }
    DebugFlags::registerFlag(s_report, "ClientObject", "reportShadowVolume", static_cast<DebugFlags::ReportRoutine1>(nullptr), 0);   // report routine (ret)

    s_twoSided = Graphics::supportsTwoSidedStencil();
    if (!s_twoSided)
    {
        s_shaderIncrement = ShaderTemplateList::fetchShader("shader/shadowvolume_onesided_increment.sht");
        s_shaderDecrement = ShaderTemplateList::fetchShader("shader/shadowvolume_onesided_decrement.sht");
    }
    else
    {
        s_shaderTwoSided = ShaderTemplateList::fetchShader("shader/shadowvolume_twosided.sht");
    }
    s_shaderScreenAlpha = ShaderTemplateList::fetchShader("shader/shadowvolume_screenalpha.sht");
    s_proxyList.clear();
    s_proxyListExists = true;

    s_interiorShadowColor = VectorArgb(ClientObjectConfig::getInteriorShadowAlpha(), 0.0f, 0.0f, 0.0f);

    {
        // the largest number of vertices one dynamic vertex buffer of the position-only format can lock, rounded down to a multiple of four
        DynamicVertexBuffer probe(positionOnlyFormat());
        const int lockable = probe.getNumberOfLockableDynamicVertices(true);
        s_maximumVertexBufferSize = lockable - lockable % 4;
    }
    s_edgeBuffers.clear();
    s_edgeBuffers.push_back(createEdgeBuffer());

    s_crashText[0] = 0;
    ObjectExternals::hooks().crashReportAddDynamicText(s_crashText);
    ExitChain::add(&ShadowVolume::remove, "ShadowVolume", 0, false);

    configureCache(OptionManager::getConfigFile());                                                // improvement: the process-wide ConfigFile
}

void ShadowVolume::remove()
{
    CrashReportInformation::removeDynamicText(s_crashText);
    if (s_cacheConfigured && s_cacheStatistics.primitives > 0)                                       // improvement: the cache statistics
        Log::write("cached shadow volumes at exit: %u primitive extrusions (%u same direction, %u near faces only, %u all faces, %u cap / edge rebuilds), "
                   "%u face tests (%.1f per extrusion), %u uncached volumes, %u animating positions kept", s_cacheStatistics.primitives, s_cacheStatistics.sameDirection,
                   s_cacheStatistics.nearFaces, s_cacheStatistics.allFaces, s_cacheStatistics.edgesRebuilt, s_cacheStatistics.faceTests,
                   static_cast<double>(s_cacheStatistics.faceTests) / static_cast<double>(s_cacheStatistics.primitives), s_cacheStatistics.uncached,
                   s_cacheStatistics.animatingKept);
    s_volumeCaches.clear();
    destroyEdgeBuffers();
    if (s_shaderIncrement)
    {
        s_shaderIncrement->release();
        s_shaderIncrement = nullptr;
    }
    if (s_shaderDecrement)
    {
        s_shaderDecrement->release();
        s_shaderDecrement = nullptr;
    }
    if (s_shaderTwoSided)
    {
        s_shaderTwoSided->release();
        s_shaderTwoSided = nullptr;
    }
    if (s_shaderScreenAlpha)
    {
        s_shaderScreenAlpha->release();
        s_shaderScreenAlpha = nullptr;
    }
    clearProxyLocalShaderPrimitiveList();
    s_proxyListExists = false;
    ProxyLocalShaderPrimitive::remove();
    DebugFlags::unregisterFlag(s_report);
    s_installed = false;
}

bool ShadowVolume::isInstalled() { return s_installed; }

bool ShadowVolume::getEnabled() { return s_enabled && (s_viewer || !s_permanentlyDisabled); }
void ShadowVolume::setEnabled(bool enabled) { s_enabled = enabled; }
void ShadowVolume::setShowExtrudedEdges(bool showExtrudedEdges) { s_showExtrudedEdges = showExtrudedEdges; }
bool ShadowVolume::getShowExtrudedEdges() { return s_showExtrudedEdges; }
void ShadowVolume::setShowNonManifoldEdges(bool showNonManifoldEdges) { s_showNonManifoldEdges = showNonManifoldEdges; }
bool ShadowVolume::getShowNonManifoldEdges() { return s_showNonManifoldEdges; }

void ShadowVolume::setDirectionToLight(const Vector &directionToLight, bool viewer)
{
    s_viewer = viewer;
    s_directionToLight = directionToLight;
}

const Vector &ShadowVolume::getDirectionToLight() { return s_directionToLight; }

void ShadowVolume::setShadowColor(const VectorArgb &shadowColor)
{
    s_shadowColor = shadowColor;
    s_shadowColorVisible = 0.0f < shadowColor.a;
}

void ShadowVolume::setAllowShadowSubmissions(bool allowShadowSubmissions) { s_allowShadowSubmissions = allowShadowSubmissions; }

void ShadowVolume::clearProxyLocalShaderPrimitiveList()
{
    for (size_t i = 0; i < s_proxyList.size(); ++i)
        delete s_proxyList[i];
    s_proxyList.clear();
}

const ShadowVolume::DrawStatistics &ShadowVolume::getDrawStatistics() { return s_drawStatistics; }
bool ShadowVolume::getRenderShadowsThisFrame() { return s_shadowColorVisible; }
bool ShadowVolume::getViewer() { return s_viewer; }
bool ShadowVolume::getPermanentlyDisabled() { return s_permanentlyDisabled; }
int ShadowVolume::getNumberOfProxyLocalShaderPrimitives() { return static_cast<int>(s_proxyList.size()); }
int ShadowVolume::getNumberOfShadowEdgePrimitives() { return s_numberOfEdgeBuffersUsed; }
int ShadowVolume::getMaximumVertexBufferSize() { return s_maximumVertexBufferSize; }
int ShadowVolume::getShadowEdgeVertexCount(int index) { return s_edgeBuffers[static_cast<size_t>(index)].vertexCount; }
int ShadowVolume::getShadowEdgeIndexCount(int index) { return s_edgeBuffers[static_cast<size_t>(index)].indexCount; }
const SystemVertexBuffer *ShadowVolume::getShadowEdgeVertexBuffer(int index) { return s_edgeBuffers[static_cast<size_t>(index)].vertexBuffer; }
const SystemIndexBuffer *ShadowVolume::getShadowEdgeIndexBuffer(int index) { return s_edgeBuffers[static_cast<size_t>(index)].indexBuffer; }

void ShadowVolume::installForTesting(const Shader *increment, const Shader *decrement, const Shader *twoSided, const Shader *screenAlpha, bool twoSidedStencil, int maximumVertexBufferSize)
{
    resetForTesting();
    ProxyLocalShaderPrimitive::install();
    s_installed = true;
    s_twoSided = twoSidedStencil;
    s_shaderIncrement = increment;
    s_shaderDecrement = decrement;
    s_shaderTwoSided = twoSided;
    s_shaderScreenAlpha = screenAlpha;
    s_proxyListExists = true;
    s_maximumVertexBufferSize = maximumVertexBufferSize;
    s_edgeBuffers.push_back(createEdgeBuffer());
}

void ShadowVolume::resetForTesting()
{
    clearProxyLocalShaderPrimitiveList();
    if (s_installed)
        ProxyLocalShaderPrimitive::remove();
    destroyEdgeBuffers();
    s_numberOfEdgeBuffersUsed = 0;
    s_shadowColor = VectorArgb(0.0f, 0.0f, 0.0f, 0.0f);
    s_directionToLight = Vector(0.0f, 0.0f, 0.0f);
    s_showNonManifoldEdges = s_showExtrudedEdges = s_enabled = s_report = false;
    s_viewer = s_permanentlyDisabled = s_allowShadowSubmissions = s_shadowColorVisible = false;
    s_maximumVertexBufferSize = 0;
    s_installed = false;
    s_twoSided = false;
    s_shaderScreenAlpha = s_shaderTwoSided = s_shaderDecrement = s_shaderIncrement = nullptr;
    s_proxyListExists = false;
    s_volumeCaches.clear();                                                                        // the cache statistics count on
}

// ---- improvement (no original counterpart): cached shadow volumes --------------------------------------------------------------------------------------------------

void ShadowVolume::configureCache(const ConfigFile *config)
{
    const bool improvements = config ? ClientImprovements::isEnabled(*config) : true;
    s_cacheConfigured = config ? ClientImprovements::isOn(*config, "cachedShadowVolumes") : true;
    s_volumeCaches.clear();
    s_cacheActive = false;
    BatchShadowStatistics::setConfigured(-1, s_cacheConfigured ? 1 : 0);
    Log::write("cached shadow volumes %s%s", s_cacheConfigured ? "on" : "off",
               s_cacheConfigured ? "" : (improvements ? " ([ClientImprovements] cachedShadowVolumes=0)" : " ([ClientImprovements] enabled=0)"));
}

void ShadowVolume::setCacheEnabledForTesting(bool enabled)
{
    s_cacheConfigured = enabled;
    s_volumeCaches.clear();
    s_cacheActive = false;
}

bool ShadowVolume::isCacheEnabled() { return s_cacheConfigured; }
void ShadowVolume::extrudeShadowVolumeUncachedForTesting(const Vector &directionToLight_o) const { extrudeShadowVolumeUncached(directionToLight_o); }
ShadowVolume::CacheStatistics ShadowVolume::getCacheStatistics() { return s_cacheStatistics; }
int ShadowVolume::getNumberOfCachedVolumes() { return static_cast<int>(s_volumeCaches.size()); }

// darkens the pixels the volumes left in the stencil buffer: one viewport sized quad with the screen alpha shader (the stencil test is part of the shader)
void ShadowVolume::renderShadowAlpha(const Camera *camera)
{
    clearProxyLocalShaderPrimitiveList();
    if (s_enabled && s_shadowColorVisible && s_shaderScreenAlpha)
    {
        VertexBufferFormat format;
        format.setFlags(0xb);                                                                      // position | transformed | color0
        DynamicVertexBuffer vertexBuffer(format);
        vertexBuffer.lock(4);                                                                      // iterator
        // the interior colour is used by a camera that is not in the world cell (and when the viewer flag is off)
        const VectorArgb *color = &s_shadowColor;
        if (!s_viewer && camera->getParentCell() != CellProperty::getWorldCellProperty())
            color = &s_interiorShadowColor;

        const int x0 = camera->getViewportX0();
        const int y0 = camera->getViewportY0();
        const int width = camera->getViewportWidth();
        const int height = camera->getViewportHeight();
        const PackedArgb packed(*color);
        VertexBufferWriteIterator v = vertexBuffer.begin();
        v.setPosition(static_cast<float>(x0), static_cast<float>(y0), 1.0f);
        v.setOoz(1.0f);
        v.setColor0(packed);
        ++v;
        v.setPosition(static_cast<float>(x0 + width), static_cast<float>(y0), 1.0f);
        v.setOoz(1.0f);
        v.setColor0(packed);
        ++v;
        v.setPosition(static_cast<float>(x0 + width), static_cast<float>(y0 + height), 1.0f);
        v.setOoz(1.0f);
        v.setColor0(packed);
        ++v;
        v.setPosition(static_cast<float>(x0), static_cast<float>(y0 + height), 1.0f);
        v.setOoz(1.0f);
        v.setColor0(packed);
        vertexBuffer.unlock();
        Graphics::setStaticShader(s_shaderScreenAlpha->prepareToView(), 0);
        Graphics::setVertexBuffer(vertexBuffer);
        // new code, no counterpart in the original: the plugin's marker of this quad, its colour and rectangle (ShadowAlphaApi.h; the plugin arms the
        // draw only with [ClientImprovements] shadowSoftness above 0, another plugin is not called)
        Graphics::shadowAlpha(packed.getArgb(), x0, y0, width, height);
        Graphics::drawTriangleFan();
        ++s_drawStatistics.screenAlphaDrawn;
    }
}

// the index of the vertex in the compact list (exact float comparison of all three components), appended when new
Index ShadowVolume::findOrAdd(Vector *vertexList, int &numberOfVertices, const Vector &vector)
{
    int i = 0;
    for (; i < numberOfVertices; ++i)
        if (vertexList[i].x == vector.x && vertexList[i].y == vector.y && vertexList[i].z == vector.z)
            return static_cast<Index>(i);
    vertexList[i] = vector;
    ++numberOfVertices;
    return static_cast<Index>(i);
}

// records the face on the edge (v0, v1) in either direction (an edge takes at most two faces; a third face starts an edge of its own)
void ShadowVolume::addEdge(Edge *edgeList, int &numberOfEdges, int v0, int v1, int face)
{
    int i = 0;
    for (; i < numberOfEdges; ++i)
        if (edgeList[i].numberOfFaces < 2 && ((edgeList[i].v0 == v0 && edgeList[i].v1 == v1) || (edgeList[i].v0 == v1 && edgeList[i].v1 == v0)))
            break;
    if (i == numberOfEdges)
    {
        edgeList[i].v0 = v0;
        edgeList[i].v1 = v1;
        edgeList[i].numberOfFaces = 0;
        ++numberOfEdges;
    }
    if (edgeList[i].numberOfFaces < 2)
    {
        edgeList[i].face[edgeList[i].numberOfFaces] = face;
        ++edgeList[i].numberOfFaces;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// ShadowVolume

ShadowVolume::ShadowVolume(ShaderType shaderType, PrimitiveType primitiveType, const char *debugName)
: m_shaderType(shaderType),
  m_primitiveType(primitiveType),
  m_debugName(debugName),
  m_edgesOneSidedCullClockwise(nullptr),
  m_edgesOneSidedCullCounterClockwise(nullptr),
  m_frontCapsOneSidedCullClockwise(nullptr),
  m_frontCapsOneSidedCullCounterClockwise(nullptr),
  m_backCapsOneSidedCullClockwise(nullptr),
  m_backCapsOneSidedCullCounterClockwise(nullptr),
  m_edgesTwoSided(nullptr),
  m_frontCapsTwoSided(nullptr),
  m_backCapsTwoSided(nullptr),
  m_shadowPrimitiveList(new ShadowPrimitiveList)
{
    m_metrics.minimumShadowVolumeVertices = 0x20000;
    m_metrics.maximumShadowVolumeVertices = 0;
    m_metrics.minimumShadowVolumeIndices = 0x20000;
    m_metrics.maximumShadowVolumeIndices = 0;
    if (!s_twoSided)
    {
        m_edgesOneSidedCullClockwise = new LocalShaderPrimitiveRenderEdgesOneSided(*s_shaderIncrement, *this, GCM_clockwise);
        m_edgesOneSidedCullCounterClockwise = new LocalShaderPrimitiveRenderEdgesOneSided(*s_shaderDecrement, *this, GCM_counterClockwise);
        m_frontCapsOneSidedCullClockwise = new LocalShaderPrimitiveRenderCapsOneSided(*s_shaderIncrement, *this, GCM_clockwise, CM_front);
        m_frontCapsOneSidedCullCounterClockwise = new LocalShaderPrimitiveRenderCapsOneSided(*s_shaderDecrement, *this, GCM_counterClockwise, CM_front);
    }
    else
    {
        m_edgesTwoSided = new LocalShaderPrimitiveRenderEdgesTwoSided(*s_shaderTwoSided, *this);
        m_frontCapsTwoSided = new LocalShaderPrimitiveRenderCapsTwoSided(*s_shaderTwoSided, *this, CM_front);
    }
}

ShadowVolume::~ShadowVolume()
{
    if (!s_volumeCaches.empty())
        s_volumeCaches.erase(this);                                                    // improvement: the volume's cache goes with it
    for (size_t i = 0; i < m_shadowPrimitiveList->size(); ++i)
    {
        ShadowPrimitive *const primitive = (*m_shadowPrimitiveList)[i];
        destroyShadowPrimitive(primitive);
        delete primitive;
        (*m_shadowPrimitiveList)[i] = nullptr;
    }
    m_shadowPrimitiveList->clear();
    delete m_shadowPrimitiveList;
    m_shadowPrimitiveList = nullptr;
    delete m_edgesOneSidedCullClockwise;
    delete m_edgesOneSidedCullCounterClockwise;
    delete m_frontCapsOneSidedCullClockwise;
    delete m_frontCapsOneSidedCullCounterClockwise;
    delete m_backCapsOneSidedCullClockwise;
    delete m_backCapsOneSidedCullCounterClockwise;
    delete m_edgesTwoSided;
    delete m_frontCapsTwoSided;
    delete m_backCapsTwoSided;
}

int ShadowVolume::getMemorySize() const
{
    int total = 0xe0;
    if (m_shadowPrimitiveList->empty())
        return 0xf0;
    for (size_t i = 0; i < m_shadowPrimitiveList->size(); ++i)
    {
        const ShadowPrimitive *const primitive = (*m_shadowPrimitiveList)[i];
        int size = 0;
        if (primitive->compactIndexCount != 0)
        {
            const int vertexBytes = primitive->shadowVertexBuffer ? primitive->shadowVertexBuffer->getVertexSize() * primitive->shadowVertexBuffer->getNumberOfVertices() : 0;
            const int frontBytes = primitive->shadowFrontIndexBuffer ? primitive->shadowFrontIndexBuffer->getNumberOfIndices() * 2 : 0;
            const int backBytes = primitive->shadowBackIndexBuffer ? primitive->shadowBackIndexBuffer->getNumberOfIndices() * 2 : 0;
            size = backBytes + primitive->compactFaceCount +
                   (primitive->compactEdgeCount * 5 + (primitive->compactVertexCount + primitive->compactFaceCount) * 3 + primitive->compactIndexCount) * 4 + 0x68 + vertexBytes + frontBytes;
        }
        total += size;
    }
    return total + 0x10;
}

void ShadowVolume::addPrimitive(const SystemVertexBuffer *vertexBuffer, const StaticIndexBuffer *indexBuffer)
{
    indexBuffer->lockReadOnly();
    addPrimitive(vertexBuffer->beginReadOnly(), vertexBuffer->getNumberOfVertices(), indexBuffer->beginReadOnly(), indexBuffer->getNumberOfIndices());
    indexBuffer->unlock();
}

void ShadowVolume::addPrimitive(const StaticVertexBuffer *vertexBuffer, const StaticIndexBuffer *indexBuffer)
{
    vertexBuffer->lockReadOnly();
    indexBuffer->lockReadOnly();
    addPrimitive(vertexBuffer->beginReadOnly(), vertexBuffer->getNumberOfVertices(), indexBuffer->beginReadOnly(), indexBuffer->getNumberOfIndices());
    indexBuffer->unlock();
    vertexBuffer->unlock();
}

void ShadowVolume::addPrimitive(const VertexBufferReadIterator &vertexBufferReadIterator, int numberOfVertices, const Index *indexArray, int numberOfIndices)
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    const BatchShadowStatistics::Scope timer(BatchShadowStatistics::T_shadowAdd);       // measurement only (one test without SWG_W34_03_STATS)
    if (numberOfVertices == 0 && numberOfIndices == 0)
        return;

    // static primitives add a primitive each call, an animating shadow volume has exactly one primitive that is refreshed
    if (m_primitiveType == PT_static || (m_primitiveType == PT_animating && m_shadowPrimitiveList->empty()))
        m_shadowPrimitiveList->push_back(new ShadowPrimitive);
    ShadowPrimitive &primitive = *m_shadowPrimitiveList->back();

    if (!primitive.compactVertexArray)
    {
        primitive.compactVertexArray = reinterpret_cast<Vector *>(new unsigned char[static_cast<size_t>(numberOfVertices) * sizeof(Vector)]);
        std::memset(primitive.compactVertexArray, 0, static_cast<size_t>(numberOfVertices) * sizeof(Vector));
        primitive.compactVertexCount = 0;
    }
    if (!primitive.compactIndexArray)
    {
        primitive.compactIndexArray = reinterpret_cast<Index *>(new unsigned char[static_cast<size_t>(numberOfIndices) * 2]);
        primitive.compactIndexCount = 0;
    }
    if (!primitive.compactEdgeArray)
    {
        primitive.compactEdgeArray = reinterpret_cast<Edge *>(new unsigned char[static_cast<size_t>(numberOfIndices) * sizeof(Edge)]);
        primitive.compactEdgeCount = 0;
    }

    if (m_primitiveType == PT_static)
    {
        for (int i = 0; i < numberOfIndices; ++i)
        {
            const VertexBufferReadIterator vertex = vertexBufferReadIterator + indexArray[i];
            primitive.compactIndexArray[primitive.compactIndexCount] = findOrAdd(primitive.compactVertexArray, primitive.compactVertexCount, vertex.getPosition());
            ++primitive.compactIndexCount;
        }
    }
    else if (m_primitiveType == PT_animating && !primitive.compactIndexArrayToIndexArrayMap)
    {
        primitive.compactIndexArrayToIndexArrayMap = reinterpret_cast<Index *>(new unsigned char[static_cast<size_t>(numberOfIndices) * 2]);
        for (int i = 0; i < numberOfIndices; ++i)
        {
            const VertexBufferReadIterator vertex = vertexBufferReadIterator + indexArray[i];
            const Index compact = findOrAdd(primitive.compactVertexArray, primitive.compactVertexCount, vertex.getPosition());
            primitive.compactIndexArray[primitive.compactIndexCount] = compact;
            ++primitive.compactIndexCount;
            primitive.compactIndexArrayToIndexArrayMap[compact] = indexArray[i];
        }
    }

    // a mesh with more than 0x10000 / 6 compact indices is dropped
    if (primitive.compactIndexCount * 6 > 0x10000)
    {
        if (!s_volumeCaches.empty())
            s_volumeCaches.erase(this);                                                // the cached face tests no longer belong to this geometry
        delete[] reinterpret_cast<unsigned char *>(primitive.compactVertexArray);
        primitive.compactVertexArray = nullptr;
        primitive.compactVertexCount = 0;
        delete[] reinterpret_cast<unsigned char *>(primitive.compactIndexArray);
        primitive.compactIndexArray = nullptr;
        primitive.compactIndexCount = 0;
        delete[] reinterpret_cast<unsigned char *>(primitive.compactEdgeArray);
        primitive.compactEdgeArray = nullptr;
        primitive.compactEdgeCount = 0;
        delete[] reinterpret_cast<unsigned char *>(primitive.compactIndexArrayToIndexArrayMap);
        primitive.compactIndexArrayToIndexArrayMap = nullptr;
        return;
    }

    primitive.compactFaceCount = primitive.compactIndexCount / 3;
    if (!primitive.compactFaceNormalArray)
    {
        primitive.compactFaceNormalArray = reinterpret_cast<Vector *>(new unsigned char[static_cast<size_t>(primitive.compactFaceCount) * sizeof(Vector)]);
        std::memset(primitive.compactFaceNormalArray, 0, static_cast<size_t>(primitive.compactFaceCount) * sizeof(Vector));
    }
    if (!primitive.compactFaceDotTestArray)
        primitive.compactFaceDotTestArray = reinterpret_cast<bool *>(new unsigned char[static_cast<size_t>(primitive.compactFaceCount)]);

    // Improvement ([ClientImprovements] cachedShadowVolumes): an animating primitive built before whose vertices are the positions it holds (the skinning
    // skipped this frame: every other frame skinning, SM_noSkinning) would get the same positions, shadow vertex buffer and face normals again: kept as they are.
    // Any other call makes new face normals, so the volume's cached face tests are forgotten.
    if (m_primitiveType == PT_animating)
    {
        if (primitive.computedEdgeConnectivity && s_cacheConfigured && BatchShadowStatistics::alternatePhase() != 0)
        {
            bool same = true;
            for (int i = 0; i < primitive.compactVertexCount && same; ++i)
            {
                const VertexBufferReadIterator vertex = vertexBufferReadIterator + primitive.compactIndexArrayToIndexArrayMap[i];
                same = std::memcmp(&primitive.compactVertexArray[i], &vertex.getPosition(), sizeof(Vector)) == 0;
            }
            if (same)
            {
                ++s_cacheStatistics.animatingKept;
                BatchShadowStatistics::add(BatchShadowStatistics::C_shadowAnimatingKept);
                return;
            }
        }
        if (!s_volumeCaches.empty())
            s_volumeCaches.erase(this);
    }

    // animating: the compact positions follow the current vertex data
    if (m_primitiveType == PT_animating)
    {
        for (int i = 0; i < primitive.compactVertexCount; ++i)
        {
            const VertexBufferReadIterator vertex = vertexBufferReadIterator + primitive.compactIndexArrayToIndexArrayMap[i];
            primitive.compactVertexArray[i] = vertex.getPosition();
        }
    }

    // the position only vertex buffer the caps are drawn from
    if ((m_primitiveType == PT_static && !primitive.shadowVertexBuffer) || m_primitiveType == PT_animating)
    {
        if (!primitive.shadowVertexBuffer)
            primitive.shadowVertexBuffer = new SystemVertexBuffer(positionOnlyFormat(), primitive.compactVertexCount);
        VertexBufferReadWriteIterator v = primitive.shadowVertexBuffer->begin();
        for (int i = 0; i < primitive.compactVertexCount; ++i, ++v)
            v.setPosition(primitive.compactVertexArray[i]);
    }

    if (!primitive.shadowFrontIndexBuffer)
        primitive.shadowFrontIndexBuffer = new SystemIndexBuffer(primitive.compactIndexCount);
    if (!primitive.shadowBackIndexBuffer)
        primitive.shadowBackIndexBuffer = new SystemIndexBuffer(primitive.compactIndexCount);

    // edge connectivity (once)
    if (!primitive.computedEdgeConnectivity)
    {
        for (int face = 0; face < primitive.compactFaceCount; ++face)
        {
            const int a = primitive.compactIndexArray[face * 3];
            const int b = primitive.compactIndexArray[face * 3 + 1];
            const int c = primitive.compactIndexArray[face * 3 + 2];
            addEdge(primitive.compactEdgeArray, primitive.compactEdgeCount, a, b, face);
            addEdge(primitive.compactEdgeArray, primitive.compactEdgeCount, b, c, face);
            addEdge(primitive.compactEdgeArray, primitive.compactEdgeCount, c, a, face);
        }
        primitive.computedEdgeConnectivity = true;
    }

    // face normals (not normalised): n = (a - c) x (b - a) evaluated with the register rounding
    const X87::Rounder rd;
    for (int face = 0; face < primitive.compactFaceCount; ++face)
    {
        const Vector &a = primitive.compactVertexArray[primitive.compactIndexArray[face * 3]];
        const Vector &b = primitive.compactVertexArray[primitive.compactIndexArray[face * 3 + 1]];
        const Vector &c = primitive.compactVertexArray[primitive.compactIndexArray[face * 3 + 2]];
        const float acx = f(rd(d(a.x) - c.x));
        const float acy = f(rd(d(a.y) - c.y));
        const double acz = rd(d(a.z) - c.z);
        const double bax = rd(d(b.x) - a.x);
        const double bay = rd(d(b.y) - a.y);
        const double baz = rd(d(b.z) - a.z);
        Vector &n = primitive.compactFaceNormalArray[face];
        n.x = f(rd(rd(d(acy) * baz) - rd(acz * bay)));
        n.y = f(rd(rd(acz * bax) - rd(baz * d(acx))));
        n.z = f(rd(rd(d(acx) * bay) - rd(d(acy) * bax)));
    }
}

void ShadowVolume::render(const Object *object, const Appearance *appearance) const
{
    if (!(s_enabled && s_shadowColorVisible && !m_shadowPrimitiveList->empty() && (s_viewer || s_allowShadowSubmissions)))
        return;

    // is the object in the world cell: the object itself, or (for an object that is not in the world) its root parent or its container
    bool inWorldCell = object->isInWorldCell();
    if (!object->isInWorld())
    {
        const Object *const root = object->getRootParent();
        if (!root)
            return;
        const Object *const root2 = object->getRootParent();
        if (!root2->isInWorld())
        {
            const ContainedByProperty *const containedBy = object->getContainedByProperty();
            if (!containedBy)
            {
                inWorldCell = true;
            }
            else
            {
                const Object *const container = containedBy->getContainedBy();
                if (container && container->isInWorld())
                    inWorldCell = container->isInWorldCell();
            }
        }
        else
        {
            inWorldCell = root2->isInWorldCell();
        }
    }

    const Sphere *const sphere = appearance->getSphere();
    const Transform &transform = appearance->getTransform_w();
    const Vector position_w(transform.matrix[0][3], transform.matrix[1][3], transform.matrix[2][3]);
    if (!ShadowManager::volumetricShouldRender(ShaderPrimitiveSorter::getCurrentCamera(), position_w, sphere->getRadius()))
        return;

    ++s_drawStatistics.volumesSubmitted;
    if (m_primitiveType == PT_animating)
        ++s_drawStatistics.animatingSubmitted;
    if (s_twoSided)
    {
        ProxyLocalShaderPrimitive *const proxy = new ProxyLocalShaderPrimitive(*s_shaderTwoSided, *this, *object, *appearance, inWorldCell, ProxyLocalShaderPrimitive::M_extrude);
        s_proxyList.push_back(proxy);
        ShaderPrimitiveSorter::add(*proxy);
        ShaderPrimitiveSorter::add(*m_edgesTwoSided);
        ShaderPrimitiveSorter::add(*m_frontCapsTwoSided);
        return;
    }

    ProxyLocalShaderPrimitive *const proxy = new ProxyLocalShaderPrimitive(*s_shaderIncrement, *this, *object, *appearance, inWorldCell, ProxyLocalShaderPrimitive::M_extrude);
    s_proxyList.push_back(proxy);
    ShaderPrimitiveSorter::add(*proxy);
    ShaderPrimitiveSorter::add(*m_edgesOneSidedCullClockwise);
    ShaderPrimitiveSorter::add(*m_edgesOneSidedCullCounterClockwise);
    ShaderPrimitiveSorter::add(*m_frontCapsOneSidedCullClockwise);
    ShaderPrimitiveSorter::add(*m_frontCapsOneSidedCullCounterClockwise);
}

// classify the faces against the light, split the compact indices into the lit / unlit cap lists and extrude the silhouette edges to the far point
// (improvement: with [ClientImprovements] cachedShadowVolumes the cached path below gives the same results; with the key off this is the original code)
void ShadowVolume::extrudeShadowVolume(const Vector &directionToLight_o) const
{
    const BatchShadowStatistics::Scope timer(BatchShadowStatistics::T_shadowExtrude);   // measurement only (one test without SWG_W34_03_STATS)
    if (cacheActive() && extrudeShadowVolumeCached(directionToLight_o))
        return;
    extrudeShadowVolumeUncached(directionToLight_o);
}

// the body (the path with the cachedShadowVolumes key off, and of a volume the cache sends back)
void ShadowVolume::extrudeShadowVolumeUncached(const Vector &directionToLight_o) const
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    std::snprintf(s_crashText, sizeof(s_crashText), "ShadowVolume: %s\n", m_debugName ? m_debugName : "");
    s_numberOfEdgeBuffersUsed = 0;

    const X87::Rounder rd;
    for (size_t primitiveIndex = 0; primitiveIndex < m_shadowPrimitiveList->size(); ++primitiveIndex)
    {
        ShadowPrimitive &primitive = *(*m_shadowPrimitiveList)[primitiveIndex];
        if (primitive.compactIndexCount == 0)
            continue;
        BatchShadowStatistics::add(BatchShadowStatistics::C_shadowPrimitives);
        BatchShadowStatistics::add(BatchShadowStatistics::C_shadowUncached);
        BatchShadowStatistics::add(BatchShadowStatistics::C_shadowFaceTests, static_cast<unsigned>(primitive.compactFaceCount));

        // which faces look towards the light: dot >= 0 with the sum (nz*dz + ny*dy) + nx*dx
        for (int face = 0; face < primitive.compactFaceCount; ++face)
        {
            const Vector &n = primitive.compactFaceNormalArray[face];
            const double dot = rd(rd(rd(d(n.z) * directionToLight_o.z) + rd(d(n.y) * directionToLight_o.y)) + rd(d(n.x) * directionToLight_o.x));
            primitive.compactFaceDotTestArray[face] = 0.0 <= dot;
        }

        // the cap index lists
        Index *front = primitive.shadowFrontIndexBuffer->begin();
        Index *back = primitive.shadowBackIndexBuffer->begin();
        primitive.shadowFrontIndexCount = 0;
        primitive.shadowBackIndexCount = 0;
        for (int face = 0; face < primitive.compactFaceCount; ++face)
        {
            const Index *const triangle = primitive.compactIndexArray + face * 3;
            if (!primitive.compactFaceDotTestArray[face])
            {
                back[0] = triangle[0];
                back[1] = triangle[1];
                back[2] = triangle[2];
                back += 3;
                primitive.shadowBackIndexCount += 3;
            }
            else
            {
                front[0] = triangle[0];
                front[1] = triangle[1];
                front[2] = triangle[2];
                front += 3;
                primitive.shadowFrontIndexCount += 3;
            }
        }

        // the next edge buffer of the pool
        if (static_cast<int>(s_edgeBuffers.size()) <= s_numberOfEdgeBuffersUsed)
            s_edgeBuffers.push_back(createEdgeBuffer());
        size_t entryIndex = static_cast<size_t>(s_numberOfEdgeBuffersUsed);
        ++s_numberOfEdgeBuffersUsed;

        VertexBufferReadWriteIterator vertexIterator = s_edgeBuffers[entryIndex].vertexBuffer->begin();
        s_edgeBuffers[entryIndex].vertexCount = 0;
        Index *indexData = s_edgeBuffers[entryIndex].indexBuffer->begin();
        s_edgeBuffers[entryIndex].indexCount = 0;

        // the far point (extruded to a single point)
        const float far3 = directionToLight_o.z * cms_extrudeDistance;
        const float far2 = directionToLight_o.y * cms_extrudeDistance;
        const float far1 = directionToLight_o.x * cms_extrudeDistance;
        const Vector farPoint(-far1, -far2, -far3);

        int triangleCounter = 0;
        for (int edgeIndex = 0; edgeIndex < primitive.compactEdgeCount; ++edgeIndex)
        {
            const Edge &edge = primitive.compactEdgeArray[edgeIndex];
            const bool face0Lit = primitive.compactFaceDotTestArray[edge.face[0]];
            const bool silhouette = (edge.numberOfFaces == 1 && face0Lit) || (edge.numberOfFaces == 2 && face0Lit != primitive.compactFaceDotTestArray[edge.face[1]]);
            if (!silhouette)
                continue;

            // does the lit face traverse the edge in the opposite direction (flips the winding of the extruded triangle)
            bool reversed = false;
            if (edge.numberOfFaces == 2)
            {
                const int litFace = face0Lit ? edge.face[0] : edge.face[1];
                const Index *const triangle = primitive.compactIndexArray + litFace * 3;
                for (int corner = 0; corner < 3; ++corner)
                {
                    if (static_cast<int>(triangle[corner]) == edge.v0)
                    {
                        if (static_cast<int>(primitive.compactIndexArray[(corner + 2) % 3 + litFace * 3]) == edge.v1)
                            reversed = true;
                        break;
                    }
                }
            }

            const Vector v0 = primitive.compactVertexArray[edge.v0];
            const Vector v1 = primitive.compactVertexArray[edge.v1];

            if (s_maximumVertexBufferSize <= s_edgeBuffers[entryIndex].vertexCount)
            {
                // the pool entry is full: take the next one (the original copies it over the current record)
                if (static_cast<int>(s_edgeBuffers.size()) <= s_numberOfEdgeBuffersUsed)
                    s_edgeBuffers.push_back(createEdgeBuffer());
                s_edgeBuffers[entryIndex] = s_edgeBuffers[static_cast<size_t>(s_numberOfEdgeBuffersUsed)];
                ++s_numberOfEdgeBuffersUsed;
                vertexIterator = s_edgeBuffers[entryIndex].vertexBuffer->begin();
                s_edgeBuffers[entryIndex].vertexCount = 0;
                indexData = s_edgeBuffers[entryIndex].indexBuffer->begin();
                s_edgeBuffers[entryIndex].indexCount = 0;
            }

            vertexIterator.setPosition(v0);
            ++vertexIterator;
            vertexIterator.setPosition(v1);
            ++vertexIterator;
            vertexIterator.setPosition(farPoint);
            ++vertexIterator;

            const Index base = static_cast<Index>(static_cast<short>(triangleCounter) * 3);
            indexData[0] = base;
            if (!reversed)
            {
                indexData[1] = static_cast<Index>(base + 2);
                indexData[2] = static_cast<Index>(base + 1);
            }
            else
            {
                indexData[1] = static_cast<Index>(base + 1);
                indexData[2] = static_cast<Index>(base + 2);
            }
            indexData += 3;
            ++triangleCounter;
            s_edgeBuffers[entryIndex].vertexCount += 3;
            s_edgeBuffers[entryIndex].indexCount += 3;
        }
    }
}

// Improvement (no original counterpart): extrudeShadowVolume with the cache of every primitive (see the namespace above).  The face tests come from
// updateFaceTests (equal to the original's); when none changed, the cap lists in the primitive's index buffers are already the ones the original would write and the
// silhouette triangles are the recorded ones with this direction's far point; otherwise the cap lists and the triangles are made as the original makes them (and
// recorded).  The edge buffers of the pool are taken in the original's order.  A primitive whose silhouette could fill an edge buffer (the original then overwrites
// pool records, a sequence the cache does not replay) sends the whole volume to the original code: false, before anything was changed.
bool ShadowVolume::extrudeShadowVolumeCached(const Vector &directionToLight_o) const
{
    for (size_t primitiveIndex = 0; primitiveIndex < m_shadowPrimitiveList->size(); ++primitiveIndex)
    {
        const ShadowPrimitive &primitive = *(*m_shadowPrimitiveList)[primitiveIndex];
        if (primitive.compactIndexCount != 0 && primitive.compactEdgeCount > s_maximumVertexBufferSize / 3)
        {
            s_volumeCaches.erase(this);                      // the original code writes the face tests and cap lists
            s_cacheStatistics.uncached += 1;
            return false;
        }
    }

    std::snprintf(s_crashText, sizeof(s_crashText), "ShadowVolume: %s\n", m_debugName ? m_debugName : "");
    s_numberOfEdgeBuffersUsed = 0;
    const X87::Rounder rd;

    VolumeCache &cache = s_volumeCaches[this];
    if (cache.primitives.size() != m_shadowPrimitiveList->size())
        cache.primitives.resize(m_shadowPrimitiveList->size());

    for (size_t primitiveIndex = 0; primitiveIndex < m_shadowPrimitiveList->size(); ++primitiveIndex)
    {
        ShadowPrimitive &primitive = *(*m_shadowPrimitiveList)[primitiveIndex];
        if (primitive.compactIndexCount == 0)
            continue;
        PrimitiveCache &primitiveCache = cache.primitives[primitiveIndex];
        ++s_cacheStatistics.primitives;
        BatchShadowStatistics::add(BatchShadowStatistics::C_shadowPrimitives);

        const bool changed = updateFaceTests(primitive, primitiveCache, directionToLight_o, rd);
        primitiveCache.lastDirection = directionToLight_o;

        // the next edge buffer of the pool (as the original)
        if (static_cast<int>(s_edgeBuffers.size()) <= s_numberOfEdgeBuffersUsed)
            s_edgeBuffers.push_back(createEdgeBuffer());
        EdgeBuffer &entry = s_edgeBuffers[static_cast<size_t>(s_numberOfEdgeBuffersUsed)];
        ++s_numberOfEdgeBuffersUsed;

        if (changed || !primitiveCache.edgesValid)
        {
            // the cap index lists (the original's loop)
            Index *front = primitive.shadowFrontIndexBuffer->begin();
            Index *back = primitive.shadowBackIndexBuffer->begin();
            primitive.shadowFrontIndexCount = 0;
            primitive.shadowBackIndexCount = 0;
            for (int face = 0; face < primitive.compactFaceCount; ++face)
            {
                const Index *const triangle = primitive.compactIndexArray + face * 3;
                if (!primitive.compactFaceDotTestArray[face])
                {
                    back[0] = triangle[0];
                    back[1] = triangle[1];
                    back[2] = triangle[2];
                    back += 3;
                    primitive.shadowBackIndexCount += 3;
                }
                else
                {
                    front[0] = triangle[0];
                    front[1] = triangle[1];
                    front[2] = triangle[2];
                    front += 3;
                    primitive.shadowFrontIndexCount += 3;
                }
            }

            // the silhouette triangles (the original's loop; no edge buffer can fill up here), recorded
            const Vector farPoint = farPointOf(directionToLight_o, cms_extrudeDistance);
            primitiveCache.edgeVertices.clear();
            primitiveCache.edgeIndices.clear();
            VertexBufferReadWriteIterator vertexIterator = entry.vertexBuffer->begin();
            Index *indexData = entry.indexBuffer->begin();
            int triangleCounter = 0;
            for (int edgeIndex = 0; edgeIndex < primitive.compactEdgeCount; ++edgeIndex)
            {
                const Edge &edge = primitive.compactEdgeArray[edgeIndex];
                const bool face0Lit = primitive.compactFaceDotTestArray[edge.face[0]];
                const bool silhouette = (edge.numberOfFaces == 1 && face0Lit) || (edge.numberOfFaces == 2 && face0Lit != primitive.compactFaceDotTestArray[edge.face[1]]);
                if (!silhouette)
                    continue;
                bool reversed = false;
                if (edge.numberOfFaces == 2)
                {
                    const int litFace = face0Lit ? edge.face[0] : edge.face[1];
                    const Index *const triangle = primitive.compactIndexArray + litFace * 3;
                    for (int corner = 0; corner < 3; ++corner)
                    {
                        if (static_cast<int>(triangle[corner]) == edge.v0)
                        {
                            if (static_cast<int>(primitive.compactIndexArray[(corner + 2) % 3 + litFace * 3]) == edge.v1)
                                reversed = true;
                            break;
                        }
                    }
                }
                const Vector v0 = primitive.compactVertexArray[edge.v0];
                const Vector v1 = primitive.compactVertexArray[edge.v1];
                vertexIterator.setPosition(v0);
                ++vertexIterator;
                vertexIterator.setPosition(v1);
                ++vertexIterator;
                vertexIterator.setPosition(farPoint);
                ++vertexIterator;
                primitiveCache.edgeVertices.push_back(v0);
                primitiveCache.edgeVertices.push_back(v1);
                primitiveCache.edgeVertices.push_back(farPoint);

                const Index base = static_cast<Index>(static_cast<short>(triangleCounter) * 3);
                indexData[0] = base;
                if (!reversed)
                {
                    indexData[1] = static_cast<Index>(base + 2);
                    indexData[2] = static_cast<Index>(base + 1);
                }
                else
                {
                    indexData[1] = static_cast<Index>(base + 1);
                    indexData[2] = static_cast<Index>(base + 2);
                }
                primitiveCache.edgeIndices.insert(primitiveCache.edgeIndices.end(), indexData, indexData + 3);
                indexData += 3;
                ++triangleCounter;
            }
            entry.vertexCount = 3 * triangleCounter;
            entry.indexCount = 3 * triangleCounter;
            primitiveCache.edgesValid = true;
            primitiveCache.edgeDirection = directionToLight_o;
            ++s_cacheStatistics.edgesRebuilt;
            BatchShadowStatistics::add(BatchShadowStatistics::C_shadowEdgesRebuilt);
        }
        else
        {
            // the same faces lit: the cap lists stay; the recorded triangles with this direction's far point
            const int count = static_cast<int>(primitiveCache.edgeVertices.size());
            if (!sameBits(directionToLight_o, primitiveCache.edgeDirection))
            {
                const Vector farPoint = farPointOf(directionToLight_o, cms_extrudeDistance);
                for (int i = 2; i < count; i += 3)
                    primitiveCache.edgeVertices[static_cast<size_t>(i)] = farPoint;
                primitiveCache.edgeDirection = directionToLight_o;
            }
            VertexBufferReadWriteIterator vertexIterator = entry.vertexBuffer->begin();
            const VertexBufferDescriptor &descriptor = *vertexIterator.getDescriptor();
            if (descriptor.vertexSize == static_cast<int>(sizeof(Vector)) && descriptor.offsetPosition == 0)
            {
                if (count != 0)
                    std::memcpy(vertexIterator.rawData(), primitiveCache.edgeVertices.data(), static_cast<size_t>(count) * sizeof(Vector));
            }
            else
            {
                for (int i = 0; i < count; ++i, ++vertexIterator)
                    vertexIterator.setPosition(primitiveCache.edgeVertices[static_cast<size_t>(i)]);
            }
            if (count != 0)
                std::memcpy(entry.indexBuffer->begin(), primitiveCache.edgeIndices.data(), static_cast<size_t>(count) * sizeof(Index));
            entry.vertexCount = count;
            entry.indexCount = count;
        }
    }
    return true;
}

// draws every extruded edge buffer built by extrudeShadowVolume this frame
void ShadowVolume::renderShadowVolumeEdges()
{
    for (int i = 0; i < s_numberOfEdgeBuffersUsed; ++i)
    {
        const EdgeBuffer &entry = s_edgeBuffers[static_cast<size_t>(i)];
        if (entry.vertexCount != 0)
        {
            setVertexBufferFromSystem(entry.vertexBuffer, entry.vertexCount);
            setIndexBufferFromSystem(entry.indexBuffer, entry.indexCount);
            Graphics::drawIndexedTriangleList(0, 0, entry.vertexCount, 0, entry.indexCount / 3);
        }
    }
}

void ShadowVolume::renderShadowVolumeCaps(CapMode capMode) const
{
    for (size_t i = 0; i < m_shadowPrimitiveList->size(); ++i)
    {
        const ShadowPrimitive &primitive = *(*m_shadowPrimitiveList)[i];
        if (capMode == CM_front)
        {
            if (primitive.shadowFrontIndexCount != 0)
            {
                setVertexBufferFromSystem(primitive.shadowVertexBuffer, primitive.shadowVertexBuffer->getNumberOfVertices());
                setIndexBufferFromSystem(primitive.shadowFrontIndexBuffer, primitive.shadowFrontIndexBuffer->getNumberOfIndices());
                Graphics::drawIndexedTriangleList(0, 0, primitive.shadowVertexBuffer->getNumberOfVertices(), 0, primitive.shadowFrontIndexCount / 3);
            }
        }
        else if (capMode == CM_back)
        {
            if (primitive.shadowBackIndexCount != 0)
            {
                setVertexBufferFromSystem(primitive.shadowVertexBuffer, primitive.shadowVertexBuffer->getNumberOfVertices());
                setIndexBufferFromSystem(primitive.shadowBackIndexBuffer, primitive.shadowBackIndexBuffer->getNumberOfIndices());
                Graphics::drawIndexedTriangleList(0, 0, primitive.shadowVertexBuffer->getNumberOfVertices(), 0, primitive.shadowBackIndexCount / 3);
            }
        }
    }
}
