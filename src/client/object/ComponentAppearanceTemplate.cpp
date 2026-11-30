// ComponentAppearanceTemplate.cpp -- see ComponentAppearanceTemplate.h.
#include "ComponentAppearanceTemplate.h"

#include "AppearanceTemplateList.h"
#include "BoxExtent.h"
#include "ClientObjectIff.h"
#include "ClientObjectServices.h"
#include "ComponentAppearance.h"
#include "ExitChain.h"
#include "FileName.h"
#include "Fatal.h"
#include "Iff.h"
#include "IndexedTriangleList.h"
#include "X87Precision.h"

namespace
{
    const Tag TAG_CMPA = TAG(C, M, P, A);
    const Tag TAG_0001 = TAG(0, 0, 0, 1);
    const Tag TAG_0002 = TAG(0, 0, 0, 2);
    const Tag TAG_0003 = TAG(0, 0, 0, 3);
    const Tag TAG_0004 = TAG(0, 0, 0, 4);
    const Tag TAG_0005 = TAG(0, 0, 0, 5);
    const Tag TAG_PART = TAG(P, A, R, T);
    const Tag TAG_RADR = TAG(R, A, D, R);
    const Tag TAG_INFO = TAG(I, N, F, O);

    bool s_installed;

    // degrees to radians as the original multiplies: fld pi; fmul degrees; fmul 0.0055555557; fstp float.  Both products are rounded to the
    // precision control (24 bits in the retail client) before the final store as a float.
    inline float degreesToRadians(float degrees)
    {
        const X87::Rounder rd;
        return static_cast<float>(rd(rd(static_cast<double>(3.1415927f) * degrees) * 0.0055555557f));
    }
}

void ComponentAppearanceTemplate::install()
{
    s_installed = true;
    AppearanceTemplateList::assignBinding(TAG_CMPA, &ComponentAppearanceTemplate::create);
    ExitChain::add(&ComponentAppearanceTemplate::remove, "ComponentAppearanceTemplate::remove", 0, false);
}

void ComponentAppearanceTemplate::remove()
{
    s_installed = false;
}

AppearanceTemplate *ComponentAppearanceTemplate::create(const char *name, Iff *iff)
{
    return new ComponentAppearanceTemplate(name, iff);
}

ComponentAppearanceTemplate::ComponentAppearanceTemplate(const char *name, Iff *iff)
: AppearanceTemplate(name),
  m_parts(new std::vector<Part>),
  m_testModel(nullptr),
  m_radarShape(nullptr)
{
    load(*iff);
}

ComponentAppearanceTemplate::~ComponentAppearanceTemplate()
{
    for (int i = 0; i < getNumberOfParts(); ++i)
        AppearanceTemplateList::release(getPartAppearanceTemplate(i));
    m_parts->clear();
    delete m_parts;
    m_parts = nullptr;
    if (m_testModel)
    {
        ClientObjectDpvs::release(m_testModel);
        m_testModel = nullptr;
    }
    delete m_radarShape;
    m_radarShape = nullptr;
}

Appearance *ComponentAppearanceTemplate::createAppearance() const
{
    return new ComponentAppearance(this);
}

void ComponentAppearanceTemplate::preloadAssets() const
{
    AppearanceTemplate::preloadAssets();
    const int count = getNumberOfParts();
    for (int i = 0; i < count; ++i)
        getPartAppearanceTemplate(i)->preloadAssets();                                                   // vtable slot 3
}

int ComponentAppearanceTemplate::getNumberOfParts() const { return static_cast<int>(m_parts->size()); }
const ComponentAppearanceTemplate::Part &ComponentAppearanceTemplate::getPart(int index) const { return (*m_parts)[static_cast<size_t>(index)]; }
const AppearanceTemplate *ComponentAppearanceTemplate::getPartAppearanceTemplate(int index) const { return getPart(index).appearanceTemplate; }
const Transform &ComponentAppearanceTemplate::getPartTransform(int index) const { return getPart(index).transform; }

DPVS::Model *ComponentAppearanceTemplate::getTestModel() const
{
    ClientObjectDpvs::addReference(m_testModel);
    return m_testModel;
}

