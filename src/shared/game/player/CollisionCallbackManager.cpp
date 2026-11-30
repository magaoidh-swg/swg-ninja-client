// CollisionCallbackManager.cpp -- see CollisionCallbackManager.h for the seams.
#include "CollisionCallbackManager.h"

#include "ExitChain.h"
#include "NetworkId.h"
#include "Object.h"
#include "UtilityDiag.h"

#include <map>

namespace
{
    typedef std::map<int, CollisionCallbackManager::NoHitFunction> NoHitFunctionArray;
    typedef std::map<int, CollisionCallbackManager::OnHitByObjectFunction> OnHitRow;
    typedef std::map<int, OnHitRow> OnHitByObjectFunctionMatrix;
    typedef std::map<NetworkId, std::map<NetworkId, int> > IgnoreIntersectList;

    NoHitFunctionArray ms_NoHitFunctionArray;
    OnHitByObjectFunctionMatrix ms_functionMatrix;
    IgnoreIntersectList s_ignoreIntersectList;
    CollisionCallbackManager::ConvertObjectToIndexFunction ms_convertObjectToIndex = 0;
    CollisionCallbackManager::DoCollisionWithTerrainFunction ms_doCollisionWithTerrain = 0;
    bool ms_debugReport = false;
    bool s_installed = false;

    CollisionCallbackManager::CollisionWorldHooks s_worldHooks = { 0, 0, 0, 0 };
    CollisionCallbackManager::ObjectCollisionAccess s_access = { 0, 0, 0, 0 };

    void removeAtExit() { CollisionCallbackManager::remove(); }

    void worldHookMissing(const char *what)
    {
        UtilityDiag::unimplemented(what);
    }
}

CollisionCallbackManager::Result::Result()
    : m_pointOfCollision_p(), m_deltaToMoveBack_p(), m_newReflection_p(), m_normalOfSurface_p()
{
}

void CollisionCallbackManager::setCollisionWorldHooks(const CollisionWorldHooks *hooks)
{
    if (hooks)
        s_worldHooks = *hooks;
    else
    {
        CollisionWorldHooks none = { 0, 0, 0, 0 };
        s_worldHooks = none;
    }
}

void CollisionCallbackManager::setObjectCollisionAccess(const ObjectCollisionAccess *access)
{
    if (access)
        s_access = *access;
    else
    {
        ObjectCollisionAccess none = { 0, 0, 0, 0 };
        s_access = none;
    }
}

void CollisionCallbackManager::install(bool debugReport)
{
    if (s_worldHooks.registerNoCollisionDetectionThisFrame)
        s_worldHooks.registerNoCollisionDetectionThisFrame(noCollisionDetectionThisFrame);
    else
        worldHookMissing("CollisionCallbackManager::install: CollisionWorld::registerNoCollisionDetectionThisFrame not available");
    if (s_worldHooks.registerDoCollisionDetectionOnHit)
        s_worldHooks.registerDoCollisionDetectionOnHit(collisionDetectionOnHit);
    else
        worldHookMissing("CollisionCallbackManager::install: CollisionWorld::registerDoCollisionDetectionOnHit not available");
    if (s_worldHooks.registerDoCollisionWithTerrain)
        s_worldHooks.registerDoCollisionWithTerrain(doCollisionWithTerrain);
    else
        worldHookMissing("CollisionCallbackManager::install: CollisionWorld::registerDoCollisionWithTerrain not available");
    ms_debugReport = debugReport;                                                               // ConfigSharedCollision::getReportEvents
    s_installed = true;
    ExitChain::add(removeAtExit, "CollisionCallbackManagerNamespace::remove");
}

void CollisionCallbackManager::remove()
{
    s_installed = false;
    if (!s_ignoreIntersectList.empty())
        UtilityDiag::warning("CollisionCallbackManagerNamespace::remove() The s_ignoreIntersectList is not empty(%u), this is a sign of a reference counting problem.",
                             static_cast<unsigned>(s_ignoreIntersectList.size()));
}

bool CollisionCallbackManager::isInstalled() { return s_installed; }
bool CollisionCallbackManager::getDebugReport() { return ms_debugReport; }

void CollisionCallbackManager::registerCanTestCollisionDetectionOnObjectThisFrame(CanTestCollisionDetectionOnObjectThisFrameFunction function)
{
    if (s_worldHooks.registerCanTestCollisionDetectionOnObjectThisFrame)
        s_worldHooks.registerCanTestCollisionDetectionOnObjectThisFrame(function);
    else
        worldHookMissing("CollisionCallbackManager::registerCanTestCollisionDetectionOnObjectThisFrame: CollisionWorld not available");
}

