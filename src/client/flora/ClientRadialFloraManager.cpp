// ClientRadialFloraManager.cpp -- see ClientRadialFloraManager.h.
#include "ClientRadialFloraManager.h"

#include "BoxExtent.h"
#include "Ftol.h"
#include "Object.h"
#include "RandomGenerator.h"
#include "X87Precision.h"

#include <cmath>
#include <map>

namespace
{
    typedef X87::Rounder Rounder;

    // ClearFloraEntry (0x18 byte pool node payload in the binary): list pointer, the world space circles, their common centre and bounding radius
    struct ClearFloraEntry
    {
        const ClientRadialFloraManager::ClearFloraEntryList *list;
        std::vector<std::pair<Vector, float> >                circles_w;
        Vector                                                center_w;
        float                                                 radius;
        ClearFloraEntry() : list(nullptr), center_w(0.0f, 0.0f, 0.0f), radius(0.0f) {}
    };

    typedef std::map<const Object *, ClearFloraEntry *> ClearFloraEntryMap;
    ClearFloraEntryMap s_clearFloraEntryMap;

    struct TestClearFloraEntry          // 0x14 bytes
    {
        ClearFloraEntry *entry;
        Vector           center_w;
        float            radius;
    };
    std::vector<TestClearFloraEntry> s_clearFloraEntries_w;

    inline float fl(double v) { return static_cast<float>(v); }
}

float ClientRadialFloraManager::computeFadeAlpha(float minimum, float value, float maximum)
{
    if (minimum > value)
        return 0.0f;
    if (value > maximum)
        return 0.0f;
    const float feather = (maximum - minimum) * 0.375f;
    if (feather + minimum <= value)
    {
        if (value <= maximum - feather)
            return 1.0f;
        const float t = (maximum - value) / feather;
        return (3.0f - (t + t)) * t * t;
    }
    if (minimum == 0.0f)
        return 1.0f;
    const float t = (value - minimum) / feather;
    return (3.0f - (t + t)) * t * t;
}

// ---- RadialNode ----------------------------------------------------------------------------------------------------------------------

ClientRadialFloraManager::RadialNode::RadialNode() : m_manager(nullptr), m_hasFlora(false), m_floraAllowed(false), m_alpha(0), m_normal(0.0f, 0.0f, 0.0f) {}
ClientRadialFloraManager::RadialNode::~RadialNode() {}
void ClientRadialFloraManager::RadialNode::enabledChanged() {}
void ClientRadialFloraManager::RadialNode::setHasFlora(bool hasFlora) { m_hasFlora = hasFlora; }

void ClientRadialFloraManager::RadialNode::setAlpha(float alpha)       // fmul 255.0f then __ftol, the low byte is stored
{
    Rounder r;
    m_alpha = static_cast<uint8_t>(SharedMath::ftolLow32(r(static_cast<double>(alpha) * 255.0f)));
}

// ---- the clear flora registry ---------------------------------------------------------------------------------------------------------

void ClientRadialFloraManager::install() {}          // registers two debug flags and the ClearFloraEntry pool in the binary (not reconstructed)
void ClientRadialFloraManager::remove()
{
    for (ClearFloraEntryMap::iterator i = s_clearFloraEntryMap.begin(); i != s_clearFloraEntryMap.end(); ++i)
        delete i->second;
    s_clearFloraEntryMap.clear();
    s_clearFloraEntries_w.clear();
}
int ClientRadialFloraManager::getNumberOfClearFloraObjects() { return static_cast<int>(s_clearFloraEntryMap.size()); }

