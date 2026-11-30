// DetailAppearanceTemplate.cpp -- see DetailAppearanceTemplate.h.
#include "DetailAppearanceTemplate.h"

#include "AppearanceTemplateList.h"
#include "BoxExtent.h"
#include "ClientObjectIff.h"
#include "ClientObjectServices.h"
#include "ConfigFile.h"
#include "DetailAppearance.h"
#include "ExitChain.h"
#include "ExtentList.h"
#include "FileName.h"
#include "Fatal.h"
#include "Iff.h"
#include "IndexedTriangleList.h"
#include "ObjectExternals.h"
#include "StlportSort.h"

#include <cstring>

namespace
{
    const Tag TAG_DTLA = TAG(D, T, L, A);
    const Tag TAG_0001 = TAG(0, 0, 0, 1);
    const Tag TAG_0002 = TAG(0, 0, 0, 2);
    const Tag TAG_0003 = TAG(0, 0, 0, 3);
    const Tag TAG_0004 = TAG(0, 0, 0, 4);
    const Tag TAG_0005 = TAG(0, 0, 0, 5);
    const Tag TAG_0006 = TAG(0, 0, 0, 6);
    const Tag TAG_0007 = TAG(0, 0, 0, 7);
    const Tag TAG_INFO = TAG(I, N, F, O);
    const Tag TAG_DATA = TAG(D, A, T, A);
    const Tag TAG_CHLD = TAG(C, H, L, D);
    const Tag TAG_PIVT = TAG(P, I, V, T);
    const Tag TAG_RADR = TAG(R, A, D, R);
    const Tag TAG_TEST = TAG(T, E, S, T);
    const Tag TAG_WRIT = TAG(W, R, I, T);
    const Tag TAG_QUAD = TAG(Q, U, A, D);
    const Tag TAG_SPRT = TAG(S, P, R, T);

    bool s_installed;
    bool s_skipL0;         // the effective setting
    bool s_skipL0Argument; // the argument of install

    char *copyString(const char *text)
    {
        char *copy = new char[std::strlen(text) + 1];
        std::strcpy(copy, text);
        return copy;
    }

    // STLport comparator of the details, "a is before b" when b's far distance is smaller (farthest first)
    bool detailFarther(const DetailAppearanceTemplate::DetailInfo &a, const DetailAppearanceTemplate::DetailInfo &b)
    {
        return b.farDistance < a.farDistance;
    }

    IndexedTriangleList *loadShapeForm(Iff &iff, Tag formTag)
    {
        // FORM <tag> { CHUNK INFO { int32 hasShape }, [FORM IDTL] }
        ClientObjectIff::requireForm(iff, formTag);
        ClientObjectIff::requireChunk(iff, TAG_INFO);
        const int32_t hasShape = iff.read_int32();
        iff.exitChunk();
        IndexedTriangleList *shape = nullptr;
        if (hasShape != 0)
        {
            shape = new IndexedTriangleList;
            shape->load(iff);
        }
        iff.exitForm();
        return shape;
    }

    // AppearanceTemplate::loadFloors is protected: reach it through a thin subclass-free helper is not possible, so the loaders call it as a member
}

void DetailAppearanceTemplate::install(bool skipL0, const ConfigFile &config)
{
    s_installed = true;
    AppearanceTemplateList::assignBinding(TAG_DTLA, &DetailAppearanceTemplate::create);
    s_skipL0Argument = skipL0;
    bool defaultValue = false;
    if (!skipL0)
        defaultValue = ClientObjectHost::get().memoryManagerGetLimit() < 0x119;
    s_skipL0 = config.getKeyBool("ClientObject/DetailAppearanceTemplate", "skipL0", 0, defaultValue);
    if (s_skipL0)
        FoundationDebug::report(2, "DetailAppearanceTemplate: skipping L0\n");                                 // Report::setFlags(2); Report::printf
    ExitChain::add(&DetailAppearanceTemplate::remove, "DetailAppearanceTemplate::remove", 0, false);
}

void DetailAppearanceTemplate::remove()
{
    s_installed = false;
}

bool DetailAppearanceTemplate::getSkipL0() { return s_skipL0; }

AppearanceTemplate *DetailAppearanceTemplate::create(const char *name, Iff *iff)
{
    return new DetailAppearanceTemplate(name, iff);
}

