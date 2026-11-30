// MeshAppearanceTemplate.cpp -- see MeshAppearanceTemplate.h.
#include "MeshAppearanceTemplate.h"

#include "AppearanceTemplateList.h"
#include "AxialBox.h"
#include "BoxExtent.h"
#include "ClientObjectIff.h"
#include "CrashReportInformation.h"
#include "ClientObjectServices.h"
#include "ConfigFile.h"
#include "ContainedByProperty.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Iff.h"
#include "IndexedTriangleList.h"
#include "MeshAppearance.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "Shader.h"
#include "ShaderPrimitiveSetTemplate.h"
#include "X87Precision.h"

#include <cstdio>

namespace
{
    const Tag TAG_MESH = TAG(M, E, S, H);
    const Tag TAG_0002 = TAG(0, 0, 0, 2);
    const Tag TAG_0003 = TAG(0, 0, 0, 3);
    const Tag TAG_0004 = TAG(0, 0, 0, 4);
    const Tag TAG_0005 = TAG(0, 0, 0, 5);
    const Tag TAG_CNTR = TAG(C, N, T, R);
    const Tag TAG_RADI = TAG(R, A, D, I);

    char s_crashText[0x208];                       // registered with CrashReportInformation::addStaticText by install
    bool s_disableShadowVolumeStreamerDetector;    // written, never read in the image
    bool s_disableShadowVolumeStreamerDetection;   // config key "disableShadowVolumeStreamerDetector", never read in the image
    int  s_maximumNumberOfShaders = 10;            // config key "maximumNumberOfShaders", never read in the image

}

// ---------------------------------------------------------------------------------------------------------------------------------
void MeshAppearanceTemplate::install(const ConfigFile &config)
{
    AppearanceTemplateList::assignBinding(TAG_MESH, &MeshAppearanceTemplate::create);
    s_crashText[0] = '\0';
    ObjectExternals::hooks().crashReportAddStaticText(s_crashText);
    s_maximumNumberOfShaders = config.getKeyInt(ClientObjectConfig::getSection(), "maximumNumberOfShaders", 0, 10);
    s_disableShadowVolumeStreamerDetection = config.getKeyBool(ClientObjectConfig::getSection(), "disableShadowVolumeStreamerDetector", 0, false);
    ExitChain::add(&MeshAppearanceTemplate::remove, "MeshAppearanceTemplate", 0, false);
}

// The original removes the crash report text (CrashReportInformation::removeDynamicText) and then the 'MESH' template binding; the binding is not
// removed here.
void MeshAppearanceTemplate::remove()
{
    CrashReportInformation::removeDynamicText(s_crashText);
}

void MeshAppearanceTemplate::setDisableShadowVolumeStreamerDetector(bool disable)
{
    s_disableShadowVolumeStreamerDetector = disable;
}

const char *MeshAppearanceTemplate::getCrashReportText() { return s_crashText; }

AppearanceTemplate *MeshAppearanceTemplate::create(const char *name, Iff *iff)
{
    return new MeshAppearanceTemplate(name, iff);
}

MeshAppearanceTemplate::MeshAppearanceTemplate(const char *name, Iff *iff)
: AppearanceTemplate(name),
  m_dataReferenceCount(0),
  m_loadRequested(false),
  m_sphere(),
  m_shaderPrimitiveSetTemplate(nullptr),
  m_testModel(nullptr),
  m_shadowVolume(nullptr),
  m_appearances(nullptr)
{
    if (iff)
        load(*iff);
}

MeshAppearanceTemplate::~MeshAppearanceTemplate()
{
    if (!m_shaderPrimitiveSetTemplate)
        ClientObjectHost::get().asynchronousLoaderRemove(&MeshAppearanceTemplate::loadFromFileCallback, this);
    else
    {
        delete m_shaderPrimitiveSetTemplate;                                                                     // free
        m_shaderPrimitiveSetTemplate = nullptr;
    }
    if (m_testModel)
    {
        ClientObjectDpvs::release(m_testModel);                                                                  // DPVS::ReferenceCount::release
        m_testModel = nullptr;
    }
    if (m_shadowVolume)
        ClientObjectHost::get().shadowVolumeDestroy(m_shadowVolume);                                             // free
    m_shadowVolume = nullptr;
    delete m_appearances;
    m_appearances = nullptr;
}

void MeshAppearanceTemplate::loadFromFileCallback(void *data)
{
    static_cast<MeshAppearanceTemplate *>(data)->loadFromFile();
}

