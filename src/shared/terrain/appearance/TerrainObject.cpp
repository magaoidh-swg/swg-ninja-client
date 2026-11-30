// TerrainObject.cpp -- see TerrainObject.h.
#include "TerrainObject.h"

#include "ConfigSharedTerrain.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Transform.h"
#include "X87Precision.h"

#include <cfloat>
#include <cmath>

namespace
{
    TerrainObject *s_instance = nullptr;
    bool s_useCache = true;
    bool s_debugReport = false;
    std::vector<TerrainObject::TerrainChangedFunction> s_terrainChangedFunctions;
    const float kInvalidPosition = FLT_MAX;
    TerrainObject::DestroyingFunction s_destroyingFunction = nullptr;   // improvement, not in the original
    TerrainObject::HeightReuser s_heightReuser = nullptr;               // improvement, not in the original

    // The result of the collision queries: object, point, normal (the first 0x1c bytes of CollisionInfo, see ClientWorld.h)
    struct CollisionInfoLayout
    {
        const Object *object;      // +0
        Vector point;              // +4
        Vector normal;             // +0x10
    };

    inline float asFloat(double v) { return static_cast<float>(v); }

    // The normal rotation the compiler inlined into the query members (Transform::rotate_l2p, rows summed in two different orders):
    //  variant A (getHeight with normal, collide): x = (m02 nz + m01 ny) + m00 nx, y = (m12 nz + m10 nx) + m11 ny, z = (m22 nz + m20 nx) + m21 ny
    //  variant B (collideObjects, approximateCollideObjects): x as A, y = (m11 ny + m10 nx) + m12 nz, z = (m21 ny + m20 nx) + m22 nz
    // The matrix is read through the transform's local frame accessors (row r, column c = element [r][c]).
    Vector rotateNormalA(const Transform &t, const Vector &n)
    {
        const X87::Rounder rd;
        const float (*m)[4] = t.getMatrix();
        const double x = rd(rd(rd(static_cast<double>(m[0][2]) * n.z) + rd(static_cast<double>(m[0][1]) * n.y)) + rd(static_cast<double>(m[0][0]) * n.x));
        const double y = rd(rd(rd(static_cast<double>(m[1][2]) * n.z) + rd(static_cast<double>(m[1][0]) * n.x)) + rd(static_cast<double>(m[1][1]) * n.y));
        const double z = rd(rd(rd(static_cast<double>(m[2][2]) * n.z) + rd(static_cast<double>(m[2][0]) * n.x)) + rd(static_cast<double>(m[2][1]) * n.y));
        return Vector(asFloat(x), asFloat(y), asFloat(z));
    }
    Vector rotateNormalB(const Transform &t, const Vector &n)
    {
        const X87::Rounder rd;
        const float (*m)[4] = t.getMatrix();
        const double x = rd(rd(rd(static_cast<double>(m[0][1]) * n.y) + rd(static_cast<double>(m[0][2]) * n.z)) + rd(static_cast<double>(m[0][0]) * n.x));
        const double y = rd(rd(rd(static_cast<double>(m[1][1]) * n.y) + rd(static_cast<double>(m[1][0]) * n.x)) + rd(static_cast<double>(m[1][2]) * n.z));
        const double z = rd(rd(rd(static_cast<double>(m[2][1]) * n.y) + rd(static_cast<double>(m[2][0]) * n.x)) + rd(static_cast<double>(m[2][2]) * n.z));
        return Vector(asFloat(x), asFloat(y), asFloat(z));
    }
}

// =====================================================================================================================================
// statics
// =====================================================================================================================================

// DebugFlags::registerFlag("SharedTerrain", "debugReport", 0), ExitChain "TerrainObject::remove" (= unregisterFlag)
void TerrainObject::install()
{
    DebugFlags::registerFlag(s_debugReport, "SharedTerrain", "debugReport", &TerrainObject::debugDump, 0);
    ExitChain::add([]() { DebugFlags::unregisterFlag(s_debugReport); }, "TerrainObject::remove", 0, false);
}

TerrainObject *TerrainObject::getInstance() { return s_instance; }
const TerrainObject *TerrainObject::getConstInstance() { return s_instance; }
void TerrainObject::setUseCache(bool useCache) { s_useCache = useCache; }