void ClientRadialFloraManager::addClearFloraObject(const Object *object, const ClearFloraEntryList &list)
{
    Rounder r;
    ClearFloraEntry *entry = new ClearFloraEntry;
    entry->list = &list;
    entry->circles_w.reserve(list.size());

    float largestRadius = 0.0f;
    unsigned i;
    for (i = 0; i < list.size(); ++i)
    {
        const Vector center = object->getTransform_o2w().rotateTranslate_l2p(list[i].first);
        const Vector center_w(center.x, 0.0f, center.z);
        const float radius = list[i].second;
        entry->circles_w.push_back(std::make_pair(center_w, radius));
        entry->center_w.x = fl(r(static_cast<double>(center_w.x) + entry->center_w.x));
        entry->center_w.z = fl(r(static_cast<double>(center_w.z) + entry->center_w.z));
        if (largestRadius < radius)
            largestRadius = radius;
    }

    const double inverse = r(1.0 / static_cast<double>(static_cast<long long>(i)));        // fild qword; fdivr 1.0f
    entry->center_w.x = fl(r(inverse * entry->center_w.x));
    entry->center_w.y = fl(r(inverse * entry->center_w.y));
    entry->center_w.z = fl(r(inverse * entry->center_w.z));

    float largestDistanceSquared = 0.0f;
    for (i = 0; i < entry->circles_w.size(); ++i)
    {
        const Vector &p = entry->circles_w[i].first;
        const double dx = r(static_cast<double>(entry->center_w.x) - p.x), dy = r(static_cast<double>(entry->center_w.y) - p.y), dz = r(static_cast<double>(entry->center_w.z) - p.z);
        const float d = fl(r(r(r(dz * dz) + r(dy * dy)) + r(dx * dx)));
        if (largestDistanceSquared < d)
            largestDistanceSquared = d;
    }
    entry->radius = fl(r(r(std::sqrt(static_cast<double>(largestDistanceSquared))) + largestRadius));

    // std::map::insert: an existing key keeps its entry (the new one is dropped, the binary leaks it)
    if (!s_clearFloraEntryMap.insert(std::make_pair(object, entry)).second)
        delete entry;
    s_clearFloraEntries_w.clear();
}

void ClientRadialFloraManager::removeClearFloraObject(const Object *object)
{
    ClearFloraEntryMap::iterator i = s_clearFloraEntryMap.find(object);
    if (i != s_clearFloraEntryMap.end())
    {
        delete i->second;
        s_clearFloraEntryMap.erase(i);
    }
    s_clearFloraEntries_w.clear();
}

// collect the registered objects whose bounding circle reaches the circle (origin, maximumDistance)
static void updateClearFloraEntryVector(float originX, float originZ, float maximumDistance)
{
    Rounder r;
    s_clearFloraEntries_w.clear();
    for (ClearFloraEntryMap::iterator i = s_clearFloraEntryMap.begin(); i != s_clearFloraEntryMap.end(); ++i)
    {
        ClearFloraEntry *e = i->second;
        const double dx = r(static_cast<double>(e->center_w.x) - originX), dz = r(static_cast<double>(e->center_w.z) - originZ);
        const double cy = e->center_w.y;
        // asm: (dz * dz + dx * dx) + cy * cy, then fsqrt, all in registers
        const double distance = r(std::sqrt(r(r(r(dz * dz) + r(dx * dx)) + r(cy * cy))));
        if (r(distance - maximumDistance) < e->radius)
        {
            TestClearFloraEntry t;
            t.entry = e;
            t.center_w = e->center_w;
            t.radius = e->radius;
            s_clearFloraEntries_w.push_back(t);
        }
    }
}

bool ClientRadialFloraManager::shouldClearFlora(float x, float z, float half)
{
    if (!(x <= half) || !(z <= half) || !(x >= -half) || !(z >= -half) || s_clearFloraEntries_w.empty())
        return false;
    Rounder r;
    for (size_t i = 0; i < s_clearFloraEntries_w.size(); ++i)
    {
        const TestClearFloraEntry &t = s_clearFloraEntries_w[i];
        const double cy = t.center_w.y, dx = r(static_cast<double>(t.center_w.x) - x), dz = r(static_cast<double>(t.center_w.z) - z);
        // asm: (dz * dz + dx * dx) + cy * cy and radius * radius stay in registers (fcompp, no float store)
        const double distanceSquared = r(r(r(dz * dz) + r(dx * dx)) + r(cy * cy));
        const double radiusSquared = r(static_cast<double>(t.radius) * t.radius);
        if (radiusSquared > distanceSquared)
        {
            const ClearFloraEntry *e = t.entry;
            for (size_t k = 0; k < e->circles_w.size(); ++k)
            {
                const Vector &c = e->circles_w[k].first;
                const double sx = r(static_cast<double>(c.x) - x), sy = c.y, sz = r(static_cast<double>(c.z) - z);
                // asm: (dz * dz + y * y) + dx * dx and radius * radius stay in registers
                const double d = r(r(r(sz * sz) + r(sy * sy)) + r(sx * sx));
                const double rr = r(static_cast<double>(e->circles_w[k].second) * e->circles_w[k].second);
                if (rr > d)
                    return true;
            }
        }
    }
    return false;
}