ShaderPrimitiveSetTemplate *MeshAppearanceTemplate::getShaderPrimitiveSetTemplate() { return m_shaderPrimitiveSetTemplate; }
const ShaderPrimitiveSetTemplate *MeshAppearanceTemplate::getShaderPrimitiveSetTemplate() const { return m_shaderPrimitiveSetTemplate; }

Appearance *MeshAppearanceTemplate::createAppearance() const
{
    MeshAppearanceTemplate *const self = const_cast<MeshAppearanceTemplate *>(this);
    if (!m_shaderPrimitiveSetTemplate && !m_loadRequested)
    {
        if (!ClientObjectHost::get().asynchronousLoaderIsEnabled())
            self->loadFromFile();
        else
        {
            self->m_loadRequested = true;
            ClientObjectHost::get().asynchronousLoaderAdd(getName(), &MeshAppearanceTemplate::loadFromFileCallback, self);
        }
    }

    MeshAppearance *const appearance = new MeshAppearance(this);
    if (!m_shaderPrimitiveSetTemplate)
    {
        if (!self->m_appearances)
            self->m_appearances = new std::vector<MeshAppearance *>;
        self->m_appearances->push_back(appearance);
    }
    return appearance;
}

void MeshAppearanceTemplate::garbageCollect() const
{
    MeshAppearanceTemplate *const self = const_cast<MeshAppearanceTemplate *>(this);
    if (self->m_shadowVolume)
    {
        ClientObjectHost::get().shadowVolumeDestroy(self->m_shadowVolume);
        self->m_shadowVolume = nullptr;
    }
}

void MeshAppearanceTemplate::incrementDataReference()
{
    ++m_dataReferenceCount;
}

// the last appearance drops the heavy data; the next createAppearance loads it again
void MeshAppearanceTemplate::decrementDataReference()
{
    --m_dataReferenceCount;
    if (m_dataReferenceCount < 1)
    {
        m_loadRequested = false;
        if (!m_shaderPrimitiveSetTemplate)
            ClientObjectHost::get().asynchronousLoaderRemove(&MeshAppearanceTemplate::loadFromFileCallback, this);
        else
        {
            delete m_shaderPrimitiveSetTemplate;
            m_shaderPrimitiveSetTemplate = nullptr;
        }
        if (m_testModel)
        {
            ClientObjectDpvs::release(m_testModel);
            m_testModel = nullptr;
        }
        if (m_shadowVolume)
            ClientObjectHost::get().shadowVolumeDestroy(m_shadowVolume);
        m_shadowVolume = nullptr;
        if (m_appearances)
        {
            delete m_appearances;                                             // free
        }
        m_appearances = nullptr;
        setExtent(nullptr);
        setCollisionExtent(nullptr);
    }
}

// the found entry is overwritten by the last entry and the vector shrinks by one.  When the appearance is not in the list the original
// still copies the last entry over the end() slot and shrinks, which drops the last entry; reproduced.
void MeshAppearanceTemplate::removeAppearance(MeshAppearance *appearance)
{
    if (!m_appearances || m_appearances->empty())
        return;
    std::vector<MeshAppearance *> &list = *m_appearances;
    size_t found = list.size();
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i] == appearance)
        {
            found = i;
            break;
        }
    if (found < list.size())
        list[found] = list.back();
    list.pop_back();
}

// CNTR (center) and RADI (radius) chunks of the old sphere
void MeshAppearanceTemplate::loadSphere(Iff &iff)
{
    ClientObjectIff::requireChunk(iff, TAG_CNTR);
    const Vector center = ClientObjectIff::readVector(iff);
    iff.exitChunk();
    ClientObjectIff::requireChunk(iff, TAG_RADI);
    const float radius = iff.read_float();
    iff.exitChunk();
    m_sphere = Sphere(center, radius);
}

// opens the .msh through the VFS, loads it and finishes the appearances that were created while the data was missing
void MeshAppearanceTemplate::loadFromFile()
{
    std::snprintf(s_crashText, 0x207, "MeshAppearanceTemplate: %s\n", getName());
    std::vector<uint8_t> data;
    if (!ClientObjectHost::get().readFile(getName(), data))                                                    // Iff::open(name, false)
        Fatal("MeshAppearanceTemplate: could not open %s", getName());
    Iff iff(std::move(data));
    load(iff);

    if (m_appearances)
    {
        std::vector<MeshAppearance *> pending;
        pending.swap(*m_appearances);                                                                          // (the original walks the vector, then deletes it)
        for (size_t i = 0; i < pending.size(); ++i)
            pending[i]->initializeShaderPrimitiveSet();
        delete m_appearances;
        m_appearances = nullptr;
    }
    s_crashText[0] = '\0';
}

