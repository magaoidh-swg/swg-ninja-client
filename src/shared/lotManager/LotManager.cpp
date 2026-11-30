// LotManager.cpp -- see LotManager.h.
#include "LotManager.h"

#include "AxialBox.h"
#include "BoxExtent.h"
#include "DebugFlags.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "StructureFootprint.h"

#include <utility>

namespace
{
    // the logEntries and debugReport flags are registered by the constructor; the report routine is empty in the release client
    bool ms_logEntries = false;
    bool ms_debugReport = false;
    void debugReport(void *) {}

    const LotManager::TerrainQueries *s_terrainQueries = 0;
}

// no TerrainQueries bound: the seam to TerrainObject (getConstInstance, getWater, calculateChunkX / Z
// getChunkExtent) has not been installed, so the answer below is not the original's.  Logged once per text (ObjectExternals::unimplemented).
void LotManager::reportTerrainQueriesUnbound(const char *const what)
{
    ObjectExternals::unimplemented(what);
}

void LotManager::setTerrainQueries(const TerrainQueries *terrainQueries) { s_terrainQueries = terrainQueries; }
const LotManager::TerrainQueries *LotManager::getTerrainQueries() { return s_terrainQueries; }

// ---------------------------------------------------------------------------------------------------------------------------------------
// NoBuildEntry

LotManager::NoBuildEntry::NoBuildEntry(const Vector &position_w, float radius) : m_position_w(position_w), m_radius(radius), m_spatialSubdivisionHandle(0) {}

LotManager::NoBuildEntry::~NoBuildEntry() {}

