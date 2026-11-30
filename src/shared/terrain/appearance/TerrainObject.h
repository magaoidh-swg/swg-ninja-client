// TerrainObject.h -- the world object that carries the terrain appearance and answers the terrain queries of the game in world coordinates.
//
#ifndef SWG_SHARED_TERRAIN_APPEARANCE_TERRAINOBJECT_H
#define SWG_SHARED_TERRAIN_APPEARANCE_TERRAINOBJECT_H

#include "ChunkData.h"
#include "Object.h"
#include "TerrainAppearance.h"
#include "Vector.h"

#include <vector>
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class BoxExtent;
class Camera;
class IndexedTriangleList;
class ObjectNotification;
class ObjectTemplate;
class Rectangle2d;
namespace FastAlters { struct TerrainHeightReuse; }   // src/shared/fastAlters/FastAlters.h

class TerrainObject : public Object
{
public:
    typedef void (*TerrainChangedFunction)(const Rectangle2d &extent2d);

    static void install();
    static TerrainObject *getInstance();
    static const TerrainObject *getConstInstance();
    static void setUseCache(bool useCache);
    static void addTerrainChangedFunction(TerrainChangedFunction terrainChangedFunction);
    static void terrainChanged(const Rectangle2d &extent2d);
    static void debugDump();                                // the DebugFlags "SharedTerrain/debugReport" routine -> appearance debugDump (slot 92)
    static float getMaximumValidHeightInMeters();

    // Improvement (new code, no counterpart in the original): a function the destructor calls first, while the object is still whole --
    // before it leaves the world and before ~Object deletes its properties and then its appearance.  [ClientImprovements] safeTeardown installs one (the client
    // terrain stops its chunk worker there: ClientProceduralTerrainAppearance::configureSafeTeardown).  Null by default and with the key off: the original's destructor.
    typedef void (*DestroyingFunction)(TerrainObject &terrainObject);
    static void setDestroyingFunction(DestroyingFunction destroyingFunction);
    static DestroyingFunction getDestroyingFunction();

    // Improvement ([ClientImprovements] fastObjectWork; new code, no counterpart in the original): getHeight with the normal for
    // a caller that keeps a record of the chunk's last answer (a creature's ground, CreatureController::getGroundInfo).  The same steps as getHeight -- the single entry
    // cache first, the world position into the object's frame, the normal rotated back, the cache written -- with the appearance's query (slot 45) handed to the
    // reuser the client terrain registers (ClientProceduralTerrainAppearance: it answers what ProceduralTerrainAppearance::getHeight answers and asks the chunk only
    // when the chunk geometry or the position differ from the record's).  No reuser: getHeight itself.  The answers, the cache and the order of the cache's writes are
    // getHeight's; only the chunk's triangle search is left out.
    typedef bool (*HeightReuser)(const TerrainAppearance &appearance, const Vector &position_o, float &height, Vector &normal, FastAlters::TerrainHeightReuse &reuse);
    static void setHeightReuser(HeightReuser reuser);
    static HeightReuser getHeightReuser();
    bool getHeightReusing(const Vector &position_w, float &height, Vector &normal, FastAlters::TerrainHeightReuse &reuse) const;

public:
    TerrainObject();
    explicit TerrainObject(const ObjectNotification &notification);
    virtual ~TerrainObject();

    bool placeObject(Object &object, bool alignToTerrain = false, bool forceChunkCreation = false) const;

    bool getLogicalHeight(const Vector &position_w, float swimHeight, float &logicalHeight, float &realHeight) const;
    bool getLogicalHeight(const Vector &position_w, float swimHeight, float &logicalHeight, float &realHeight, Vector &normal) const;
    bool getHeight(const Vector &position_w, float &height) const;
    bool getHeight(const Vector &position_w, float &height, Vector &normal) const;
    bool getHeightForceChunkCreation(const Vector &position_w, float &height) const;
    const ObjectTemplate *getSurfaceProperties(const Vector &position_w) const;
    int getTerrainType(const Vector &position_w) const;
    bool getWaterHeight(const Vector &position_w, float &height) const;
    bool isBelowWater(const Vector &position_w) const;
    bool getWater(const Rectangle2d &rectangle) const;
    bool getSlope(const Rectangle2d &rectangle) const;
    bool getWater(int chunkX, int chunkZ) const;
    bool getSlope(int chunkX, int chunkZ) const;