void MeshAppearanceTemplate::load(Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_MESH);
    switch (iff.getCurrentName())
    {
        case TAG_0002: load_0002(iff); break;
        case TAG_0003: load_0003(iff); break;
        case TAG_0004: load_0004(iff); break;
        case TAG_0005: load_0005(iff); break;
        default: break;    // the shipped build only fetches the form name for its (compiled out) fatal message
    }
    iff.exitForm();

    // test model: the box of a BoxExtent, else the bounding sphere
    const Extent *const extent = getExtent();
    if (extent)
    {
        const BoxExtent *const boxExtent = dynamic_cast<const BoxExtent *>(extent);                              // extent, 0, Extent, BoxExtent, 0
        if (boxExtent)
            m_testModel = ClientObjectDpvs::createBoxModel(boxExtent->getBox());
    }
    if (!m_testModel)
        m_testModel = ClientObjectDpvs::createSphereModel(m_sphere);
}

void MeshAppearanceTemplate::loadVersionedSphereAndPrimitives(Iff &iff, Tag version)
{
    ClientObjectIff::requireForm(iff, version);
    m_shaderPrimitiveSetTemplate = new ShaderPrimitiveSetTemplate(getName(), iff);
    loadSphere(iff);
    iff.exitForm();
    loadExtents(iff);
    loadHardpoints(iff);
}

void MeshAppearanceTemplate::load_0002(Iff &iff) { loadVersionedSphereAndPrimitives(iff, TAG_0002); }

void MeshAppearanceTemplate::load_0003(Iff &iff) { loadVersionedSphereAndPrimitives(iff, TAG_0003); }

// identical bodies: the sphere is the extent's sphere
static void copyExtentSphere(const Extent *extent, Sphere &sphere)
{
    if (extent)
        sphere = extent->getSphere();                                                                            // *(this + 0x28..0x34) = *(extent + 8..0x14)
}

void MeshAppearanceTemplate::load_0004(Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_0004);
    AppearanceTemplate::load(iff);
    copyExtentSphere(getExtent(), m_sphere);
    m_shaderPrimitiveSetTemplate = new ShaderPrimitiveSetTemplate(getName(), iff);
    iff.exitForm();
}

void MeshAppearanceTemplate::load_0005(Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_0005);
    AppearanceTemplate::load(iff);
    copyExtentSphere(getExtent(), m_sphere);
    m_shaderPrimitiveSetTemplate = new ShaderPrimitiveSetTemplate(getName(), iff);
    iff.exitForm();
}

// builds (once) and renders the shadow volume of an appearance whose owner casts mesh shadows
void MeshAppearanceTemplate::prepareShadowVolume(MeshAppearance *appearance, bool usesVertexShader)
{
    if (!m_shaderPrimitiveSetTemplate)
        return;
    const ClientObjectHost &host = ClientObjectHost::get();
    if (!host.shadowRenderShadows() || !host.shadowManagerFlag() || !host.shadowMeshShadows() || !host.shadowVolumetricUsable())
    {
        if (m_shadowVolume)
        {
            host.shadowVolumeDestroy(m_shadowVolume);
            m_shadowVolume = nullptr;
        }
        return;
    }

    Object *const owner = appearance->getOwner();
    if (!owner)
        return;
    if (host.shadowSkeletalShadowsIsZero() || host.shadowSkeletalShadowsIsOne())
    {
        // an owner that is contained by another object (carried, worn) casts no shadow of its own
        const ContainedByProperty *const containedBy = owner->getContainedByProperty();                          // vtable slot 8 (+0x20)
        if (containedBy && containedBy->getContainedBy())
            return;
    }

    if (!m_shadowVolume)
    {
        m_shadowVolume = host.shadowVolumeCreate(usesVertexShader, getName());                                   // volume, usesVertexShader, 0, name
        for (int i = 0; i < m_shaderPrimitiveSetTemplate->getNumberOfLocalShaderPrimitiveTemplates(); ++i)
        {
            const ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate *const primitive = m_shaderPrimitiveSetTemplate->getLocalShaderPrimitiveTemplate(i);
            const ShaderTemplate *const shaderTemplate = primitive->getShaderTemplate();
            if (shaderTemplate && shaderTemplate->castsShadows() && !shaderTemplate->containsPrecalculatedVertexLighting())   // slots 6 and 7
                host.shadowVolumeAddPrimitive(m_shadowVolume, primitive->getVertexBuffer(), primitive->getIndexBuffer());
        }
    }
    host.shadowVolumeRender(m_shadowVolume, owner, appearance);
}

