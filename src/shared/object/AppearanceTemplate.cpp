// AppearanceTemplate.cpp -- see AppearanceTemplate.h.
#include "AppearanceTemplate.h"

#include "Appearance.h"
#include "AppearanceTemplateList.h"
#include "CrcStrings.h"
#include "CrashReportInformation.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Hardpoint.h"
#include "Iff.h"
#include "ObjectExternals.h"
#include "StlportSort.h"
#include "Tag.h"

#include <cstddef>
#include <cstdio>
#include <cstring>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    const Tag TAG_APPR = TAG_STR("APPR");
    const Tag TAG_0001 = TAG_STR("0001");
    const Tag TAG_0002 = TAG_STR("0002");
    const Tag TAG_0003 = TAG_STR("0003");
    const Tag TAG_HPTS = TAG_STR("HPTS");
    const Tag TAG_HPNT = TAG_STR("HPNT");
    const Tag TAG_FLOR = TAG_STR("FLOR");
    const Tag TAG_DATA = TAG_STR("DATA");

    char s_lastCreated[520];

    // Exit-chain handler. The original also removes the 'APPR' template binding here; this one only removes the crash report text.
    void removeLastCreatedText() { CrashReportInformation::removeDynamicText(s_lastCreated); }
}

struct AppearanceTemplate::PreloadManager
{
    explicit PreloadManager(const AppearanceTemplate &appearanceTemplate)
    : m_floor(nullptr)
    {
        if (appearanceTemplate.m_floorName)
            m_floor = ObjectExternals::hooks().floorMeshFetch(appearanceTemplate.m_floorName);
    }

    void release()
    {
        if (m_floor)
        {
            ObjectExternals::hooks().floorMeshRelease(m_floor);
            m_floor = nullptr;
        }
    }

    const FloorMesh *m_floor;
};

void AppearanceTemplate::install()
{
    AppearanceTemplateList::assignBinding(TAG_APPR, &AppearanceTemplate::create);
    s_lastCreated[0] = '\0';
    ObjectExternals::hooks().crashReportAddDynamicText(s_lastCreated);
    ExitChain::add(&removeLastCreatedText, "AppearanceTemplateList::remove", 0, false);
}

AppearanceTemplate *AppearanceTemplate::create(const char *newName, Iff *iff)
{
    AppearanceTemplate *const appearanceTemplate = new AppearanceTemplate(newName);
    appearanceTemplate->load(*iff);
    return appearanceTemplate;
}

const char *AppearanceTemplate::getLastCreatedDebugText()
{
    return s_lastCreated;
}

AppearanceTemplate::AppearanceTemplate(const char *newName)
: m_referenceCount(0),
  m_crcName(new CrcLowerString(newName)),
  m_extent(nullptr),
  m_collisionExtent(nullptr),
  m_hardpoints(nullptr),
  m_floorName(nullptr),
  m_preloadManager(nullptr)
{
    SWG_ORIGINAL_LAYOUT(offsetof(AppearanceTemplate, m_referenceCount) == 0x04 && offsetof(AppearanceTemplate, m_crcName) == 0x08 &&
                      offsetof(AppearanceTemplate, m_extent) == 0x0c && offsetof(AppearanceTemplate, m_collisionExtent) == 0x10 &&
                      offsetof(AppearanceTemplate, m_hardpoints) == 0x14 && offsetof(AppearanceTemplate, m_floorName) == 0x18 &&
                      offsetof(AppearanceTemplate, m_preloadManager) == 0x1c,
                        "AppearanceTemplate layout recovered");
    // the format ends in a newline
    _snprintf(s_lastCreated, 519, "AppearanceTemplate: %s\n", newName ? newName : "<NULL>");
    s_lastCreated[519] = '\0';
}

AppearanceTemplate::~AppearanceTemplate()
{
    delete m_crcName;

    ObjectExternals::hooks().extentRelease(m_extent);
    m_extent = nullptr;
    ObjectExternals::hooks().extentRelease(m_collisionExtent);
    m_collisionExtent = nullptr;

    if (m_hardpoints)
    {
        for (HardpointList::iterator i = m_hardpoints->begin(); i != m_hardpoints->end(); ++i)
            delete *i;                                           // operator delete
        delete m_hardpoints;
        m_hardpoints = nullptr;
    }

    delete[] m_floorName;                                        // operator delete

    if (m_preloadManager)
    {
        m_preloadManager->release();
        delete m_preloadManager;
        m_preloadManager = nullptr;
    }
}