// std::vector::push_back
void TerrainObject::addTerrainChangedFunction(TerrainChangedFunction terrainChangedFunction) { s_terrainChangedFunctions.push_back(terrainChangedFunction); }

// calls every registered function with the extent
void TerrainObject::terrainChanged(const Rectangle2d &extent2d)
{
    for (size_t i = 0; i < s_terrainChangedFunctions.size(); ++i)
        s_terrainChangedFunctions[i](extent2d);
}

// the appearance's debugDump (slot 92) when there is an instance
void TerrainObject::debugDump()
{
    if (s_instance)
        s_instance->getCastedAppearance()->debugDump();
}

float TerrainObject::getMaximumValidHeightInMeters() { return ConfigSharedTerrain::getMaximumValidHeightInMeters(); }

// Improvement, no counterpart in the original: see TerrainObject.h
void TerrainObject::setDestroyingFunction(DestroyingFunction destroyingFunction) { s_destroyingFunction = destroyingFunction; }
TerrainObject::DestroyingFunction TerrainObject::getDestroyingFunction() { return s_destroyingFunction; }

// Improvement, no counterpart in the original: see TerrainObject.h
void TerrainObject::setHeightReuser(HeightReuser reuser) { s_heightReuser = reuser; }
TerrainObject::HeightReuser TerrainObject::getHeightReuser() { return s_heightReuser; }

// =====================================================================================================================================
// construction
// =====================================================================================================================================

void TerrainObject::initializeCaches()
{
    m_cachedPositionX = kInvalidPosition;
    m_cachedPositionZ = kInvalidPosition;
    m_cachedPositionHeight = 0.0f;
    m_cachedPositionNormalX = kInvalidPosition;
    m_cachedPositionNormalZ = kInvalidPosition;
    m_cachedPositionNormalHeight = 0.0f;
    m_cachedPositionNormalNormal = Vector::unitY;
    m_cachedPositionWaterX = kInvalidPosition;
    m_cachedPositionWaterZ = kInvalidPosition;
    m_cachedPositionWaterHeight = 0.0f;
}

// Object, the three caches, vptr, the instance pointer = this
TerrainObject::TerrainObject() : Object()
{
    initializeCaches();
    s_instance = this;
}

// the same, then Object::addNotification
TerrainObject::TerrainObject(const ObjectNotification &notification) : Object()
{
    initializeCaches();
    s_instance = this;
    addNotification(notification);
}

// leaves the world when in it (the non virtual TerrainObject::removeFromWorld = Object's body), clears the instance.
// Improvement ([ClientImprovements] safeTeardown): the destroying function runs first, while the object is whole (see TerrainObject.h); there is none with the key off.
TerrainObject::~TerrainObject()
{
    if (s_destroyingFunction)
        s_destroyingFunction(*this);
    if (isInWorld())
        Object::removeFromWorld();
    s_instance = nullptr;
}

TerrainObject::CacheState TerrainObject::getCacheState() const
{
    CacheState state;
    state.heightX = m_cachedPositionX;
    state.heightZ = m_cachedPositionZ;
    state.height = m_cachedPositionHeight;
    state.normalX = m_cachedPositionNormalX;
    state.normalZ = m_cachedPositionNormalZ;
    state.normalHeight = m_cachedPositionNormalHeight;
    state.normal = m_cachedPositionNormalNormal;
    state.waterX = m_cachedPositionWaterX;
    state.waterZ = m_cachedPositionWaterZ;
    state.waterHeight = m_cachedPositionWaterHeight;
    return state;
}

// =====================================================================================================================================
// placing objects
// =====================================================================================================================================

// the object must be in the world and in the world cell; its position is replaced by (x, terrain height, z).  The pre-CU member ignores alignToTerrain.
// The write goes through the object's parent: world position -> parent frame when the object is attached to something, then positionChanged(false, old position).
bool TerrainObject::placeObject(Object &object, bool, bool forceChunkCreation) const
{
    if (!object.isInWorld() || !object.isInWorldCell())
        return false;
    const Vector position = object.getTransform_o2w().getPosition_p();
    float height = 0.0f;
    const bool found = forceChunkCreation ? getHeightForceChunkCreation(position, height) : getHeight(position, height);
    if (!found)
        return false;
    object.setPosition_w(Vector(position.x, height, position.z));
    return true;
}