void CollisionCallbackManager::registerNoHitFunction(NoHitFunction function, int theObjectGOT)
{
    ms_NoHitFunctionArray[theObjectGOT] = function;
}

void CollisionCallbackManager::registerOnHitFunction(OnHitByObjectFunction function, int theObjectGOT, int ObjectThatWasHitByGOT)
{
    ms_functionMatrix[theObjectGOT][ObjectThatWasHitByGOT] = function;
}

void CollisionCallbackManager::registerConvertObjectToIndexFunction(ConvertObjectToIndexFunction function) { ms_convertObjectToIndex = function; }
void CollisionCallbackManager::registerDoCollisionWithTerrainFunction(DoCollisionWithTerrainFunction function) { ms_doCollisionWithTerrain = function; }

std::vector<CollisionCallbackManager::IgnoreEntry> CollisionCallbackManager::getIgnoreListForTesting()
{
    std::vector<IgnoreEntry> entries;
    for (IgnoreIntersectList::const_iterator i = s_ignoreIntersectList.begin(); i != s_ignoreIntersectList.end(); ++i)
        for (std::map<NetworkId, int>::const_iterator j = i->second.begin(); j != i->second.end(); ++j)
        {
            IgnoreEntry e = { i->first, j->first, j->second };
            entries.push_back(e);
        }
    return entries;
}

void CollisionCallbackManager::clearRegistrationsForTesting()
{
    ms_NoHitFunctionArray.clear();
    ms_functionMatrix.clear();
    s_ignoreIntersectList.clear();
    ms_convertObjectToIndex = 0;
    ms_doCollisionWithTerrain = 0;
}

// ----------------------------------------------------------------------------------------------------------------------------------
// intersect and reflect

namespace
{
    // The client is x87 code: inside one statement every temporary stays in an extended precision register (the process runs at 53 bit precision, which `double`
    // reproduces bit for bit) and a value is rounded to float only where the compiler stored it to memory.  The functions below replay the evaluation orders and
    // the store points of the original.
    inline double D(float v) { return static_cast<double>(v); }
    inline float F(double v) { return static_cast<float>(v); }

    // delta = pointB - pointA (three float stores), normalised with Vector::normalize
    bool queryDirection(const CollisionCallbackManager::QueryCapsule &capsule, Vector &direction_w)
    {
        direction_w = Vector(F(D(capsule.pointB.x) - D(capsule.pointA.x)), F(D(capsule.pointB.y) - D(capsule.pointA.y)), F(D(capsule.pointB.z) - D(capsule.pointA.z)));
        return direction_w.normalize();
    }
}

