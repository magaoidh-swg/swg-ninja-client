// OcclusionZoneSet.cpp -- see OcclusionZoneSet.h.
#include "OcclusionZoneSet.h"
#include "ExitChain.h"
#include "SkeletalAnimationCommon.h"

#include <algorithm>

namespace
{
    struct OcclusionZone
    {
        OcclusionZone(const std::shared_ptr<CrcLowerString> &name, int id) : m_name(name), m_id(id) {}
        std::shared_ptr<CrcLowerString> m_name;
        int                             m_id;
    };
    typedef std::shared_ptr<OcclusionZone>       OcclusionZonePtr;
    typedef std::vector<OcclusionZonePtr>        OcclusionZoneVector;

    // OcclusionZone::LessNameComparator: orders by CrcString::operator< (crc first, then string)
    struct LessName
    {
        bool operator()(const OcclusionZonePtr &l, const OcclusionZonePtr &r) const { return *l->m_name < *r->m_name; }
        bool operator()(const OcclusionZonePtr &l, const std::shared_ptr<CrcLowerString> &r) const { return *l->m_name < *r; }
        bool operator()(const std::shared_ptr<CrcLowerString> &l, const OcclusionZonePtr &r) const { return *l < *r->m_name; }
    };

    bool                 s_installed = false;
    OcclusionZoneVector *s_zonesByName = nullptr;
    OcclusionZoneVector *s_zonesById = nullptr;
}

void OcclusionZoneSet::install()
{
    if (s_installed)
        return;
    ExitChain::add(OcclusionZoneSet::remove, "OcclusionZoneSet");
    s_zonesByName = new OcclusionZoneVector();
    s_zonesById = new OcclusionZoneVector();
    s_installed = true;
}

void OcclusionZoneSet::remove()
{
    if (!s_installed)
        return;
    delete s_zonesByName;
    s_zonesByName = nullptr;
    delete s_zonesById;
    s_zonesById = nullptr;
    s_installed = false;
}

bool OcclusionZoneSet::isInstalled() { return s_installed; }
int  OcclusionZoneSet::getRegisteredZoneCount() { return s_zonesById ? static_cast<int>(s_zonesById->size()) : 0; }

void OcclusionZoneSet::registerOcclusionZones(const CrcLowerStringVector &occlusionZoneNames, IntVector &occlusionZoneIds)
{
    occlusionZoneIds.clear();
    occlusionZoneIds.reserve(occlusionZoneNames.size());
    OcclusionZoneVector zonesToAdd;
    zonesToAdd.reserve(occlusionZoneNames.size());

    for (CrcLowerStringVector::const_iterator testIt = occlusionZoneNames.begin(); testIt != occlusionZoneNames.end(); ++testIt)
    {
        // the lookup only sees the zones registered BEFORE this call (zonesToAdd is merged afterwards): a name repeated within one call gets two ids
        std::pair<OcclusionZoneVector::const_iterator, OcclusionZoneVector::const_iterator> range =
            std::equal_range(s_zonesByName->begin(), s_zonesByName->end(), *testIt, LessName());
        if (range.first == range.second)
        {
            const int newZoneId = static_cast<int>(s_zonesById->size() + zonesToAdd.size());
            occlusionZoneIds.push_back(newZoneId);
            zonesToAdd.push_back(OcclusionZonePtr(new OcclusionZone(*testIt, newZoneId)));
        }
        else
            occlusionZoneIds.push_back((*range.first)->m_id);
    }

    s_zonesByName->insert(s_zonesByName->end(), zonesToAdd.begin(), zonesToAdd.end());
    s_zonesById->insert(s_zonesById->end(), zonesToAdd.begin(), zonesToAdd.end());
    std::sort(s_zonesByName->begin(), s_zonesByName->end(), LessName());
}

const CrcLowerString &OcclusionZoneSet::getOcclusionZoneName(int occlusionZoneId)
{
    return *(*s_zonesById)[static_cast<size_t>(occlusionZoneId)]->m_name;
}

OcclusionZoneSet::OcclusionZoneSet() {}
OcclusionZoneSet::~OcclusionZoneSet() {}

void OcclusionZoneSet::addZone(int zoneId) { m_occlusionZones.insert(zoneId); }
bool OcclusionZoneSet::hasZone(int zoneId) const { return m_occlusionZones.find(zoneId) != m_occlusionZones.end(); }
void OcclusionZoneSet::clear() { m_occlusionZones.clear(); }
void OcclusionZoneSet::insertSet(const OcclusionZoneSet &set) { m_occlusionZones.insert(set.m_occlusionZones.begin(), set.m_occlusionZones.end()); }

bool OcclusionZoneSet::allZonesPresent(const OcclusionZoneSet &testZones) const
{
    for (std::set<int>::const_iterator it = testZones.m_occlusionZones.begin(); it != testZones.m_occlusionZones.end(); ++it)
        if (m_occlusionZones.find(*it) == m_occlusionZones.end())
            return false;
    return true;
}

bool OcclusionZoneSet::allZonesPresent(const IntVector &testZones) const
{
    for (IntVector::const_iterator it = testZones.begin(); it != testZones.end(); ++it)
        if (m_occlusionZones.find(*it) == m_occlusionZones.end())
            return false;
    return true;
}