Appearance *AppearanceTemplate::createAppearance() const
{
    return new Appearance(this);
}

void AppearanceTemplate::drawDebugShapes(DebugShapeRenderer *) const {}

void AppearanceTemplate::preloadAssets() const
{
    if (!m_preloadManager)
        m_preloadManager = new PreloadManager(*this);
}

void AppearanceTemplate::preloadAssetsLight() const {}

void AppearanceTemplate::garbageCollect() const
{
    if (m_preloadManager)
    {
        m_preloadManager->release();
        delete m_preloadManager;
        m_preloadManager = nullptr;
    }
}

// m_crcName->getString
const char *AppearanceTemplate::getName() const
{
    return m_crcName->getString();
}

void AppearanceTemplate::setExtent(const Extent *newExtent)
{
    ObjectExternals::hooks().extentRelease(m_extent);
    m_extent = newExtent;
}

void AppearanceTemplate::setCollisionExtent(const Extent *newExtent)
{
    ObjectExternals::hooks().extentRelease(m_collisionExtent);
    m_collisionExtent = newExtent;
}

int AppearanceTemplate::getHardpointCount() const
{
    return m_hardpoints ? static_cast<int>(m_hardpoints->size()) : 0;
}

// no bounds check, like the original
const Hardpoint &AppearanceTemplate::getHardpoint(int index) const
{
    return *(*m_hardpoints)[static_cast<size_t>(index)];
}

int AppearanceTemplate::getHardpointIndex(const CrcString &hardpointName, bool optional) const
{
    if (!m_hardpoints)
    {
        if (!optional)
            Fatal("getHardpointIndex(%s) called non-optionally on appearance template [%s] with no hardpoints.", hardpointName.getString(), getName());
        return -1;
    }

    // std::equal_range(begin, end, name, Hardpoint::LessNameComparator): the original binary-searches for any equal element and then
    // finds both bounds (lower_bound, upper_bound); the result is the index of the first element that equals the name.
    Hardpoint *const *const base = m_hardpoints->empty() ? nullptr : &(*m_hardpoints)[0];
    Hardpoint *const *first = base;
    ptrdiff_t length = static_cast<ptrdiff_t>(m_hardpoints->size());
    Hardpoint *const *lower = nullptr;
    Hardpoint *const *upper = nullptr;
    bool found = false;
    while (length > 0)
    {
        const ptrdiff_t half = length >> 1;
        Hardpoint *const *middle = first + half;
        if ((*middle)->getName() < hardpointName)
        {
            first = middle + 1;
            length = length - half - 1;
        }
        else if (hardpointName < (*middle)->getName())
        {
            length = half;
        }
        else
        {
            // equal element found: lower bound in [first, middle), upper bound in [middle + 1, first + length)
            ptrdiff_t n = middle - first;
            Hardpoint *const *lo = first;
            while (n > 0)
            {
                const ptrdiff_t h = n >> 1;
                if ((*(lo + h))->getName() < hardpointName)
                {
                    lo = lo + h + 1;
                    n = n - h - 1;
                }
                else
                    n = h;
            }
            n = (first + length) - (middle + 1);
            Hardpoint *const *hi = middle + 1;
            while (n > 0)
            {
                const ptrdiff_t h = n >> 1;
                if (!(hardpointName < (*(hi + h))->getName()))
                {
                    hi = hi + h + 1;
                    n = n - h - 1;
                }
                else
                    n = h;
            }
            lower = lo;
            upper = hi;
            found = true;
            break;
        }
    }

    if (found && lower != upper)
        return static_cast<int>(lower - base);

    if (!optional)
        Fatal("getHardpointIndex(%s) called non-optionally on appearance template [%s], hardpoint doesn't exist.", hardpointName.getString(), getName());
    return -1;
}