bool CollisionCallbackManager::intersectAndReflect(Object *const object, Object *const wasHitByThisObject, Result &result)
{
    if (!s_ignoreIntersectList.empty())
    {
        NetworkId first(object->getNetworkId());
        NetworkId second(wasHitByThisObject->getNetworkId());
        if (second < first)                                      // signed high word, then unsigned low word
        {
            first = wasHitByThisObject->getNetworkId();
            second = object->getNetworkId();
        }
        IgnoreIntersectList::const_iterator i = s_ignoreIntersectList.find(first);
        if (i != s_ignoreIntersectList.end() && i->second.find(second) != i->second.end())
            return false;
    }

    if (!s_access.getQueryCapsule_w || !s_access.intersectExtent_l)
    {
        worldHookMissing("CollisionCallbackManager::intersectAndReflect: CollisionProperty query capsule / extent intersect not available");
        return false;
    }

    QueryCapsule capsule;
    s_access.getQueryCapsule_w(object, capsule);
    Vector direction_w;
    if (!queryDirection(capsule, direction_w))
        return false;

    // end = pointB + direction * radius: the x and y products stay in registers, the z product is stored to a float temporary first (fstp [ebp-0x4c])
    const double radius = D(capsule.radius);
    const double productX = D(direction_w.x) * radius;
    const double productY = D(direction_w.y) * radius;
    const float productZ = F(D(direction_w.z) * radius);
    const Vector begin_w(capsule.pointA);
    const Vector end_w(F(D(capsule.pointB.x) + productX), F(D(capsule.pointB.y) + productY), F(D(capsule.pointB.z) + D(productZ)));
    const Vector begin_l(wasHitByThisObject->rotateTranslate_w2o(begin_w));      // Transform
    const Vector end_l(wasHitByThisObject->rotateTranslate_w2o(end_w));

    if (s_access.updateExtentIfNeeded)
        s_access.updateExtentIfNeeded(wasHitByThisObject);       // only when the property's dirty byte is set; the seam decides

    Vector normal_l;
    float time = 0.0f;
    if (!s_access.intersectExtent_l(wasHitByThisObject, begin_l, end_l, normal_l, time))
        return false;

    const double t = D(time);
    const Vector pointOfCollision_w(F((D(end_w.x) - D(begin_w.x)) * t + D(begin_w.x)), F((D(end_w.y) - D(begin_w.y)) * t + D(begin_w.y)), F((D(end_w.z) - D(begin_w.z)) * t + D(begin_w.z)));
    const Vector normal_w(wasHitByThisObject->rotate_o2w(normal_l));                          // Transform

    result.m_pointOfCollision_p = pointOfCollision_w;
    result.m_normalOfSurface_p = normal_w;
    result.m_deltaToMoveBack_p = Vector(F(D(pointOfCollision_w.x) - D(end_w.x)), F(D(pointOfCollision_w.y) - D(end_w.y)), F(D(pointOfCollision_w.z) - D(end_w.z)));

    // reflection: dot((-direction), normal) summed z, y, x in extended precision; scale = float(2 * dot) times the normal (three float
    // stores); result = scaled - (-direction) (three float stores)
    const Vector o(-direction_w.x, -direction_w.y, -direction_w.z);
    const double dot = (D(o.z) * D(normal_w.z) + D(o.y) * D(normal_w.y)) + D(o.x) * D(normal_w.x);
    const float scale = F(dot + dot);
    const float sx = F(D(scale) * D(normal_w.x)), sy = F(D(scale) * D(normal_w.y)), sz = F(D(scale) * D(normal_w.z));
    result.m_newReflection_p = Vector(F(D(sx) - D(o.x)), F(D(sy) - D(o.y)), F(D(sz) - D(o.z)));
    return true;
}

bool CollisionCallbackManager::intersectAndReflectWithTerrain(Object *const object, Result &result)
{
    if (!s_access.getQueryCapsule_w || !s_access.collideTerrain)
    {
        worldHookMissing("CollisionCallbackManager::intersectAndReflectWithTerrain: CollisionProperty query capsule / TerrainObject::collide not available");
        return false;
    }

    QueryCapsule capsule;
    s_access.getQueryCapsule_w(object, capsule);
    Vector direction_w;
    if (!queryDirection(capsule, direction_w))
        return false;

    // end = pointB + direction * radius: here the x and y products are stored to float temporaries (fstp [ebp-0x54], fstp [ebp+8]); the z product stays in a register
    const double radius = D(capsule.radius);
    const double productZ = D(direction_w.z) * radius;
    const float productY = F(D(direction_w.y) * radius);
    const float productX = F(D(direction_w.x) * radius);
    const Vector begin_w(capsule.pointA);
    const Vector end_w(F(D(capsule.pointB.x) + D(productX)), F(D(capsule.pointB.y) + D(productY)), F(D(capsule.pointB.z) + productZ));

    Vector point_w;
    Vector normal_w;
    if (!s_access.collideTerrain(begin_w, end_w, point_w, normal_w))          // TerrainObject::getConstInstance() != 0 && collide(begin, end, info)
        return false;

    result.m_pointOfCollision_p = point_w;
    result.m_normalOfSurface_p = normal_w;
    result.m_deltaToMoveBack_p = Vector(F(D(point_w.x) - D(end_w.x)), F(D(point_w.y) - D(end_w.y)), F(D(point_w.z) - D(end_w.z)));

    // T = 2 * ((n.y*o.y + o.x*n.x) + n.z*o.z) in extended precision; x and y are T*n rounded to float before subtracting o, z is not
    const Vector o(-direction_w.x, -direction_w.y, -direction_w.z);
    double t = (D(normal_w.y) * D(o.y) + D(o.x) * D(normal_w.x)) + D(normal_w.z) * D(o.z);
    t = t + t;
    const float rx = F(t * D(normal_w.x));
    const float ry = F(t * D(normal_w.y));
    result.m_newReflection_p = Vector(F(D(rx) - D(o.x)), F(D(ry) - D(o.y)), F(t * D(normal_w.z) - D(o.z)));
    return true;
}