// the height the object stands at: the real ground, or the water table minus the swim height when that is higher
bool TerrainObject::getLogicalHeight(const Vector &position_w, float swimHeight, float &logicalHeight, float &realHeight) const
{
    if (!getHeight(position_w, realHeight))
        return false;
    float waterHeight = 0.0f;
    const X87::Rounder rd;
    if (getWaterHeight(position_w, waterHeight))
    {
        const double lowered = rd(static_cast<double>(waterHeight) - static_cast<double>(swimHeight));
        if (static_cast<double>(realHeight) < lowered)
        {
            logicalHeight = asFloat(lowered);
            return true;
        }
    }
    logicalHeight = realHeight;
    return true;
}

bool TerrainObject::getLogicalHeight(const Vector &position_w, float swimHeight, float &logicalHeight, float &realHeight, Vector &normal) const
{
    if (!getHeight(position_w, realHeight, normal))
        return false;
    float waterHeight = 0.0f;
    const X87::Rounder rd;
    if (getWaterHeight(position_w, waterHeight))
    {
        const double lowered = rd(static_cast<double>(waterHeight) - static_cast<double>(swimHeight));
        if (static_cast<double>(realHeight) < lowered)
        {
            logicalHeight = asFloat(lowered);
            return true;
        }
    }
    logicalHeight = realHeight;
    return true;
}

// =====================================================================================================================================
// cached queries
// =====================================================================================================================================

// appearance slot 46
bool TerrainObject::getHeight(const Vector &position_w, float &height) const
{
    const float x = position_w.x;
    const float z = position_w.z;
    if (s_useCache && x == m_cachedPositionX && z == m_cachedPositionZ)
    {
        height = m_cachedPositionHeight;
        return true;
    }
    const Vector position_o = getTransform_o2w().rotateTranslate_p2l(position_w);
    const bool result = getCastedAppearance()->getHeight(position_o, height);
    if (result)
    {
        m_cachedPositionX = x;
        m_cachedPositionZ = z;
        m_cachedPositionHeight = height;
    }
    else
    {
        m_cachedPositionX = kInvalidPosition;
        m_cachedPositionZ = kInvalidPosition;
    }
    return result;
}

// appearance slot 45; the normal is brought into world space
bool TerrainObject::getHeight(const Vector &position_w, float &height, Vector &normal) const
{
    const float x = position_w.x;
    const float z = position_w.z;
    if (s_useCache && x == m_cachedPositionNormalX && z == m_cachedPositionNormalZ)
    {
        height = m_cachedPositionNormalHeight;
        normal = m_cachedPositionNormalNormal;
        return true;
    }
    const Vector position_o = getTransform_o2w().rotateTranslate_p2l(position_w);
    const bool result = getCastedAppearance()->getHeight(position_o, height, normal);
    if (result)
    {
        normal = rotateNormalA(getTransform_o2w(), normal);
        m_cachedPositionNormalX = x;
        m_cachedPositionNormalZ = z;
        m_cachedPositionNormalHeight = height;
        m_cachedPositionNormalNormal = normal;
    }
    else
    {
        m_cachedPositionNormalX = kInvalidPosition;
        m_cachedPositionNormalZ = kInvalidPosition;
    }
    return result;
}

// Improvement ([ClientImprovements] fastObjectWork; new code, no counterpart in the original): above, step for step, with the appearance's query (slot 45)
// answered by the reuser (TerrainObject.h).  Without a reuser it is getHeight.
bool TerrainObject::getHeightReusing(const Vector &position_w, float &height, Vector &normal, FastAlters::TerrainHeightReuse &reuse) const
{
    if (!s_heightReuser)
        return getHeight(position_w, height, normal);
    const float x = position_w.x;
    const float z = position_w.z;
    if (s_useCache && x == m_cachedPositionNormalX && z == m_cachedPositionNormalZ)
    {
        height = m_cachedPositionNormalHeight;
        normal = m_cachedPositionNormalNormal;
        return true;
    }
    const Vector position_o = getTransform_o2w().rotateTranslate_p2l(position_w);
    const bool result = s_heightReuser(*getCastedAppearance(), position_o, height, normal, reuse);   // = getCastedAppearance()->getHeight(position_o, height, normal)
    if (result)
    {
        normal = rotateNormalA(getTransform_o2w(), normal);
        m_cachedPositionNormalX = x;
        m_cachedPositionNormalZ = z;
        m_cachedPositionNormalHeight = height;
        m_cachedPositionNormalNormal = normal;
    }
    else
    {
        m_cachedPositionNormalX = kInvalidPosition;
        m_cachedPositionNormalZ = kInvalidPosition;
    }
    return result;
}