// touches the grid cell of every vertex of the floor triangles that overlap the blob's box
void MeshAppearanceTemplate::renderShadowBlob(const Vector &position_o, float radius) const
{
    if (!m_shaderPrimitiveSetTemplate || !(0.25f <= radius))
        return;
    if (radius < 0.0f)
        WarningStrictFatal("Sphere has negative radius");

    const ClientObjectHost &host = ClientObjectHost::get();
    const int count = m_shaderPrimitiveSetTemplate->getNumberOfLocalShaderPrimitiveTemplates();
    for (int index = 0; index < count; ++index)
    {
        const ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate *const primitive = m_shaderPrimitiveSetTemplate->getLocalShaderPrimitiveTemplate(index);
        const std::vector<uint16_t> *const floorTriangles = primitive->getFloorTriangles();
        if (!floorTriangles)
            continue;
        uint32_t triangleCount = static_cast<uint32_t>(floorTriangles->size()) / 3;
        if (triangleCount == 0)
            continue;
        const BoxExtent *const extent = primitive->getCollisionExtent();
        if (!extent)
            continue;
        const Sphere &sphere = extent->getSphere();                                                              // extent + 8 (center), + 0x14 (radius)
        // x87 order: the differences, the reach and the sums stay in registers, (dz*dz + dy*dy) + dx*dx (X87Precision.h)
        const X87::Rounder rd;
        const double dx = rd(static_cast<double>(sphere.getCenter().x) - position_o.x);
        const double dy = rd(static_cast<double>(sphere.getCenter().y) - position_o.y);
        const double dz = rd(static_cast<double>(sphere.getCenter().z) - position_o.z);
        const double reach = rd(static_cast<double>(radius) + sphere.getRadius());
        const double distanceSquared = rd(rd(rd(dz * dz) + rd(dy * dy)) + rd(dx * dx));
        if (!(distanceSquared < rd(reach * reach)))
            continue;
        const IndexedTriangleList *const triangleList = primitive->getIndexedTriangleList();
        if (!triangleList)
            continue;

        const std::vector<Vector> &vertices = triangleList->getVertices();
        const AxialBox blobBox(Vector(position_o.x - radius, position_o.y - radius, position_o.z - radius),
                               Vector(radius + position_o.x, radius + position_o.y, radius + position_o.z));
        const float inverseRadius = 1.0f / radius;
        const uint16_t *indices = floorTriangles->data();
        AxialBox triangleBox;
        for (; triangleCount != 0; --triangleCount)
        {
            const Vector &v0 = vertices[indices[0]];
            const Vector &v1 = vertices[indices[1]];
            const Vector &v2 = vertices[indices[2]];
            indices += 3;
            triangleBox.clear();
            triangleBox.add(v0);
            triangleBox.add(v1);
            triangleBox.add(v2);
            if (triangleBox.intersects(blobBox))
            {
                // the vertex with its blob texture coordinates ((x - px) / r + 0.5, (z - pz) / r + 0.5), passed as floats (fstp dword [esp])
                const Vector *const triangle[3] = { &v0, &v1, &v2 };
                for (int corner = 0; corner < 3; ++corner)
                {
                    const Vector &v = *triangle[corner];
                    const float u = static_cast<float>(rd(rd(rd(static_cast<double>(v.x) - position_o.x) * inverseRadius) + 0.5));
                    const float w = static_cast<float>(rd(rd(rd(static_cast<double>(v.z) - position_o.z) * inverseRadius) + 0.5));
                    host.shadowBlobTouchVertex(&v.x, u, w);
                }
            }
        }
    }
}

void MeshAppearanceTemplate::deleteFloorTriangles() const
{
    if (!m_shaderPrimitiveSetTemplate)
        return;
    for (int i = 0; i < m_shaderPrimitiveSetTemplate->getNumberOfLocalShaderPrimitiveTemplates(); ++i)
        const_cast<ShaderPrimitiveSetTemplate::LocalShaderPrimitiveTemplate *>(m_shaderPrimitiveSetTemplate->getLocalShaderPrimitiveTemplate(i))->deleteFloorTriangles();
}