    float getChunkWidthInMeters() const;
    float getMapWidthInMeters() const;
    int getNumberOfChunks() const;
    bool hasHighLevelOfDetailTerrain(const Vector &position_w) const;
    int calculateChunkX(const Vector &position_w) const;
    int calculateChunkZ(const Vector &position_w) const;
    float getChunkHeight(int chunkX, int chunkZ) const;
    const BoxExtent *getChunkExtent(const Vector &position_w) const;
    const BoxExtent *getChunkExtentForceChunkCreation(const Vector &position_w) const;

    bool collide(const Vector &start_w, const Vector &end_w, void *collisionInfo) const;    // slot 3, default CollideParameters
    bool collideForceChunkCreation(const Vector &start_w, const Vector &end_w, void *collisionInfo);
    bool collideObjects(const Vector &start_w, const Vector &end_w, void *collisionInfo) const;
    bool approximateCollideObjects(const Vector &start_w, const Vector &end_w, void *collisionInfo) const;

    void preRender(const Camera *camera) const;
    void postRender() const;

    void addReferenceObject(const Object *object);
    int getNumberOfReferenceObjects() const;
    void removeReferenceObject(const Object *object);
    void removeAllReferenceObjects();
    bool isReferenceObject(const Object *object) const;

    bool getPauseEnvironment() const;
    void setPauseEnvironment(bool pauseEnvironment);
    float getEnvironmentCycleTime() const;
    swg::terrain::PackedRgb getClearColor() const;
    swg::terrain::PackedRgb getFogColor() const;
    float getFogDensity() const;
    void getTime(int &hour, int &minute) const;
    float getTime() const;
    void setTime(float time, bool force = false);
    bool isDay() const;

    void addClearCollidableFloraObject(const Object *object, const Vector &position_w, float radius);
    void removeClearCollidableFloraObject(const Object *object);
    void addClearNonCollidableFloraObject(const Object *object, const TerrainAppearance::ClearFloraEntryList &clearFloraEntryList);
    void removeClearNonCollidableFloraObject(const Object *object);

    // the level of detail thresholds of the terrain instance (1.0 / ignored without an instance)
    static float getHighLevelOfDetailThreshold();
    static void setHighLevelOfDetailThreshold(float highLevelOfDetailThreshold);
    static float getLevelOfDetailThreshold();
    static void setLevelOfDetailThreshold(float levelOfDetailThreshold);

    void drawExtents(const Vector &position_w) const;
    void getPolygonSoup(const Rectangle2d &extent2d_w, IndexedTriangleList &indexedTriangleList) const;
    void invalidateRegion(const Rectangle2d &extent2d);
    void purgeChunks();

    bool isWithinTerrainBoundaries(const Vector &position_w) const;                         // |x|, |z| <= map width / 2 and |y| <= the world height limit
    bool isPassable(const Vector &position_w) const;                                        // slot 55, the position is passed through unchanged
    bool isPassableForceChunkCreation(const Vector &position_w) const;

    // the invalid cache key (FLT_MAX) and the cache fields, public for the tests
    struct CacheState
    {
        float heightX, heightZ, height;
        float normalX, normalZ, normalHeight;
        Vector normal;
        float waterX, waterZ, waterHeight;
    };
    CacheState getCacheState() const;

private:
    TerrainObject(const TerrainObject &);
    TerrainObject &operator=(const TerrainObject &);

    const TerrainAppearance *getCastedAppearance() const { return static_cast<const TerrainAppearance *>(getAppearance()); }
    TerrainAppearance *getCastedAppearance() { return static_cast<TerrainAppearance *>(getAppearance()); }
    void initializeCaches();

    // single entry caches (mutable: the queries are const members)
    mutable float m_cachedPositionX;           // +0xa0
    mutable float m_cachedPositionZ;           // +0xa4
    mutable float m_cachedPositionHeight;      // +0xa8
    mutable float m_cachedPositionNormalX;     // +0xac
    mutable float m_cachedPositionNormalZ;     // +0xb0
    mutable float m_cachedPositionNormalHeight;   // +0xb4
    mutable Vector m_cachedPositionNormalNormal;  // +0xb8
    mutable float m_cachedPositionWaterX;      // +0xc4
    mutable float m_cachedPositionWaterZ;      // +0xc8
    mutable float m_cachedPositionWaterHeight; // +0xcc
};

SWG_ORIGINAL_LAYOUT(sizeof(TerrainObject) == 0xd0, "TerrainObject is 0xd0 bytes (Object + the three query caches)");

#endif