DetailAppearanceTemplate::DetailAppearanceTemplate(const char *name, Iff *iff)
: AppearanceTemplate(name),
  m_details(new std::vector<DetailInfo>),
  m_radarShape(nullptr),
  m_testShape(nullptr),
  m_writeShape(nullptr),
  m_testModel(nullptr),
  m_writeModel(nullptr),
  m_usePivotPoint(false)
{
    load(*iff);

    if (!s_skipL0Argument && s_skipL0)
    {
        // "skip L0": drop the most detailed (last) level when there is more than one
        if (m_details->size() > 1)
        {
            DetailInfo &last = m_details->back();
            if (last.name)
            {
                delete[] last.name;
                last.name = nullptr;
            }
            if (last.appearanceTemplate)
            {
                AppearanceTemplateList::release(last.appearanceTemplate);
                last.appearanceTemplate = nullptr;
            }
            m_details->pop_back();
        }
    }
    if (m_writeShape)
        m_writeModel = ClientObjectDpvs::createMeshModel(*m_writeShape, true);
}

DetailAppearanceTemplate::~DetailAppearanceTemplate()
{
    for (size_t i = 0; i < m_details->size(); ++i)
    {
        DetailInfo &info = (*m_details)[i];
        delete[] info.name;
        info.name = nullptr;
        AppearanceTemplateList::release(info.appearanceTemplate);
        info.appearanceTemplate = nullptr;
    }
    delete m_details;
    m_details = nullptr;
    delete m_radarShape;
    delete m_testShape;
    if (m_testModel)
    {
        ClientObjectDpvs::release(m_testModel);
        m_testModel = nullptr;
    }
    delete m_writeShape;
    if (m_writeModel)
    {
        ClientObjectDpvs::release(m_writeModel);
        m_writeModel = nullptr;
    }
}

Appearance *DetailAppearanceTemplate::createAppearance() const
{
    return new DetailAppearance(this);
}

void DetailAppearanceTemplate::preloadAssets() const
{
    AppearanceTemplate::preloadAssets();
    const int count = getNumberOfDetails();
    for (int i = 0; i < count; ++i)
    {
        fetchDetail(i);
        getDetailAppearanceTemplate(i)->preloadAssets();                                                   // vtable slot 3
    }
}

int DetailAppearanceTemplate::getNumberOfDetails() const { return static_cast<int>(m_details->size()); }
const char *DetailAppearanceTemplate::getDetailName(int index) const { return (*m_details)[static_cast<size_t>(index)].name; }
const AppearanceTemplate *DetailAppearanceTemplate::getDetailAppearanceTemplate(int index) const { return (*m_details)[static_cast<size_t>(index)].appearanceTemplate; }
float DetailAppearanceTemplate::getNearDistance(int index) const { return (*m_details)[static_cast<size_t>(index)].nearDistance; }
float DetailAppearanceTemplate::getFarDistance(int index) const { return (*m_details)[static_cast<size_t>(index)].farDistance; }
const DetailAppearanceTemplate::DetailInfo &DetailAppearanceTemplate::getDetailInfo(int index) const { return (*m_details)[static_cast<size_t>(index)]; }

void DetailAppearanceTemplate::fetchDetail(int index) const
{
    DetailInfo &info = (*m_details)[static_cast<size_t>(index)];
    if (!info.appearanceTemplate)
    {
        bool reenableAsynchronousLoader = false;
        const ClientObjectHost &host = ClientObjectHost::get();
        if (!m_testModel && index == 0)
        {
            // the first level is needed right now when there is no test model: load it synchronously
            if (host.asynchronousLoaderIsEnabled())
            {
                host.asynchronousLoaderDisable();
                reenableAsynchronousLoader = true;
            }
        }
        info.appearanceTemplate = AppearanceTemplateList::fetch(info.name);
        if (reenableAsynchronousLoader)
            host.asynchronousLoaderEnable();
    }
}

Appearance *DetailAppearanceTemplate::createDetailAppearance(int index) const
{
    fetchDetail(index);
    return getDetailAppearanceTemplate(index)->createAppearance();                                         // vtable slot 1
}

DPVS::Model *DetailAppearanceTemplate::getTestModel() const
{
    ClientObjectDpvs::addReference(m_testModel);
    return m_testModel;
}

void DetailAppearanceTemplate::setTestModel(DPVS::Model *model) const
{
    if (model != m_testModel)
    {
        ClientObjectDpvs::addReference(model);
        ClientObjectDpvs::release(m_testModel);
        m_testModel = model;
    }
}

DetailAppearanceTemplate::DetailInfo *DetailAppearanceTemplate::findDetail(int index) const
{
    for (size_t i = 0; i < m_details->size(); ++i)
        if ((*m_details)[i].index == index)
            return &(*m_details)[i];
    return nullptr;
}

