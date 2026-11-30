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

#include <cstdio>
#include <cstring>
#include <set>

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

    void destroyShadowPrimitive(ShadowVolume::ShadowPrimitive *p)
    {
        delete[] reinterpret_cast<unsigned char *>(p->compactVertexArray);
        p->compactVertexArray = nullptr;
        p->compactVertexCount = 0;
        delete[] reinterpret_cast<unsigned char *>(p->compactIndexArray);
        p->compactIndexArray = nullptr;
        delete[] reinterpret_cast<unsigned char *>(p->compactIndexArrayToIndexArrayMap);
        p->compactIndexArrayToIndexArrayMap = nullptr;
        p->compactIndexCount = 0;
        delete[] reinterpret_cast<unsigned char *>(p->compactFaceNormalArray);
        p->compactFaceNormalArray = nullptr;
        delete[] reinterpret_cast<unsigned char *>(p->compactFaceDotTestArray);
        p->compactFaceDotTestArray = nullptr;
        p->compactFaceCount = 0;
        delete[] reinterpret_cast<unsigned char *>(p->compactEdgeArray);
        p->compactEdgeArray = nullptr;
        p->compactEdgeCount = 0;
        delete p->shadowVertexBuffer;
        p->shadowVertexBuffer = nullptr;
        delete p->shadowFrontIndexBuffer;
        p->shadowFrontIndexBuffer = nullptr;
        delete p->shadowBackIndexBuffer;
        p->shadowBackIndexBuffer = nullptr;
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

void ProxyLocalShaderPrimitive::install() { s_proxyPool.install("ProxyLocalShaderPrimitive::ms_memoryBlockManager", 0x1c, false, 0x100, 1, 0); }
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
    const Vector &scale = (m_shadowVolume.getPrimitiveType() == ShadowVolume::PT_static) ? m_appearance.getScale() : Vector::xyz111;   // Appearance slot 19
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
    s_permanentlyDisabled = ClientObjectHost::get().memoryManagerGetLimit() < 0x177;               // MemoryManager::getLimit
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
    ObjectExternals::hooks().crashReportAddStaticText(s_crashText);
    ExitChain::add(&ShadowVolume::remove, "ShadowVolume", 0, false);
}

