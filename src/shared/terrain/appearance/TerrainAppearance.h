// TerrainAppearance.h -- the abstract base of every terrain appearance (ground and space, client and server).
//
#ifndef SWG_SHARED_TERRAIN_APPEARANCE_TERRAINAPPEARANCE_H
#define SWG_SHARED_TERRAIN_APPEARANCE_TERRAINAPPEARANCE_H

#include "Appearance.h"
#include "ChunkData.h"
#include "Vector.h"

#include <utility>
#include <vector>
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class BoxExtent;
class Camera;
class IndexedTriangleList;
class Object;
class ObjectList;
class ObjectTemplate;
class Rectangle2d;

class TerrainAppearance : public Appearance
{
public:
    typedef std::vector<std::pair<Vector, float> > ClearFloraEntryList;

    explicit TerrainAppearance(const AppearanceTemplate *newAppearanceTemplate);
    virtual ~TerrainAppearance();

    //-- Appearance
    virtual bool collide(const Vector &start_o, const Vector &end_o, const void *collideParameters, void *collisionInfo) const;   // slot 3

    //-- TerrainAppearance (slots 45 .. 93, in vtable order)
    virtual bool getHeight(const Vector &position_o, float &height, Vector &normal) const;          // 45
    virtual bool getHeight(const Vector &position_o, float &height) const;                          // 46
    virtual bool getHeightForceChunkCreation(const Vector &position_o, float &height) const;        // 47
    virtual const ObjectTemplate *getSurfaceProperties(const Vector &position_o) const;             // 48
    virtual int getTerrainType(const Vector &position_o) const;                                     // 49
    virtual bool getWaterHeight(const Vector &position_o, float &height) const;                     // 50
    virtual bool getWater(int chunkX, int chunkZ) const;                                            // 51
    virtual bool getWater(const Rectangle2d &rectangle) const;                                      // 52
    virtual bool getSlope(int chunkX, int chunkZ) const;                                            // 53
    virtual bool getSlope(const Rectangle2d &rectangle) const;                                      // 54
    virtual bool isPassable(const Vector &position_w) const;                                        // 55
    virtual bool isPassableForceChunkCreation(const Vector &position_w) const;                      // 56
    virtual float getMapWidthInMeters() const;                                                      // 57
    virtual float getChunkWidthInMeters() const;                                                    // 58
    virtual int getNumberOfChunks() const;                                                          // 59
    virtual bool hasHighLevelOfDetailTerrain(const Vector &position_o) const;                       // 60
    virtual int calculateChunkX(float positionX_o) const;                                           // 61
    virtual int calculateChunkZ(float positionZ_o) const;                                           // 62
    virtual float getChunkHeight(int chunkX, int chunkZ) const;                                     // 63
    virtual const BoxExtent *getChunkExtent(const Vector &position_o) const;                        // 64
    virtual const BoxExtent *getChunkExtentForceChunkCreation(const Vector &position_o) const;      // 65
    virtual bool collideForceChunkCreation(const Vector &start_o, const Vector &end_o, void *collisionInfo);   // 66
    virtual void preRender(const Camera *camera) const;                                             // 67
    virtual void postRender() const;                                                                // 68
    virtual bool collideObjects(const Vector &start_o, const Vector &end_o, void *collisionInfo) const;        // 69
    virtual bool approximateCollideObjects(const Vector &start_o, const Vector &end_o, void *collisionInfo) const;   // 70
    virtual bool getPauseEnvironment() const;                                                       // 71
    virtual void setPauseEnvironment(bool pauseEnvironment);                                        // 72
    virtual float getEnvironmentCycleTime() const;                                                  // 73
    virtual swg::terrain::PackedRgb getClearColor() const;                                          // 74
    virtual swg::terrain::PackedRgb getFogColor() const;                                            // 75
    virtual float getFogDensity() const;                                                            // 76
    virtual float getTime() const;                                                                  // 77
    virtual void getTime(int &hour, int &minute) const;                                             // 78
    virtual void setTime(float time, bool force);                                                   // 79
    virtual bool isDay() const;                                                                     // 80
    virtual void addClearCollidableFloraObject(const Object *object, const Vector &position_o, float radius);   // 81
    virtual void removeClearCollidableFloraObject(const Object *object);                            // 82
    virtual void addClearNonCollidableFloraObject(const Object *object, const ClearFloraEntryList &clearFloraEntryList);   // 83
    virtual void removeClearNonCollidableFloraObject(const Object *object);                         // 84
    virtual float getHighLevelOfDetailThreshold() const;                                            // 85
    virtual void setHighLevelOfDetailThreshold(float highLevelOfDetailThreshold);                   // 86
    virtual float getLevelOfDetailThreshold() const;                                                // 87
    virtual void setLevelOfDetailThreshold(float levelOfDetailThreshold);                           // 88
    virtual void getPolygonSoup(const Rectangle2d &extent2d_o, IndexedTriangleList &indexedTriangleList) const;   // 89
    virtual void invalidateRegion(const Rectangle2d &extent2d);                                     // 90
    virtual void drawExtents(const Vector &position_o) const;                                       // 91
    virtual void debugDump() const;                                                                 // 92
    virtual void purgeChunks();                                                                     // 93

    //-- reference objects (the objects the level of detail is relative to)
    void addReferenceObject(const Object *object);
    int getNumberOfReferenceObjects() const;
    void removeReferenceObject(const Object *object);
    void removeAllReferenceObjects();
    bool isReferenceObject(const Object *object) const;

protected:
    const Object *getReferenceObject(int index) const;

private:
    TerrainAppearance();
    TerrainAppearance(const TerrainAppearance &);
    TerrainAppearance &operator=(const TerrainAppearance &);

    ObjectList *const m_referenceObjectList;                        // +0x54
};

SWG_ORIGINAL_LAYOUT(sizeof(TerrainAppearance) == 0x58, "TerrainAppearance is 0x58 bytes (Appearance + the reference object list)");

#endif