void DetailAppearanceTemplate::loadDetails(Iff &iff)
{
    // CHUNK INFO: { int32 index, float near, float far } repeated
    ClientObjectIff::requireChunk(iff, TAG_INFO);
    while (iff.getChunkLengthLeft() != 0)
    {
        DetailInfo info;
        info.index = iff.read_int32();
        const int32_t nearBits = iff.read_int32();
        const int32_t farBits = iff.read_int32();
        std::memcpy(&info.nearDistance, &nearBits, sizeof(float));
        std::memcpy(&info.farDistance, &farBits, sizeof(float));
        info.name = nullptr;
        info.appearanceTemplate = nullptr;
        m_details->push_back(info);
    }
    iff.exitChunk();

    // FORM DATA: CHUNK CHLD { int32 index, string appearance name } repeated
    ClientObjectIff::requireForm(iff, TAG_DATA);
    while (!iff.atEndOfForm())
    {
        ClientObjectIff::requireChunk(iff, TAG_CHLD);
        const int32_t index = iff.read_int32();
        const std::string name = iff.read_string();
        DetailInfo *const info = findDetail(index);
        if (!info)
            Fatal("DetailAppearanceTemplate: CHLD chunk for unknown detail index %d", index);
        const FileName fileName(FileName::P_appearance, name.c_str(), nullptr);
        info->name = copyString(fileName.getString());
        iff.exitChunk();
    }
    iff.exitForm();

    if (ClientObjectConfig::getDetailAppearancesWithoutSprites())
    {
        // drop the leading levels that are sprites (QUAD / SPRT forms)
        while (!m_details->empty())
        {
            std::vector<uint8_t> data;
            if (!ClientObjectHost::get().readFile((*m_details)[0].name, data))                             // Iff::open(name, false)
                break;
            Iff child(std::move(data));
            const Tag tag = child.getCurrentName();
            if (tag != TAG_QUAD && tag != TAG_SPRT)
                break;
            if (m_details->size() > 1)
                (*m_details)[1].nearDistance = (*m_details)[0].nearDistance;                               // *(records + 0x20) = *(records + 0xc)
            delete[] (*m_details)[0].name;
            if ((*m_details)[0].appearanceTemplate)
                AppearanceTemplateList::release((*m_details)[0].appearanceTemplate);
            m_details->erase(m_details->begin());
        }
    }
}

// versions 1..4 store no near distance: the near distance of a level is the far distance of the next (more detailed) one
void DetailAppearanceTemplate::fixNearDistances()
{
    std::vector<DetailInfo> &details = *m_details;
    for (size_t i = 0; i + 1 < details.size(); ++i)
        details[i].nearDistance = details[i + 1].farDistance;
    details.back().nearDistance = 0.0f;                                                                   // *(end - 8) = 0
}

// neighbouring levels overlap by detailOverlapFraction of their length, at most detailOverlapCap / 2 on each side
void DetailAppearanceTemplate::adjustOverlaps()
{
    std::vector<DetailInfo> &details = *m_details;
    const int count = static_cast<int>(details.size());
    std::vector<float> middle(static_cast<size_t>(count), 0.0f);
    std::vector<float> length(static_cast<size_t>(count), 0.0f);

    for (int i = count - 1; i >= 0; --i)
    {
        float value;
        if (i < 1)
        {
            value = details[static_cast<size_t>(i)].farDistance;
            details[static_cast<size_t>(i)].farDistance = value;
        }
        else
        {
            value = (details[static_cast<size_t>(i) - 1].nearDistance + details[static_cast<size_t>(i)].farDistance) * 0.5f;
            details[static_cast<size_t>(i)].farDistance = value;
            details[static_cast<size_t>(i) - 1].nearDistance = value;
        }
        middle[static_cast<size_t>(i)] = value;
        length[static_cast<size_t>(i)] = details[static_cast<size_t>(i)].farDistance - details[static_cast<size_t>(i)].nearDistance;
    }

    const float fraction = ClientObjectConfig::getDetailOverlapFraction();
    const float halfCap = ClientObjectConfig::getDetailOverlapCap() * 0.5f;
    for (int i = count - 1; i > 0; --i)
    {
        const float value = middle[static_cast<size_t>(i)];
        const float extendFar = fraction * length[static_cast<size_t>(i) - 1];
        details[static_cast<size_t>(i)].farDistance = value + (extendFar <= halfCap ? extendFar : halfCap);
        const float extendNear = fraction * length[static_cast<size_t>(i)];
        details[static_cast<size_t>(i) - 1].nearDistance = value - (extendNear <= halfCap ? extendNear : halfCap);
    }
}

void DetailAppearanceTemplate::loadRadar(Iff &iff) { m_radarShape = loadShapeForm(iff, TAG_RADR); }
void DetailAppearanceTemplate::loadTest(Iff &iff) { m_testShape = loadShapeForm(iff, TAG_TEST); }
void DetailAppearanceTemplate::loadWrite(Iff &iff) { m_writeShape = loadShapeForm(iff, TAG_WRIT); }