// ---- manager ------------------------------------------------------------------------------------------------------------------------

ClientRadialFloraManager::ClientRadialFloraManager(const TerrainAppearance &terrainAppearance, const bool &enabled, float minimumDistance, const float &maximumDistance)
: FloraManager(), m_debugName(new std::string), m_enabled(enabled), m_lastEnabled(enabled), m_terrainAppearance(terrainAppearance),
  m_mapHalfWidthInMeters(0.0f), m_minimumDistance(minimumDistance), m_maximumDistance(maximumDistance), m_lastMaximumDistance(maximumDistance),
  m_floraTileSize(8.0f), m_floraTileBorderIgnoreDistance(2.0f), m_seed(0), m_regionList(), m_radialNodeList(),
  m_oldOrigin(maximumDistance + maximumDistance, 0.0f, maximumDistance + maximumDistance)
{
    Rounder r;
    m_mapHalfWidthInMeters = fl(r(static_cast<double>(terrainAppearance.getMapWidthInMeters()) * 0.5));
}

ClientRadialFloraManager::~ClientRadialFloraManager()
{
    delete m_debugName;
    m_debugName = nullptr;
    for (size_t i = 0; i < m_radialNodeList.size(); ++i)
        delete m_radialNodeList[i].nodePointer;
}

void ClientRadialFloraManager::_constructRadialNodeReference(RadialNodeReference &reference, RadialNode *node)
{
    const Vector position = node->getPosition();
    reference.nodePointer = node;
    reference.position_x = position.x;
    reference.position_z = position.z;
    reference.flags = static_cast<uint8_t>((node->getFloraAllowed() ? 1 : 0) | (node->getHasFlora() ? 2 : 0));
}

void ClientRadialFloraManager::_addRadialNode(RadialNode *newRadialNode)
{
    RadialNodeReference ref;
    _constructRadialNodeReference(ref, newRadialNode);
    m_radialNodeList.push_back(ref);
}

void ClientRadialFloraManager::initialize(float floraTileSize, float floraTileBorderIgnoreDistance, uint32_t seed)
{
    Rounder r;
    if (r(static_cast<double>(floraTileSize) - r(static_cast<double>(floraTileBorderIgnoreDistance) * 2.0)) <= 0.0)
        floraTileBorderIgnoreDistance = 0.0f;
    m_floraTileSize = floraTileSize;
    m_floraTileBorderIgnoreDistance = floraTileBorderIgnoreDistance;
    m_seed = seed;

    RandomGenerator random(seed);
    const float side = fl(r(static_cast<double>(m_maximumDistance) / floraTileSize));
    const float rangeF = fl(r(static_cast<double>(floraTileSize) - r(static_cast<double>(floraTileBorderIgnoreDistance) * 2.0)));
    const float randomScale = 4.656613e-10f;

    for (float i = -side; i < side; i = fl(r(static_cast<double>(i) + 1.0)))
    {
        for (float j = -side; j < side; j = fl(r(static_cast<double>(j) + 1.0)))
        {
            const float baseX = fl(r(r(static_cast<double>(i) * floraTileSize) + floraTileBorderIgnoreDistance));
            const float dx = fl(r(r(static_cast<double>(random.random()) * rangeF) * randomScale));
            const double dzD = r(r(static_cast<double>(random.random()) * rangeF) * randomScale);        // stays on the x87 stack
            const float x = fl(r(static_cast<double>(baseX) + dx));
            const double z = r(r(r(static_cast<double>(j) * floraTileSize) + dzD) + floraTileBorderIgnoreDistance);
            const double maxD = m_maximumDistance;
            if (r(r(z * z) + r(static_cast<double>(x) * x)) < r(maxD * maxD))
            {
                const Vector position(fl(r(static_cast<double>(x) + m_oldOrigin.x)), m_oldOrigin.y, fl(r(z + m_oldOrigin.z)));
                RadialNode *node = createRadialNode(position);
                _addRadialNode(node);
                node->setManager(this);
            }
        }
    }
    m_regionList.push_back(Rectangle2d(-8192.0f, -8192.0f, 8192.0f, 8192.0f));
}