// ----------------------------------------------------------------------------------------------------------------------------------
// CollisionWorld callbacks

void CollisionCallbackManager::noCollisionDetectionThisFrame(Object *const object)
{
    if (!ms_convertObjectToIndex)
        UtilityDiag::fatal("CollisionCallbackManagerNamespace::noCollisionDetectionThisFrame: ms_convertObjectToIndex == NULL.");
    if (!object)
        UtilityDiag::fatal("CollisionCallbackManagerNamespace::noCollisionDetectionThisFrame: object == NULL.");

    const int index = ms_convertObjectToIndex(object);
    NoHitFunctionArray::const_iterator ii = ms_NoHitFunctionArray.find(index);
    const NoHitFunction function = (ii != ms_NoHitFunctionArray.end()) ? ii->second : 0;
    if (function)
        function(object);
}

bool CollisionCallbackManager::collisionDetectionOnHit(Object *const object, Object *const wasHitByThisObject)
{
    if (!ms_convertObjectToIndex)
        UtilityDiag::fatal("CollisionCallbackManagerNamespace::collisionDetectionOnHit: ms_convertObjectToIndex == NULL.");
    if (!object)
        UtilityDiag::fatal("CollisionCallbackManagerNamespace::collisionDetectionOnHit: object == NULL.");
    if (!wasHitByThisObject)
        UtilityDiag::fatal("CollisionCallbackManagerNamespace::collisionDetectionOnHit: wasHitByThisObject == NULL.");

    OnHitByObjectFunction function = 0;
    const int objectColumn = ms_convertObjectToIndex(object);
    const int wasHitByThisObjectRow = ms_convertObjectToIndex(wasHitByThisObject);

    OnHitByObjectFunctionMatrix::const_iterator ii = ms_functionMatrix.find(objectColumn);
    if (ii != ms_functionMatrix.end())
    {
        OnHitRow::const_iterator jj = ii->second.find(wasHitByThisObjectRow);
        function = (jj != ii->second.end()) ? jj->second : 0;
    }
    if (function)
        return function(object, wasHitByThisObject);
    return false;
}

bool CollisionCallbackManager::doCollisionWithTerrain(Object *const object)
{
    if (ms_doCollisionWithTerrain)
        return ms_doCollisionWithTerrain(object);
    return false;
}

// ----------------------------------------------------------------------------------------------------------------------------------
// ignore list

void CollisionCallbackManager::addIgnoreIntersect(const NetworkId &networkId1, const NetworkId &networkId2)
{
    NetworkId first(networkId1);
    NetworkId second(networkId2);
    if (second < first)
    {
        first = networkId2;
        second = networkId1;
    }

    IgnoreIntersectList::iterator iterIgnoreIntersectList = s_ignoreIntersectList.find(first);
    if (iterIgnoreIntersectList != s_ignoreIntersectList.end())
    {
        std::map<NetworkId, int>::iterator iter = iterIgnoreIntersectList->second.find(second);
        if (iter != iterIgnoreIntersectList->second.end())
        {
            ++iter->second;
            return;
        }
    }

    std::map<NetworkId, int> newEntry;
    newEntry.insert(std::make_pair(second, 1));
    s_ignoreIntersectList.insert(std::make_pair(first, newEntry));     // no-op when `first` already has an entry (binary quirk, see header)
}

void CollisionCallbackManager::removeIgnoreIntersect(const NetworkId &networkId1, const NetworkId &networkId2)
{
    NetworkId first(networkId1);
    NetworkId second(networkId2);
    if (second < first)
    {
        first = networkId2;
        second = networkId1;
    }

    IgnoreIntersectList::iterator iterIgnoreIntersectList = s_ignoreIntersectList.find(first);
    if (iterIgnoreIntersectList != s_ignoreIntersectList.end())
    {
        std::map<NetworkId, int>::iterator iter = iterIgnoreIntersectList->second.find(second);
        if (iter != iterIgnoreIntersectList->second.end())
        {
            if (--iter->second <= 0)
            {
                iterIgnoreIntersectList->second.erase(iter);
                if (iterIgnoreIntersectList->second.empty())
                    s_ignoreIntersectList.erase(iterIgnoreIntersectList);
            }
        }
    }
}

int CollisionCallbackManager::getIgnoredIntersectionCount() { return static_cast<int>(s_ignoreIntersectList.size()); }