// appearance slot 50
bool TerrainObject::getWaterHeight(const Vector &position_w, float &height) const
{
    const float x = position_w.x;
    const float z = position_w.z;
    if (s_useCache && x == m_cachedPositionWaterX && z == m_cachedPositionWaterZ)
    {
        height = m_cachedPositionWaterHeight;
        return true;
    }
    const Vector position_o = getTransform_o2w().rotateTranslate_p2l(position_w);
    const bool result = getCastedAppearance()->getWaterHeight(position_o, height);
    if (result)
    {
        m_cachedPositionWaterX = x;
        m_cachedPositionWaterZ = z;
        m_cachedPositionWaterHeight = height;
    }
    else
    {
        m_cachedPositionWaterX = kInvalidPosition;
        m_cachedPositionWaterZ = kInvalidPosition;
    }
    return result;
}

// the position is below the water table
bool TerrainObject::isBelowWater(const Vector &position_w) const
{
    float waterHeight = 0.0f;
    return getWaterHeight(position_w, waterHeight) && position_w.y < waterHeight;
}

// =====================================================================================================================================
// forwarders
// =====================================================================================================================================

// slot 47 (returns the appearance's result)
bool TerrainObject::getHeightForceChunkCreation(const Vector &position_w, float &height) const
{
    return getCastedAppearance()->getHeightForceChunkCreation(getTransform_o2w().rotateTranslate_p2l(position_w), height);
}

const ObjectTemplate *TerrainObject::getSurfaceProperties(const Vector &position_w) const
{
    return getCastedAppearance()->getSurfaceProperties(getTransform_o2w().rotateTranslate_p2l(position_w));
}

int TerrainObject::getTerrainType(const Vector &position_w) const
{
    return getCastedAppearance()->getTerrainType(getTransform_o2w().rotateTranslate_p2l(position_w));
}

bool TerrainObject::getWater(const Rectangle2d &rectangle) const { return getCastedAppearance()->getWater(rectangle); }
bool TerrainObject::getSlope(const Rectangle2d &rectangle) const { return getCastedAppearance()->getSlope(rectangle); }
bool TerrainObject::getWater(int chunkX, int chunkZ) const { return getCastedAppearance()->getWater(chunkX, chunkZ); }
bool TerrainObject::getSlope(int chunkX, int chunkZ) const { return getCastedAppearance()->getSlope(chunkX, chunkZ); }

float TerrainObject::getChunkWidthInMeters() const { return getCastedAppearance()->getChunkWidthInMeters(); }
float TerrainObject::getMapWidthInMeters() const { return getCastedAppearance()->getMapWidthInMeters(); }
int TerrainObject::getNumberOfChunks() const { return getCastedAppearance()->getNumberOfChunks(); }

bool TerrainObject::hasHighLevelOfDetailTerrain(const Vector &position_w) const
{
    return getCastedAppearance()->hasHighLevelOfDetailTerrain(getTransform_o2w().rotateTranslate_p2l(position_w));
}

// slot 61: the x of the object space position, ((z - tz) * m20 + (y - ty) * m10) + (x - tx) * m00 (differences stay in registers), then the appearance's calculateChunkX
int TerrainObject::calculateChunkX(const Vector &position_w) const
{
    const X87::Rounder rd;
    const float (*m)[4] = getTransform_o2w().getMatrix();
    const double dz = rd(static_cast<double>(position_w.z) - m[2][3]);
    const double dy = rd(static_cast<double>(position_w.y) - m[1][3]);
    const double dx = rd(static_cast<double>(position_w.x) - m[0][3]);
    const double value = rd(rd(rd(dz * m[2][0]) + rd(dy * m[1][0])) + rd(dx * m[0][0]));
    return getCastedAppearance()->calculateChunkX(asFloat(value));
}

// slot 62: ((z - tz) * m22 + (y - ty) * m12) + (x - tx) * m02
int TerrainObject::calculateChunkZ(const Vector &position_w) const
{
    const X87::Rounder rd;
    const float (*m)[4] = getTransform_o2w().getMatrix();
    const double dz = rd(static_cast<double>(position_w.z) - m[2][3]);
    const double dy = rd(static_cast<double>(position_w.y) - m[1][3]);
    const double dx = rd(static_cast<double>(position_w.x) - m[0][3]);
    const double value = rd(rd(rd(dz * m[2][2]) + rd(dy * m[1][2])) + rd(dx * m[0][2]));
    return getCastedAppearance()->calculateChunkZ(asFloat(value));
}