void AppearanceTemplate::load(Iff &iff)
{
    iff.enterForm(TAG_APPR);
    const Tag version = iff.getCurrentName();
    switch (version)
    {
        case TAG_0001:
            load_0001(iff);
            break;
        case TAG_0002:
            load_0002(iff);
            break;
        case TAG_0003:
            load_0003(iff);
            break;
        default:
            Fatal("AppearanceTemplate::load - unsupported format");
            break;
    }
    iff.exitForm();
}

void AppearanceTemplate::load_0001(Iff &iff)
{
    iff.enterForm(TAG_0001);
    loadExtents(iff);
    loadHardpoints(iff);
    iff.exitForm();
}

void AppearanceTemplate::load_0002(Iff &iff)
{
    iff.enterForm(TAG_0002);
    loadExtents(iff);
    loadHardpoints(iff);
    loadFloors(iff);
    iff.exitForm();
}

void AppearanceTemplate::load_0003(Iff &iff)
{
    iff.enterForm(TAG_0003);
    loadExtents(iff);
    loadCollisionExtents(iff);
    loadHardpoints(iff);
    loadFloors(iff);
    iff.exitForm();
}

// the previous extent is overwritten without being released, like the original
void AppearanceTemplate::loadExtents(Iff &iff)
{
    m_extent = ObjectExternals::hooks().extentCreateFromIff(iff);
}

void AppearanceTemplate::loadCollisionExtents(Iff &iff)
{
    m_collisionExtent = ObjectExternals::hooks().extentCreateFromIff(iff);
    if (m_collisionExtent)
        ObjectExternals::hooks().extentValidate(m_collisionExtent);
}

void AppearanceTemplate::loadHardpoints(Iff &iff)
{
    if (!iff.enterForm(TAG_HPTS))
        return;

    const size_t count = iff.getNumberOfBlocksLeft();   // the number of chunks in the FORM

    if (!m_hardpoints)
    {
        m_hardpoints = new HardpointList;
        m_hardpoints->reserve(count);
    }
    else
    {
        // existing list: delete the hardpoints and clear (the capacity is kept)
        for (HardpointList::iterator i = m_hardpoints->begin(); i != m_hardpoints->end(); ++i)
            delete *i;
        m_hardpoints->clear();
    }

    for (size_t n = 0; n < count; ++n)
    {
        iff.enterChunk(TAG_HPNT);
        Transform transform;
        for (int row = 0; row < 3; ++row)
            for (int column = 0; column < 4; ++column)
                transform.matrix[row][column] = iff.read_float();           // read_floatTransform: 12 floats, row by row
        // the original reads the rest of the chunk into char[256] without a bound check: a 256-byte name (255 characters + its
        // NUL) is the largest it handles, anything longer overruns its stack buffer.  One extra byte here keeps a 256-byte name without NUL terminated.
        char name[257];
        const size_t length = iff.getChunkLengthLeft();
        if (length > 256)
            Fatal("AppearanceTemplate::loadHardpoints hardpoint name of %u bytes overruns the original's 256-byte buffer", static_cast<unsigned>(length));
        iff.read_bytes(name, length);
        name[length] = '\0';                                                 // chunk data normally ends with its own NUL
        iff.exitChunk();
        m_hardpoints->push_back(new Hardpoint(name, transform));
    }
    iff.exitForm();

    if (!m_hardpoints->empty())
    {
        Hardpoint **const first = &(*m_hardpoints)[0];
        StlportSort::sort(first, first + m_hardpoints->size(), Hardpoint::LessNameComparator());   // std::sort(begin, end, LessNameComparator)
    }
}

bool AppearanceTemplate::loadFloors(Iff &iff)
{
    iff.enterForm(TAG_FLOR);
    iff.enterChunk(TAG_DATA);
    const bool hasFloor = iff.read_uint8() != 0;
    if (hasFloor)
    {
        // new char[strlen + 1] copy of the NUL terminated string (the previous floor name is not freed by the original)
        const std::string floorName = iff.read_string();
        char *const copy = new char[floorName.size() + 1];
        std::memcpy(copy, floorName.c_str(), floorName.size() + 1);
        m_floorName = copy;
    }
    iff.exitChunk();
    iff.exitForm();
    return true;
}