void ClientRadialFloraManager::markRegionDirty(const Rectangle2d &rectangle) { m_regionList.push_back(rectangle); }

void ClientRadialFloraManager::markExtentDirty(const BoxExtent *extent)
{
    const AxialBox &box = extent->getBox();
    markRegionDirty(Rectangle2d(box.getMin().x, box.getMin().z, box.getMax().x, box.getMax().z));
}

void ClientRadialFloraManager::maximumDistanceChanged()
{
    m_regionList.clear();
    for (size_t i = 0; i < m_radialNodeList.size(); ++i)
        delete m_radialNodeList[i].nodePointer;
    m_radialNodeList.clear();
    initialize(m_floraTileSize, m_floraTileBorderIgnoreDistance, m_seed);
}

void ClientRadialFloraManager::alter(float)
{
    if (m_lastEnabled != isEnabled())
    {
        m_lastEnabled = isEnabled();
        for (size_t i = 0; i < m_radialNodeList.size(); ++i)
            m_radialNodeList[i].nodePointer->enabledChanged();
    }
    if (isEnabled() && m_lastMaximumDistance != m_maximumDistance)
    {
        m_lastMaximumDistance = m_maximumDistance;
        maximumDistanceChanged();
    }
}

void ClientRadialFloraManager::preRender(const Camera *) {}

bool ClientRadialFloraManager::isWithinDirtyRegion(float x, float y) const
{
    for (size_t i = 0; i < m_regionList.size(); ++i)
    {
        const Rectangle2d &q = m_regionList[i];
        const float xlo = (q.x1 <= q.x0) ? q.x1 : q.x0, xhi = (q.x1 <= q.x0) ? q.x0 : q.x1;
        const float ylo = (q.y1 <= q.y0) ? q.y1 : q.y0, yhi = (q.y1 <= q.y0) ? q.y0 : q.y1;
        // the asm tests "x < lo" (skip) and then "x <= hi" (C0 xor C3), so an unordered (NaN) coordinate never hits
        if (!(x < xlo) && x <= xhi && !(y < ylo) && y <= yhi)
            return true;
    }
    return false;
}