float TerrainObject::getChunkHeight(int chunkX, int chunkZ) const { return getCastedAppearance()->getChunkHeight(chunkX, chunkZ); }

const BoxExtent *TerrainObject::getChunkExtent(const Vector &position_w) const
{
    return getCastedAppearance()->getChunkExtent(getTransform_o2w().rotateTranslate_p2l(position_w));
}

const BoxExtent *TerrainObject::getChunkExtentForceChunkCreation(const Vector &position_w) const
{
    return getCastedAppearance()->getChunkExtentForceChunkCreation(getTransform_o2w().rotateTranslate_p2l(position_w));
}

// =====================================================================================================================================
// collision
// =====================================================================================================================================

// slot 3 with the default CollideParameters; on a hit the info gets this object, the point in world space and the normal in world space
bool TerrainObject::collide(const Vector &start_w, const Vector &end_w, void *collisionInfo) const
{
    const Transform &t = getTransform_o2w();
    const Vector end_o = t.rotateTranslate_p2l(end_w);
    const Vector start_o = t.rotateTranslate_p2l(start_w);
    if (!getCastedAppearance()->collide(start_o, end_o, nullptr, collisionInfo))
        return false;
    CollisionInfoLayout *info = static_cast<CollisionInfoLayout *>(collisionInfo);
    info->object = this;
    info->point = t.rotateTranslate_l2p(info->point);
    info->normal = rotateNormalA(t, info->normal);
    return true;
}

// slot 66: both ends into the object frame, the result stays in object space (the original does not transform it back)
bool TerrainObject::collideForceChunkCreation(const Vector &start_w, const Vector &end_w, void *collisionInfo)
{
    const Transform &t = getTransform_o2w();
    const Vector end_o = t.rotateTranslate_p2l(end_w);
    const Vector start_o = t.rotateTranslate_p2l(start_w);
    return getCastedAppearance()->collideForceChunkCreation(start_o, end_o, collisionInfo);
}

// slot 69: like collide but the info's object is not set and the normal is rotated with variant B
bool TerrainObject::collideObjects(const Vector &start_w, const Vector &end_w, void *collisionInfo) const
{
    const Transform &t = getTransform_o2w();
    const Vector end_o = t.rotateTranslate_p2l(end_w);
    const Vector start_o = t.rotateTranslate_p2l(start_w);
    if (!getCastedAppearance()->collideObjects(start_o, end_o, collisionInfo))
        return false;
    CollisionInfoLayout *info = static_cast<CollisionInfoLayout *>(collisionInfo);
    info->point = t.rotateTranslate_l2p(info->point);
    info->normal = rotateNormalB(t, info->normal);
    return true;
}

bool TerrainObject::approximateCollideObjects(const Vector &start_w, const Vector &end_w, void *collisionInfo) const
{
    const Transform &t = getTransform_o2w();
    const Vector end_o = t.rotateTranslate_p2l(end_w);
    const Vector start_o = t.rotateTranslate_p2l(start_w);
    if (!getCastedAppearance()->approximateCollideObjects(start_o, end_o, collisionInfo))
        return false;
    CollisionInfoLayout *info = static_cast<CollisionInfoLayout *>(collisionInfo);
    info->point = t.rotateTranslate_l2p(info->point);
    info->normal = rotateNormalB(t, info->normal);
    return true;
}

// =====================================================================================================================================
// rendering / environment / reference objects (one line forwarders)
// =====================================================================================================================================

void TerrainObject::preRender(const Camera *camera) const { getCastedAppearance()->preRender(camera); }
void TerrainObject::postRender() const { getCastedAppearance()->postRender(); }

void TerrainObject::addReferenceObject(const Object *object) { getCastedAppearance()->addReferenceObject(object); }
int TerrainObject::getNumberOfReferenceObjects() const { return getCastedAppearance()->getNumberOfReferenceObjects(); }
void TerrainObject::removeReferenceObject(const Object *object) { getCastedAppearance()->removeReferenceObject(object); }
void TerrainObject::removeAllReferenceObjects() { getCastedAppearance()->removeAllReferenceObjects(); }
bool TerrainObject::isReferenceObject(const Object *object) const { return getCastedAppearance()->isReferenceObject(object); }

