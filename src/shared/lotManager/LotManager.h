// LotManager.h -- the world's lot grid: where structures stand (structure footprints) and where no structure may be built (no-build spheres).
//
//
// Terrain: canPlace asks the terrain object for water, chunk coordinates and chunk extents (TerrainObject, which forward
// to virtual slots 0xcc / 0xf4 / 0xf8 / 0x100 / 0x104 of the terrain appearance).  Those live in the terrain package, so they come in through TerrainQueries
// a LotManager without one answers canPlace with false: the original does the same when TerrainObject::getInstance is NULL.
#ifndef SWG_SHARED_LOTMANAGER_LOTMANAGER_H
#define SWG_SHARED_LOTMANAGER_LOTMANAGER_H

#include "LotType.h"
#include "Rectangle2d.h"
#include "Sphere.h"
#include "SphereTree.h"
#include "Vector.h"

#include <map>

class BoxExtent;
class Object;
class StructureFootprint;

class LotManager
{
public:
    // the terrain object's side of canPlace (see the header comment)
    class TerrainQueries
    {
    public:
        virtual ~TerrainQueries() {}
        virtual int calculateChunkX(const Vector &position_w) const = 0;
        virtual int calculateChunkZ(const Vector &position_w) const = 0;
        virtual bool getWater(int chunkX, int chunkZ) const = 0;           // terrain appearance slot 0xcc
        // terrain appearance slot 0x100, or slot 0x104 when chunk creation is forced; NULL when there is no chunk
        virtual const BoxExtent *getChunkExtent(const Vector &position_w, bool forceChunkCreation) const = 0;
    };
    static void setTerrainQueries(const TerrainQueries *terrainQueries);
    static const TerrainQueries *getTerrainQueries();
    // logs "UNIMPLEMENTED: <what>" (once per text) where a caller meets an unbound TerrainQueries seam
    static void reportTerrainQueriesUnbound(const char *what);

    LotManager(float mapWidthInMeters, float chunkWidthInMeters);
    ~LotManager();

    void addNoBuildEntry(const Object &object, float noBuildRadius);
    void removeNoBuildEntry(const Object &object);
    int getNumberOfNoBuildEntries() const;

    void addStructureFootprintEntry(const Object &object, const StructureFootprint &structureFootprint, int x, int z, RotationType rotation);
    void removeStructureFootprintEntry(const Object &object);
    int getNumberOfStructureFootprintEntries() const;

    bool canPlace(const StructureFootprint *structureFootprint, int x, int z, RotationType rotation, float &height_w, bool forceChunkCreation = true) const;
    bool canPlace(const Rectangle2d &rectangle2d) const;

    int getWidth() const { return m_width; }
    LotType getLotType(int x, int z) const;

private:
    class NoBuildEntry
    {
    public:
        NoBuildEntry(const Vector &position_w, float radius);
        ~NoBuildEntry();

        Sphere getSphere() const;
        SpatialSubdivisionHandle *getSpatialSubdivisionHandle() { return m_spatialSubdivisionHandle; }
        void setSpatialSubdivisionHandle(SpatialSubdivisionHandle *handle) { m_spatialSubdivisionHandle = handle; }

    private:
        NoBuildEntry(const NoBuildEntry &);
        NoBuildEntry &operator=(const NoBuildEntry &);

        Vector m_position_w;
        float m_radius;
        SpatialSubdivisionHandle *m_spatialSubdivisionHandle;
    };

    class NoBuildEntrySphereExtentAccessor : public BaseSphereTreeAccessor<const NoBuildEntry *, NoBuildEntrySphereExtentAccessor>
    {
    public:
        static Sphere getExtent(const NoBuildEntry *noBuildEntry) { return noBuildEntry ? noBuildEntry->getSphere() : Sphere::zero; }
        static const char *getDebugName(const NoBuildEntry *) { return 0; }
    };

    struct StructureFootprintEntry
    {
        const StructureFootprint *m_structureFootprint;
        int m_x;
        int m_z;
        RotationType m_rotation;
    };

    typedef std::map<const Object *, NoBuildEntry *> NoBuildEntryMap;
    typedef std::map<const Object *, StructureFootprintEntry> StructureFootprintEntryMap;
    typedef SphereTree<const NoBuildEntry *, NoBuildEntrySphereExtentAccessor> NoBuildSphereTree;
    typedef NoBuildSphereTree::NodeType NoBuildNode;

    bool canPlace(BoxExtent &boxExtent, int x, int z, const StructureFootprint *structureFootprint, int structureX, int structureZ, bool forceChunkCreation) const;
    static bool nodeIsWithin(const NoBuildNode &node, const Vector &position);

    LotManager();
    LotManager(const LotManager &);
    LotManager &operator=(const LotManager &);

    float m_mapWidthInMeters;
    float m_chunkWidthInMeters;
    int m_width;
    int m_width_2;
    NoBuildEntryMap *m_noBuildEntryMap;
    StructureFootprintEntryMap *m_structureFootprintEntryMap;
    NoBuildSphereTree m_sphereTree;

    // entries added twice for one object stay in the sphere tree in the original (the map keeps the first one); they are released with the manager
    std::vector<NoBuildEntry *> m_orphanedEntries;
};

#endif