void ShadowVolume::remove()
{
    CrashReportInformation::removeDynamicText(s_crashText);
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
}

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
    for (size_t i = 0; i < m_shadowPrimitiveList->size(); ++i)
    {
        ShadowPrimitive *const p = (*m_shadowPrimitiveList)[i];
        destroyShadowPrimitive(p);
        delete p;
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
        const ShadowPrimitive *const p = (*m_shadowPrimitiveList)[i];
        int size = 0;
        if (p->compactIndexCount != 0)
        {
            const int vertexBytes = p->shadowVertexBuffer ? p->shadowVertexBuffer->getVertexSize() * p->shadowVertexBuffer->getNumberOfVertices() : 0;
            const int frontBytes = p->shadowFrontIndexBuffer ? p->shadowFrontIndexBuffer->getNumberOfIndices() * 2 : 0;
            const int backBytes = p->shadowBackIndexBuffer ? p->shadowBackIndexBuffer->getNumberOfIndices() * 2 : 0;
            size = backBytes + p->compactFaceCount +
                   (p->compactEdgeCount * 5 + (p->compactVertexCount + p->compactFaceCount) * 3 + p->compactIndexCount) * 4 + 0x68 + vertexBytes + frontBytes;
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
    if (numberOfVertices == 0 && numberOfIndices == 0)
        return;

    // static primitives add a primitive each call, an animating shadow volume has exactly one primitive that is refreshed
    if (m_primitiveType == PT_static || (m_primitiveType == PT_animating && m_shadowPrimitiveList->empty()))
        m_shadowPrimitiveList->push_back(new ShadowPrimitive);
    ShadowPrimitive &p = *m_shadowPrimitiveList->back();

    if (!p.compactVertexArray)
    {
        p.compactVertexArray = reinterpret_cast<Vector *>(new unsigned char[static_cast<size_t>(numberOfVertices) * sizeof(Vector)]);
        std::memset(p.compactVertexArray, 0, static_cast<size_t>(numberOfVertices) * sizeof(Vector));
        p.compactVertexCount = 0;
    }
    if (!p.compactIndexArray)
    {
        p.compactIndexArray = reinterpret_cast<Index *>(new unsigned char[static_cast<size_t>(numberOfIndices) * 2]);
        p.compactIndexCount = 0;
    }
    if (!p.compactEdgeArray)
    {
        p.compactEdgeArray = reinterpret_cast<Edge *>(new unsigned char[static_cast<size_t>(numberOfIndices) * sizeof(Edge)]);
        p.compactEdgeCount = 0;
    }

    if (m_primitiveType == PT_static)
    {
        for (int i = 0; i < numberOfIndices; ++i)
        {
            const VertexBufferReadIterator vertex = vertexBufferReadIterator + indexArray[i];
            p.compactIndexArray[p.compactIndexCount] = findOrAdd(p.compactVertexArray, p.compactVertexCount, vertex.getPosition());
            ++p.compactIndexCount;
        }
    }
    else if (m_primitiveType == PT_animating && !p.compactIndexArrayToIndexArrayMap)
    {
        p.compactIndexArrayToIndexArrayMap = reinterpret_cast<Index *>(new unsigned char[static_cast<size_t>(numberOfIndices) * 2]);
        for (int i = 0; i < numberOfIndices; ++i)
        {
            const VertexBufferReadIterator vertex = vertexBufferReadIterator + indexArray[i];
            const Index compact = findOrAdd(p.compactVertexArray, p.compactVertexCount, vertex.getPosition());
            p.compactIndexArray[p.compactIndexCount] = compact;
            ++p.compactIndexCount;
            p.compactIndexArrayToIndexArrayMap[compact] = indexArray[i];
        }
    }

    // a mesh with more than 0x10000 / 6 compact indices is dropped
    if (p.compactIndexCount * 6 > 0x10000)
    {
        delete[] reinterpret_cast<unsigned char *>(p.compactVertexArray);
        p.compactVertexArray = nullptr;
        p.compactVertexCount = 0;
        delete[] reinterpret_cast<unsigned char *>(p.compactIndexArray);
        p.compactIndexArray = nullptr;
        p.compactIndexCount = 0;
        delete[] reinterpret_cast<unsigned char *>(p.compactEdgeArray);
        p.compactEdgeArray = nullptr;
        p.compactEdgeCount = 0;
        delete[] reinterpret_cast<unsigned char *>(p.compactIndexArrayToIndexArrayMap);
        p.compactIndexArrayToIndexArrayMap = nullptr;
        return;
    }

    p.compactFaceCount = p.compactIndexCount / 3;
    if (!p.compactFaceNormalArray)
    {
        p.compactFaceNormalArray = reinterpret_cast<Vector *>(new unsigned char[static_cast<size_t>(p.compactFaceCount) * sizeof(Vector)]);
        std::memset(p.compactFaceNormalArray, 0, static_cast<size_t>(p.compactFaceCount) * sizeof(Vector));
    }
    if (!p.compactFaceDotTestArray)
        p.compactFaceDotTestArray = reinterpret_cast<bool *>(new unsigned char[static_cast<size_t>(p.compactFaceCount)]);

    // animating: the compact positions follow the current vertex data
    if (m_primitiveType == PT_animating)
    {
        for (int i = 0; i < p.compactVertexCount; ++i)
        {
            const VertexBufferReadIterator vertex = vertexBufferReadIterator + p.compactIndexArrayToIndexArrayMap[i];
            p.compactVertexArray[i] = vertex.getPosition();
        }
    }

    // the position only vertex buffer the caps are drawn from
    if ((m_primitiveType == PT_static && !p.shadowVertexBuffer) || m_primitiveType == PT_animating)
    {
        if (!p.shadowVertexBuffer)
            p.shadowVertexBuffer = new SystemVertexBuffer(positionOnlyFormat(), p.compactVertexCount);
        VertexBufferReadWriteIterator v = p.shadowVertexBuffer->begin();
        for (int i = 0; i < p.compactVertexCount; ++i, ++v)
            v.setPosition(p.compactVertexArray[i]);
    }

    if (!p.shadowFrontIndexBuffer)
        p.shadowFrontIndexBuffer = new SystemIndexBuffer(p.compactIndexCount);
    if (!p.shadowBackIndexBuffer)
        p.shadowBackIndexBuffer = new SystemIndexBuffer(p.compactIndexCount);

    // edge connectivity (once)
    if (!p.computedEdgeConnectivity)
    {
        for (int face = 0; face < p.compactFaceCount; ++face)
        {
            const int a = p.compactIndexArray[face * 3];
            const int b = p.compactIndexArray[face * 3 + 1];
            const int c = p.compactIndexArray[face * 3 + 2];
            addEdge(p.compactEdgeArray, p.compactEdgeCount, a, b, face);
            addEdge(p.compactEdgeArray, p.compactEdgeCount, b, c, face);
            addEdge(p.compactEdgeArray, p.compactEdgeCount, c, a, face);
        }
        p.computedEdgeConnectivity = true;
    }

    // face normals (not normalised): n = (a - c) x (b - a) evaluated with the register rounding
    const X87::Rounder rd;
    for (int face = 0; face < p.compactFaceCount; ++face)
    {
        const Vector &a = p.compactVertexArray[p.compactIndexArray[face * 3]];
        const Vector &b = p.compactVertexArray[p.compactIndexArray[face * 3 + 1]];
        const Vector &c = p.compactVertexArray[p.compactIndexArray[face * 3 + 2]];
        const float acx = f(rd(d(a.x) - c.x));
        const float acy = f(rd(d(a.y) - c.y));
        const double acz = rd(d(a.z) - c.z);
        const double bax = rd(d(b.x) - a.x);
        const double bay = rd(d(b.y) - a.y);
        const double baz = rd(d(b.z) - a.z);
        Vector &n = p.compactFaceNormalArray[face];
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
            const ContainedByProperty *const containedBy = object->getContainedByProperty();   // Object slot 8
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

    const Sphere *const sphere = appearance->getSphere();                            // Appearance slot 2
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
void ShadowVolume::extrudeShadowVolume(const Vector &directionToLight_o) const
{
    using SpecialSupport::d;
    using SpecialSupport::f;
    std::snprintf(s_crashText, sizeof(s_crashText), "ShadowVolume: %s\n", m_debugName ? m_debugName : "");
    s_numberOfEdgeBuffersUsed = 0;

    const X87::Rounder rd;
    for (size_t primitiveIndex = 0; primitiveIndex < m_shadowPrimitiveList->size(); ++primitiveIndex)
    {
        ShadowPrimitive &p = *(*m_shadowPrimitiveList)[primitiveIndex];
        if (p.compactIndexCount == 0)
            continue;

        // which faces look towards the light: dot >= 0 with the sum (nz*dz + ny*dy) + nx*dx
        for (int face = 0; face < p.compactFaceCount; ++face)
        {
            const Vector &n = p.compactFaceNormalArray[face];
            const double dot = rd(rd(rd(d(n.z) * directionToLight_o.z) + rd(d(n.y) * directionToLight_o.y)) + rd(d(n.x) * directionToLight_o.x));
            p.compactFaceDotTestArray[face] = 0.0 <= dot;
        }

        // the cap index lists
        Index *front = p.shadowFrontIndexBuffer->begin();
        Index *back = p.shadowBackIndexBuffer->begin();
        p.shadowFrontIndexCount = 0;
        p.shadowBackIndexCount = 0;
        for (int face = 0; face < p.compactFaceCount; ++face)
        {
            const Index *const triangle = p.compactIndexArray + face * 3;
            if (!p.compactFaceDotTestArray[face])
            {
                back[0] = triangle[0];
                back[1] = triangle[1];
                back[2] = triangle[2];
                back += 3;
                p.shadowBackIndexCount += 3;
            }
            else
            {
                front[0] = triangle[0];
                front[1] = triangle[1];
                front[2] = triangle[2];
                front += 3;
                p.shadowFrontIndexCount += 3;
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
        for (int edgeIndex = 0; edgeIndex < p.compactEdgeCount; ++edgeIndex)
        {
            const Edge &edge = p.compactEdgeArray[edgeIndex];
            const bool face0Lit = p.compactFaceDotTestArray[edge.face[0]];
            const bool silhouette = (edge.numberOfFaces == 1 && face0Lit) || (edge.numberOfFaces == 2 && face0Lit != p.compactFaceDotTestArray[edge.face[1]]);
            if (!silhouette)
                continue;

            // does the lit face traverse the edge in the opposite direction (flips the winding of the extruded triangle)
            bool reversed = false;
            if (edge.numberOfFaces == 2)
            {
                const int litFace = face0Lit ? edge.face[0] : edge.face[1];
                const Index *const triangle = p.compactIndexArray + litFace * 3;
                for (int corner = 0; corner < 3; ++corner)
                {
                    if (static_cast<int>(triangle[corner]) == edge.v0)
                    {
                        if (static_cast<int>(p.compactIndexArray[(corner + 2) % 3 + litFace * 3]) == edge.v1)
                            reversed = true;
                        break;
                    }
                }
            }

            const Vector v0 = p.compactVertexArray[edge.v0];
            const Vector v1 = p.compactVertexArray[edge.v1];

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
        const ShadowPrimitive &p = *(*m_shadowPrimitiveList)[i];
        if (capMode == CM_front)
        {
            if (p.shadowFrontIndexCount != 0)
            {
                setVertexBufferFromSystem(p.shadowVertexBuffer, p.shadowVertexBuffer->getNumberOfVertices());
                setIndexBufferFromSystem(p.shadowFrontIndexBuffer, p.shadowFrontIndexBuffer->getNumberOfIndices());
                Graphics::drawIndexedTriangleList(0, 0, p.shadowVertexBuffer->getNumberOfVertices(), 0, p.shadowFrontIndexCount / 3);
            }
        }
        else if (capMode == CM_back)
        {
            if (p.shadowBackIndexCount != 0)
            {
                setVertexBufferFromSystem(p.shadowVertexBuffer, p.shadowVertexBuffer->getNumberOfVertices());
                setIndexBufferFromSystem(p.shadowBackIndexBuffer, p.shadowBackIndexBuffer->getNumberOfIndices());
                Graphics::drawIndexedTriangleList(0, 0, p.shadowVertexBuffer->getNumberOfVertices(), 0, p.shadowBackIndexCount / 3);
            }
        }
    }
}