// the Sphere constructor of the release code copies the four floats and calls WarningStrictFatal for a negative radius
Sphere LotManager::NoBuildEntry::getSphere() const
{
    if (m_radius < 0.0f)
        WarningStrictFatal("Sphere has negative radius");   // string
    return Sphere(m_position_w, m_radius);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// LotManager

LotManager::LotManager(const float mapWidthInMeters, const float chunkWidthInMeters)
    : m_mapWidthInMeters(mapWidthInMeters),
      m_chunkWidthInMeters(chunkWidthInMeters),
      m_width(static_cast<int>(mapWidthInMeters / chunkWidthInMeters)),   // __ftol
      m_width_2(m_width / 2),
      m_noBuildEntryMap(new NoBuildEntryMap),
      m_structureFootprintEntryMap(new StructureFootprintEntryMap),
      m_sphereTree()
{
    DebugFlags::registerFlag(ms_logEntries, "SharedObject/LotManager", "logEntries");
    DebugFlags::registerFlag(ms_debugReport, "SharedObject/LotManager", "debugReport", &debugReport, this, 0);
}

// the no-build entries are deleted (the sphere tree is destroyed with the manager), the maps freed
LotManager::~LotManager()
{
    DebugFlags::unregisterFlag(ms_logEntries);
    DebugFlags::unregisterFlag(ms_debugReport);

    for (NoBuildEntryMap::iterator i = m_noBuildEntryMap->begin(); i != m_noBuildEntryMap->end(); ++i)
        delete i->second;
    delete m_noBuildEntryMap;
    for (size_t i = 0; i < m_orphanedEntries.size(); ++i)
        delete m_orphanedEntries[i];
    delete m_structureFootprintEntryMap;
}

// the entry sits at the world position of the object with y == 0
void LotManager::addNoBuildEntry(const Object &object, const float noBuildRadius)
{
    const Transform &o2w = object.getTransform_o2w();
    const Vector position_w(o2w.getPosition_p().x, 0.0f, o2w.getPosition_p().z);

    NoBuildEntry *const noBuildEntry = new NoBuildEntry(position_w, noBuildRadius);
    noBuildEntry->setSpatialSubdivisionHandle(m_sphereTree.addObject(noBuildEntry));   // SphereTree vtable slot 1 (addObject), then the handle is stored in the entry

    // std::map::insert: an existing key keeps its entry (the new one stays in the tree, as in the original)
    if (!m_noBuildEntryMap->insert(std::make_pair(&object, noBuildEntry)).second)
        m_orphanedEntries.push_back(noBuildEntry);
}

void LotManager::removeNoBuildEntry(const Object &object)
{
    NoBuildEntryMap::iterator i = m_noBuildEntryMap->find(&object);
    if (i != m_noBuildEntryMap->end())
    {
        NoBuildEntry *const noBuildEntry = i->second;
        m_sphereTree.removeObject(noBuildEntry->getSpatialSubdivisionHandle());   // SphereTree vtable slot 8 (+0x20)
        delete noBuildEntry;
        m_noBuildEntryMap->erase(i);
    }
}

int LotManager::getNumberOfNoBuildEntries() const { return static_cast<int>(m_noBuildEntryMap->size()); }

// map::insert (the first entry of an object wins)
void LotManager::addStructureFootprintEntry(const Object &object, const StructureFootprint &structureFootprint, const int x, const int z, const RotationType rotation)
{
    StructureFootprintEntry entry;
    entry.m_structureFootprint = &structureFootprint;
    entry.m_x = x;
    entry.m_z = z;
    entry.m_rotation = rotation;
    m_structureFootprintEntryMap->insert(std::make_pair(&object, entry));
}

void LotManager::removeStructureFootprintEntry(const Object &object)
{
    StructureFootprintEntryMap::iterator i = m_structureFootprintEntryMap->find(&object);
    if (i != m_structureFootprintEntryMap->end())
        m_structureFootprintEntryMap->erase(i);
}

int LotManager::getNumberOfStructureFootprintEntries() const { return static_cast<int>(m_structureFootprintEntryMap->size()); }

// SphereTreeNode::isWithin(position).  The squared distance sums z, y, then x (the x87 stack order of the machine code); the node test is `radius^2 >= d^2`
// (ordered), the same test (clamped to a minimum radius of 0.5) applies to every content sphere.
bool LotManager::nodeIsWithin(const NoBuildNode &node, const Vector &position)
{
    const Sphere &maxSphere = node.getMaxSphere();
    {
        const float dx = maxSphere.getCenter().x - position.x;
        const float dy = maxSphere.getCenter().y - position.y;
        const float dz = maxSphere.getCenter().z - position.z;
        const float distanceSquared = (dz * dz + dy * dy) + dx * dx;
        const float radiusSquared = maxSphere.getRadius() * maxSphere.getRadius();
        if (!(distanceSquared <= radiusSquared))
            return false;
    }

    const std::vector<const NoBuildEntry *> &contents = node.getContents();
    for (size_t i = 0; i < contents.size(); ++i)
    {
        const Sphere sphere = NoBuildEntrySphereExtentAccessor::getExtent(contents[i]);   // NULL -> the zero sphere
        float radius = sphere.getRadius();
        if (radius < 0.5f)
            radius = 0.5f;
        const float dx = sphere.getCenter().x - position.x;
        const float dy = sphere.getCenter().y - position.y;
        const float dz = sphere.getCenter().z - position.z;
        const float distanceSquared = (dz * dz + dy * dy) + dx * dx;
        const float radiusSquared = radius * radius;
        if (distanceSquared <= radiusSquared)
            return true;
    }

    const std::vector<NoBuildNode *> &children = node.getChildren();
    for (size_t i = 0; i < children.size(); ++i)
    {
        if (nodeIsWithin(*children[i], position))
            return true;
    }
    return false;
}

LotType LotManager::getLotType(const int x, const int z) const
{
    if (x < -m_width_2 || x >= m_width_2 || z < -m_width_2 || z >= m_width_2)
        return LT_illegal;

    // the no-build spheres: the position is the centre of the lot (y == 0)
    {
        const Vector position_w((static_cast<float>(x) + 0.5f) * m_chunkWidthInMeters, 0.0f, (static_cast<float>(z) + 0.5f) * m_chunkWidthInMeters);
        if (nodeIsWithin(m_sphereTree.getRoot(), position_w))
            return LT_illegal;
    }

    // the structure footprints
    for (StructureFootprintEntryMap::const_iterator iter = m_structureFootprintEntryMap->begin(); iter != m_structureFootprintEntryMap->end(); ++iter)
    {
        const StructureFootprintEntry &entry = iter->second;
        const StructureFootprint &footprint = *entry.m_structureFootprint;
        int sx = 0, sz = 0;
        bool inside = false;
        bool transposed = false;

        switch (entry.m_rotation)
        {
        default:
        case RT_0:
        {
            const int minX = entry.m_x - footprint.getPivotX();
            const int minZ = entry.m_z - footprint.getPivotZ();
            if (x >= minX && x < minX + footprint.getWidth() && z >= minZ && z < minZ + footprint.getHeight())
            {
                inside = true;
                sx = x - minX;
                sz = (footprint.getHeight() - 1) - (z - minZ);
            }
            break;
        }
        case RT_90:
        {
            const int minX = entry.m_x - footprint.getPivotZ();
            const int minZ = entry.m_z - (footprint.getWidth() - 1 - footprint.getPivotX());
            if (x >= minX && x < minX + footprint.getHeight() && z >= minZ && z < minZ + footprint.getWidth())
            {
                inside = true;
                sx = (footprint.getHeight() - 1) - (x - minX);
                sz = (footprint.getWidth() - 1) - (z - minZ);
                transposed = true;
            }
            break;
        }
        case RT_180:
        {
            const int pivotZ = (footprint.getHeight() - 1) - footprint.getPivotZ();
            const int minX = entry.m_x - (footprint.getWidth() - 1 - footprint.getPivotX());
            const int minZ = entry.m_z - pivotZ;
            if (x >= minX && x < minX + footprint.getWidth() && z >= minZ && z < minZ + footprint.getHeight())
            {
                inside = true;
                sx = (footprint.getWidth() - 1) - (x - minX);
                sz = z - minZ;
            }
            break;
        }
        case RT_270:
        {
            const int pivotX = (footprint.getHeight() - 1) - footprint.getPivotZ();
            const int minX = entry.m_x - pivotX;
            const int minZ = entry.m_z - footprint.getPivotX();
            if (x >= minX && x < minX + footprint.getHeight() && z >= minZ && z < minZ + footprint.getWidth())
            {
                inside = true;
                sx = x - minX;
                sz = z - minZ;
                transposed = true;
            }
            break;
        }
        }

        if (inside)
        {
            const LotType lotType = transposed ? footprint.getLotType(sz, sx) : footprint.getLotType(sx, sz);
            if (lotType == LT_hard || lotType == LT_structure)
                return LT_illegal;
        }
    }

    return LT_nothing;
}

bool LotManager::canPlace(BoxExtent &boxExtent, const int x, const int z, const StructureFootprint *const structureFootprint, const int structureX, const int structureZ,
                          const bool forceChunkCreation) const
{
    const TerrainQueries *const terrain = s_terrainQueries;   // TerrainObject::getConstInstance
    if (!terrain)
    {
        reportTerrainQueriesUnbound("LotManager::canPlace: no TerrainQueries bound (TerrainObject); placement answers false");
        return false;
    }

    if (terrain->getWater(x, z))   // not in water
        return false;

    const LotType sourceLotType = structureFootprint->getLotType(structureX, structureZ);
    const LotType destinationLotType = getLotType(x, z);
    const Vector position_w((static_cast<float>(x) + 0.495f) * m_chunkWidthInMeters, 0.0f, (static_cast<float>(z) + 0.495f) * m_chunkWidthInMeters);
    const BoxExtent *const chunkExtent = terrain->getChunkExtent(position_w, forceChunkCreation);
    if (!chunkExtent)
        return false;

    if (sourceLotType == LT_nothing)
        return true;

    if ((sourceLotType == LT_hard || sourceLotType == LT_structure) && destinationLotType == LT_nothing)
    {
        boxExtent.grow(*chunkExtent);   // AxialBox::add + calculateCenterAndRadius
        return true;
    }
    return false;
}

bool LotManager::canPlace(const StructureFootprint *const structureFootprint, const int x, const int z, const RotationType rotation, float &height_w,
                          const bool forceChunkCreation) const
{
    BoxExtent boxExtent;
    {
        AxialBox box;
        box.setMin(Vector::maxXYZ);
        box.setMax(Vector::negativeMaxXYZ);
        boxExtent.setBoxKeepSphere(box);
    }

    const int width = structureFootprint->getWidth();
    const int height = structureFootprint->getHeight();

    switch (rotation)
    {
    case RT_90:
    {
        const int pivotX = structureFootprint->getPivotZ();
        const int pivotZ = structureFootprint->getPivotX();
        int sj = width - 1;
        for (int j = 0; j < width; ++j)
        {
            int si = height - 1;
            for (int i = 0; i < height; ++i)
            {
                if (!canPlace(boxExtent, (x - pivotX) + i, (z - (width - 1 - pivotZ)) + j, structureFootprint, sj, si, forceChunkCreation))
                    return false;
                --si;
            }
            --sj;
        }
        break;
    }

    case RT_180:
    {
        const int pivotX = structureFootprint->getPivotX();
        const int pivotZ = (height - 1) - structureFootprint->getPivotZ();
        int sj = 0;
        for (int j = 0; j < height; ++j)
        {
            int si = width - 1;
            for (int i = 0; i < width; ++i)
            {
                if (!canPlace(boxExtent, (x - (width - 1 - pivotX)) + i, (z - pivotZ) + j, structureFootprint, si, sj, forceChunkCreation))
                    return false;
                --si;
            }
            ++sj;
        }
        break;
    }

    case RT_270:
    {
        const int pivotX = (height - 1) - structureFootprint->getPivotZ();
        const int pivotZ = structureFootprint->getPivotX();
        int sj = 0;
        for (int j = 0; j < width; ++j)
        {
            int si = 0;
            for (int i = 0; i < height; ++i)
            {
                if (!canPlace(boxExtent, (x - pivotX) + i, (z - pivotZ) + j, structureFootprint, sj, si, forceChunkCreation))
                    return false;
                ++si;
            }
            ++sj;
        }
        break;
    }

    default:
    case RT_0:
    {
        const int pivotX = structureFootprint->getPivotX();
        const int pivotZ = structureFootprint->getPivotZ();
        int sj = height - 1;
        for (int j = 0; j < height; ++j)
        {
            int si = 0;
            for (int i = 0; i < width; ++i)
            {
                if (!canPlace(boxExtent, (x - pivotX) + i, (z - pivotZ) + j, structureFootprint, si, sj, forceChunkCreation))
                    return false;
                ++si;
            }
            --sj;
        }
        break;
    }
    }

    // the grown box may be at most the structure tolerance high
    if (!(boxExtent.getTop() - boxExtent.getBottom() <= structureFootprint->getStructureReservationTolerance()))
        return false;

    height_w = boxExtent.getTop();
    return true;
}

// every lot of the chunk rectangle must be legal
bool LotManager::canPlace(const Rectangle2d &rectangle2d) const
{
    const TerrainQueries *const terrain = s_terrainQueries;   // the release code calls TerrainObject::getConstInstance without a NULL test
    if (!terrain)
    {
        reportTerrainQueriesUnbound("LotManager::canPlace(Rectangle2d): no TerrainQueries bound (TerrainObject); answers false");
        return false;
    }

    const Vector corner0(rectangle2d.x0, 0.0f, rectangle2d.y0);
    const Vector corner1(rectangle2d.x1, 0.0f, rectangle2d.y1);
    const int x0 = terrain->calculateChunkX(corner0);
    const int z0 = terrain->calculateChunkZ(corner0);
    const int x1 = terrain->calculateChunkX(corner1);
    const int z1 = terrain->calculateChunkZ(corner1);

    for (int z = z0; z <= z1; ++z)
        for (int x = x0; x <= x1; ++x)
            if (getLotType(x, z) == LT_illegal)
                return false;
    return true;
}