void ClientRadialFloraManager::update(const Vector &origin) const
{
    Rounder r;
    const float ox = origin.x, oz = origin.z;
    if (m_radialNodeList.empty())
    {
        m_oldOrigin = Vector(ox, 0.0f, oz);
        return;
    }
    if (ox != m_oldOrigin.x || 0.0f != m_oldOrigin.y || oz != m_oldOrigin.z || !m_regionList.empty())
    {
        const float mapHalf = m_mapHalfWidthInMeters;
        const float maxSquared = fl(r(static_cast<double>(m_maximumDistance) * m_maximumDistance));
        const size_t count = m_radialNodeList.size();
        updateClearFloraEntryVector(origin.x, origin.z, m_maximumDistance);

        for (size_t n = 0; n < count; ++n)
        {
            RadialNodeReference &ref = m_radialNodeList[n];
            RadialNode *node = ref.nodePointer;
            bool changed = false;
            const double dx = r(static_cast<double>(ref.position_x) - ox), dz = r(static_cast<double>(ref.position_z) - oz);
            const bool outside = r(r(dz * dz) + r(dx * dx)) > static_cast<double>(maxSquared);

            bool refresh;
            if (outside)
            {
                // mirror the node through the previous origin onto the new one
                const float rx = fl(r(static_cast<double>(ref.position_x) - m_oldOrigin.x));
                const float rz = fl(r(static_cast<double>(ref.position_z) - m_oldOrigin.z));
                const float negOldY = -m_oldOrigin.y;
                const Vector pos(fl(r(static_cast<double>(-rx) + ox)), -negOldY, fl(r(static_cast<double>(-rz) + oz)));
                node->setPosition(pos);
                ref.position_x = pos.x;
                ref.position_z = pos.z;
                refresh = true;
            }
            else
                refresh = (ref.flags & 1) == 0;

            if (refresh)
            {
                if (ref.flags & 2)
                {
                    changed = outside;
                    node->setHasFlora(false);
                    ref.flags = static_cast<uint8_t>(ref.flags & ~2);
                }
                const bool notCleared = !shouldClearFlora(ref.position_x, ref.position_z, mapHalf);
                bool floraAllowed = false;
                if (notCleared && createFlora(ref.position_x, ref.position_z, node, floraAllowed))
                {
                    changed = true;
                    node->setHasFlora(true);
                    ref.flags |= 2;
                }
                if (((ref.flags & 1) != 0) != floraAllowed)
                {
                    node->setFloraAllowed(floraAllowed);
                    ref.flags = static_cast<uint8_t>((ref.flags & ~1) | (floraAllowed ? 1 : 0));
                }
            }

            if ((ref.flags & 2) && (changed || isWithinDirtyRegion(ref.position_x, ref.position_z)))
            {
                Vector pos = node->getPosition();
                Vector normal = Vector::unitY;
                bool ok;
                if (node->shouldFloat())
                {
                    ok = m_terrainAppearance.getWaterHeight(pos, pos.y);
                    pos.y = fl(r(static_cast<double>(pos.y) + 0.05f));
                }
                else
                    ok = m_terrainAppearance.getHeight(pos, pos.y, normal);

                if (ok)
                {
                    node->setPosition(pos);
                    node->setNormal(normal);
                    if (node->shouldAlignToTerrain())
                    {
                        Transform t = node->getTransform();
                        const float angle = fl(r(static_cast<double>(pos.z) + pos.x));
                        t.matrix[0][0] = 1.0f; t.matrix[0][1] = 0.0f; t.matrix[0][2] = 0.0f;
                        t.matrix[1][0] = 0.0f; t.matrix[1][1] = 1.0f; t.matrix[1][2] = 0.0f;
                        t.matrix[2][0] = 0.0f; t.matrix[2][1] = 0.0f; t.matrix[2][2] = 1.0f;
                        t.yaw_l(angle);
                        const float fx = t.matrix[0][2], fy = t.matrix[1][2], fz = t.matrix[2][2];
                        const float nx = normal.x, ny = normal.y, nz = normal.z;
                        auto cross = [&](double a, double b, double c, double d) { return fl(r(r(a * b) - r(c * d))); };
                        Vector right(cross(ny, fz, nz, fy), cross(nz, fx, fz, nx), cross(fy, nx, ny, fx));
                        right.normalize();
                        Vector fwd(cross(nz, right.y, ny, right.z), cross(right.z, nx, nz, right.x), cross(ny, right.x, right.y, nx));
                        fwd.normalize();
                        t.matrix[0][0] = right.x; t.matrix[1][0] = right.y; t.matrix[2][0] = right.z;
                        t.matrix[0][1] = nx;      t.matrix[1][1] = ny;      t.matrix[2][1] = nz;
                        t.matrix[0][2] = fwd.x;   t.matrix[1][2] = fwd.y;   t.matrix[2][2] = fwd.z;
                        t.reorthonormalize();
                        node->setTransform(t);
                    }
                    ref.position_x = pos.x;
                    ref.position_z = pos.z;
                }
            }
        }
        m_oldOrigin = Vector(ox, 0.0f, oz);
    }
}
