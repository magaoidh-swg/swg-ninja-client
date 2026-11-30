// OcclusionZoneSet.h -- sets of named occlusion zones used by CompositeMesh and the MeshGenerator family (NOT scene occlusion).
//
#ifndef SWG_CLIENT_SKELETALANIMATION_MESH_OCCLUSIONZONESET_H
#define SWG_CLIENT_SKELETALANIMATION_MESH_OCCLUSIONZONESET_H

#include "CrcStrings.h"

#include <memory>
#include <set>
#include <vector>

class OcclusionZoneSet
{
public:
    typedef std::vector<std::shared_ptr<CrcLowerString> > CrcLowerStringVector;
    typedef std::vector<int>                              IntVector;

    static void install();
    static void remove();
    static bool isInstalled();
    // Maps each name to a process-wide zone id (new ids are handed out in registration order); `occlusionZoneIds` receives one id per name.
    static void registerOcclusionZones(const CrcLowerStringVector &occlusionZoneNames, IntVector &occlusionZoneIds);
    static const CrcLowerString &getOcclusionZoneName(int occlusionZoneId);
    static int  getRegisteredZoneCount();                                                           // test support

    OcclusionZoneSet();
    ~OcclusionZoneSet();

    void addZone(int zoneId);
    bool hasZone(int zoneId) const;
    void clear();
    void insertSet(const OcclusionZoneSet &set);
    bool allZonesPresent(const OcclusionZoneSet &testZones) const;
    bool allZonesPresent(const IntVector &testZones) const;
    size_t size() const { return m_occlusionZones.size(); }

private:
    OcclusionZoneSet(const OcclusionZoneSet &);
    OcclusionZoneSet &operator=(const OcclusionZoneSet &);

    std::set<int> m_occlusionZones;
};

#endif