bool TerrainObject::getPauseEnvironment() const { return getCastedAppearance()->getPauseEnvironment(); }
void TerrainObject::setPauseEnvironment(bool pauseEnvironment) { getCastedAppearance()->setPauseEnvironment(pauseEnvironment); }
float TerrainObject::getEnvironmentCycleTime() const { return getCastedAppearance()->getEnvironmentCycleTime(); }
swg::terrain::PackedRgb TerrainObject::getClearColor() const { return getCastedAppearance()->getClearColor(); }
swg::terrain::PackedRgb TerrainObject::getFogColor() const { return getCastedAppearance()->getFogColor(); }
float TerrainObject::getFogDensity() const { return getCastedAppearance()->getFogDensity(); }
void TerrainObject::getTime(int &hour, int &minute) const { getCastedAppearance()->getTime(hour, minute); }
float TerrainObject::getTime() const { return getCastedAppearance()->getTime(); }
void TerrainObject::setTime(float time, bool force) { getCastedAppearance()->setTime(time, force); }
bool TerrainObject::isDay() const { return getCastedAppearance()->isDay(); }

void TerrainObject::addClearCollidableFloraObject(const Object *object, const Vector &position_w, float radius)
{
    getCastedAppearance()->addClearCollidableFloraObject(object, position_w, radius);
}
void TerrainObject::removeClearCollidableFloraObject(const Object *object) { getCastedAppearance()->removeClearCollidableFloraObject(object); }
void TerrainObject::addClearNonCollidableFloraObject(const Object *object, const TerrainAppearance::ClearFloraEntryList &list)
{
    getCastedAppearance()->addClearNonCollidableFloraObject(object, list);
}
void TerrainObject::removeClearNonCollidableFloraObject(const Object *object) { getCastedAppearance()->removeClearNonCollidableFloraObject(object); }

// slot 85 (0.0 without an instance)
float TerrainObject::getHighLevelOfDetailThreshold() { return s_instance ? s_instance->getCastedAppearance()->getHighLevelOfDetailThreshold() : 0.0f; }
void TerrainObject::setHighLevelOfDetailThreshold(float value) { if (s_instance) s_instance->getCastedAppearance()->setHighLevelOfDetailThreshold(value); }
// slot 87 (1.0 without an instance)
float TerrainObject::getLevelOfDetailThreshold() { return s_instance ? s_instance->getCastedAppearance()->getLevelOfDetailThreshold() : 1.0f; }
void TerrainObject::setLevelOfDetailThreshold(float value) { if (s_instance) s_instance->getCastedAppearance()->setLevelOfDetailThreshold(value); }

void TerrainObject::drawExtents(const Vector &position_w) const
{
    getCastedAppearance()->drawExtents(getTransform_o2w().rotateTranslate_p2l(position_w));
}

void TerrainObject::getPolygonSoup(const Rectangle2d &extent2d_w, IndexedTriangleList &indexedTriangleList) const { getCastedAppearance()->getPolygonSoup(extent2d_w, indexedTriangleList); }
void TerrainObject::invalidateRegion(const Rectangle2d &extent2d) { getCastedAppearance()->invalidateRegion(extent2d); }
void TerrainObject::purgeChunks() { getCastedAppearance()->purgeChunks(); }

bool TerrainObject::isWithinTerrainBoundaries(const Vector &position_w) const
{
    const X87::Rounder rd;
    const double half = rd(static_cast<double>(getMapWidthInMeters()) * 0.5);
    if (std::fabs(static_cast<double>(position_w.x)) > half)
        return false;
    if (std::fabs(static_cast<double>(position_w.z)) > half)
        return false;
    const float absoluteY = static_cast<float>(std::fabs(static_cast<double>(position_w.y)));
    return !(static_cast<double>(getMaximumValidHeightInMeters()) < static_cast<double>(absoluteY));
}

bool TerrainObject::isPassable(const Vector &position_w) const { return getCastedAppearance()->isPassable(position_w); }
bool TerrainObject::isPassableForceChunkCreation(const Vector &position_w) const { return getCastedAppearance()->isPassableForceChunkCreation(position_w); }