void ComponentAppearanceTemplate::setTestModel(DPVS::Model *model) const
{
    if (model != m_testModel)
    {
        ClientObjectDpvs::addReference(model);
        ClientObjectDpvs::release(m_testModel);
        m_testModel = model;
    }
}

// the box model of the extent when it is a box
void ComponentAppearanceTemplate::loadTestModel()
{
    const Extent *const extent = getExtent();
    if (extent)
    {
        const BoxExtent *const boxExtent = dynamic_cast<const BoxExtent *>(extent);                      // extent, 0, Extent, BoxExtent, 0
        if (boxExtent)
            m_testModel = ClientObjectDpvs::createBoxModel(boxExtent->getBox());
    }
}

// FORM RADR { CHUNK INFO { int32 hasShape }, [FORM IDTL] }
void ComponentAppearanceTemplate::loadRadar(Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_RADR);
    ClientObjectIff::requireChunk(iff, TAG_INFO);
    const int32_t hasShape = iff.read_int32();
    iff.exitChunk();
    if (hasShape != 0)
    {
        m_radarShape = new IndexedTriangleList;
        m_radarShape->load(iff);
    }
    iff.exitForm();
}

// CHUNK PART { string appearance name, transform }
void ComponentAppearanceTemplate::loadParts(Iff &iff)
{
    while (!iff.atEndOfForm())
    {
        ClientObjectIff::requireChunk(iff, TAG_PART);
        const std::string name = iff.read_string();
        Part part;
        part.appearanceTemplate = AppearanceTemplateList::fetch(FileName(FileName::P_appearance, name.c_str(), nullptr).getString());
        part.transform = ClientObjectIff::readTransform(iff);
        m_parts->push_back(part);
        iff.exitChunk();
    }
}

// CHUNK PART { string appearance name, vector position, float yaw, float pitch, float roll } (degrees)
void ComponentAppearanceTemplate::loadParts_0001(Iff &iff)
{
    while (!iff.atEndOfForm())
    {
        ClientObjectIff::requireChunk(iff, TAG_PART);
        const std::string name = iff.read_string();
        Part part;
        part.transform = Transform();
        part.appearanceTemplate = AppearanceTemplateList::fetch(FileName(FileName::P_appearance, name.c_str(), nullptr).getString());
        const Vector position = ClientObjectIff::readVector(iff);
        part.transform.matrix[0][3] = position.x;
        part.transform.matrix[1][3] = position.y;
        part.transform.matrix[2][3] = position.z;
        const float yaw = iff.read_float();
        part.transform.yaw_l(degreesToRadians(yaw));
        const float pitch = iff.read_float();
        part.transform.pitch_l(degreesToRadians(pitch));
        const float roll = iff.read_float();
        part.transform.roll_l(degreesToRadians(roll));
        m_parts->push_back(part);
        iff.exitChunk();
    }
}

void ComponentAppearanceTemplate::load_0001(Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_0001);
    loadParts_0001(iff);
    iff.exitForm();
}

void ComponentAppearanceTemplate::load_0002(Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_0002);
    loadParts(iff);
    iff.exitForm();
}

void ComponentAppearanceTemplate::load_0003(Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_0003);
    AppearanceTemplate::load(iff);
    loadParts(iff);
    iff.exitForm();
}

void ComponentAppearanceTemplate::load_0004(Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_0004);
    AppearanceTemplate::load(iff);
    loadParts(iff);
    loadTestModel();
    iff.exitForm();
}

void ComponentAppearanceTemplate::load_0005(Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_0005);
    AppearanceTemplate::load(iff);
    loadRadar(iff);
    loadParts(iff);
    loadTestModel();
    iff.exitForm();
}

void ComponentAppearanceTemplate::load(Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_CMPA);
    switch (iff.getCurrentName())
    {
        case TAG_0001: load_0001(iff); break;
        case TAG_0002: load_0002(iff); break;
        case TAG_0003: load_0003(iff); break;
        case TAG_0004: load_0004(iff); break;
        case TAG_0005: load_0005(iff); break;
        default:
            Fatal("ComponentAppearanceTemplate::load - unsupported format");
    }
    iff.exitForm();
}