void DetailAppearanceTemplate::loadPivot(Iff &iff)
{
    ClientObjectIff::requireChunk(iff, TAG_PIVT);
    m_usePivotPoint = iff.read_uint8() != 0;
    iff.exitChunk();
}

void DetailAppearanceTemplate::load_0001(Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_0001);
    loadDetails(iff);
    iff.exitForm();
}

void DetailAppearanceTemplate::load_0002(Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_0002);
    loadDetails(iff);
    loadTest(iff);
    loadWrite(iff);
    iff.exitForm();
}

void DetailAppearanceTemplate::load_0003(Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_0003);
    loadDetails(iff);
    loadTest(iff);
    loadWrite(iff);
    loadFloors(iff);
    iff.exitForm();
}

void DetailAppearanceTemplate::load_0004(Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_0004);
    AppearanceTemplate::load(iff);
    loadDetails(iff);
    loadTest(iff);
    loadWrite(iff);
    loadFloors(iff);
    iff.exitForm();
}

void DetailAppearanceTemplate::load_0005(Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_0005);
    AppearanceTemplate::load(iff);
    loadDetails(iff);
    loadTest(iff);
    loadWrite(iff);
    iff.exitForm();
}

void DetailAppearanceTemplate::load_0006(Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_0006);
    AppearanceTemplate::load(iff);
    loadPivot(iff);
    loadDetails(iff);
    loadTest(iff);
    loadWrite(iff);
    iff.exitForm();
}

void DetailAppearanceTemplate::load_0007(Iff &iff)
{
    ClientObjectIff::requireForm(iff, TAG_0007);
    AppearanceTemplate::load(iff);
    loadPivot(iff);
    loadDetails(iff);
    loadRadar(iff);
    loadTest(iff);
    loadWrite(iff);
    iff.exitForm();
}

void DetailAppearanceTemplate::load(Iff &iff)
{
    bool fixNear = false;          // local_5: versions 1..4 store no near distances
    bool extentFromAppr = true;    // local_9: false for versions 1..5, whose extent (if any) is built from the test shape
    ClientObjectIff::requireForm(iff, TAG_DTLA);
    switch (iff.getCurrentName())
    {
        case TAG_0001: load_0001(iff); fixNear = true; extentFromAppr = false; break;
        case TAG_0002: load_0002(iff); fixNear = true; extentFromAppr = false; break;
        case TAG_0003: load_0003(iff); fixNear = true; extentFromAppr = false; break;
        case TAG_0004: load_0004(iff); fixNear = true; extentFromAppr = false; break;
        case TAG_0005: load_0005(iff); extentFromAppr = false; break;
        case TAG_0006: load_0006(iff); break;
        case TAG_0007: load_0007(iff); break;
        default:
            Fatal("DetailAppearanceTemplate::load - unsupported format");
    }
    iff.exitForm();

    // sort: farthest level first (STLport introsort, not stable)
    if (!m_details->empty())
    {
        DetailInfo *const first = &(*m_details)[0];
        StlportSort::sort(first, first + m_details->size(), &detailFarther);
    }
    if (fixNear)
        fixNearDistances();
    adjustOverlaps();
    finishLoad(extentFromAppr);
}

// argument = the original's local_9
//   extentFromAppr == true  (versions 6 / 7, the APPR form supplies the extent): without a (usable) test shape the test model is the box of the extent
//   extentFromAppr == false (versions 1..5): with a test shape the test model is the mesh and the extent is rebuilt from the test shape's vertices
void DetailAppearanceTemplate::finishLoad(bool extentFromAppr)
{
    if (!m_testShape || ClientObjectConfig::getDisableMeshTestShapes())
    {
        if (extentFromAppr)
        {
            const Extent *const extent = getExtent();
            const BoxExtent *const boxExtent = dynamic_cast<const BoxExtent *>(extent);
            if (boxExtent)
                m_testModel = ClientObjectDpvs::createBoxModel(boxExtent->getBox());
            else if (extent)
                m_testModel = ClientObjectDpvs::createBoxModel(extent->getBoundingBox());                  // (the original reads the box at +0x1c of whatever the extent is)
        }
    }
    else
    {
        m_testModel = ClientObjectDpvs::createMeshModel(*m_testShape, true);
        if (!extentFromAppr)
        {
            BoxExtent *const box = new BoxExtent;
            const std::vector<Vector> &vertices = m_testShape->getVertices();
            for (size_t i = 0; i < vertices.size(); ++i)
                box->updateMinAndMax(vertices[i]);
            box->calculateCenterAndRadius();
            setExtent(ObjectExternals::hooks().extentFetch(box));
        }
    }
}
