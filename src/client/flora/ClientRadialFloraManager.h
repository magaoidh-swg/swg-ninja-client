// ClientRadialFloraManager + RadialNode + the clear-flora registry
// ClientRadialFloraManager.h
//
//
// Object layout (0x54 bytes): +4 debugName (std::string*), +8 enabled (const bool*), +0xc lastEnabled, +0x10 terrainAppearance&, +0x14 mapHalfWidthInMeters,
// +0x18 minimumDistance, +0x1c maximumDistance (const float*), +0x20 lastMaximumDistance, +0x24 floraTileSize, +0x28 floraTileBorderIgnoreDistance, +0x2c seed,
// +0x30 region list (vector<Rectangle2d>), +0x3c radial node list (vector of 16 byte RadialNodeReference), +0x48 oldOrigin (Vector).
// RadialNode: +4 manager, +8 hasFlora, +9 floraAllowed, +0xa alpha (byte), +0xc normal.  Its 9 virtual slots are
// 0 dtor, 1 enabledChanged, 2 getPosition, 3 setPosition, 4 shouldFloat, 5 shouldAlignToTerrain, 6 getTransform, 7 setTransform, 8 setHasFlora.
// RadialNodeReference: +0 node, +4 x, +8 z, +0xc flags (bit 0 floraAllowed, bit 1 hasFlora).
//   RadialNode::RadialNode ~RadialNode setManager setHasFlora setFloraAllowed setNormal
//   setAlpha ctor dtor isEnabled _constructRadialNodeReference _addRadialNode
//   initialize markRegionDirty markExtentDirty maximumDistanceChanged alter preRender
//   shouldClearFlora isWithinDirtyRegion _updateClearFloraEntryVector update clearRegionList
//   addClearFloraObject removeClearFloraObject
// ClearFloraEntry is a plain struct; the terrain is the shared
// TerrainAppearance (the vtable slots 45 getHeight, 50 getWaterHeight, 57 getMapWidthInMeters the binary calls on ClientProceduralTerrainAppearance).
// NOT reconstructed: install debug flags + the ClearFloraEntry MemoryBlockManager pool (plain new is used).
#ifndef SWG_CLIENT_FLORA_CLIENTRADIALFLORAMANAGER_H
#define SWG_CLIENT_FLORA_CLIENTRADIALFLORAMANAGER_H

#include "ProceduralTerrainAppearance.h"      // FloraManager
#include "Rectangle2d.h"
#include "TerrainAppearance.h"
#include "Transform.h"
#include "Vector.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

class BoxExtent;
class Camera;
class CollisionInfo;
class Object;

class ClientRadialFloraManager : public FloraManager
{
public:
    typedef std::vector<std::pair<Vector, float> > ClearFloraEntryList;

    class RadialNode
    {
    public:
        RadialNode();
        virtual ~RadialNode() = 0;
        virtual void enabledChanged();                             // slot 1 (empty)
        virtual const Vector getPosition() const = 0;              // slot 2
        virtual void setPosition(const Vector &position) = 0;      // slot 3
        virtual bool shouldFloat() const = 0;                      // slot 4
        virtual bool shouldAlignToTerrain() const = 0;             // slot 5
        virtual const Transform &getTransform() const = 0;         // slot 6
        virtual void setTransform(const Transform &transform) = 0; // slot 7
        virtual void setHasFlora(bool hasFlora);

        void setAlpha(float alpha);                                // alpha * 255 truncated through __ftol
        void setManager(ClientRadialFloraManager *manager) { m_manager = manager; }
        bool getHasFlora() const { return m_hasFlora; }
        bool getFloraAllowed() const { return m_floraAllowed; }
        const Vector &getNormal() const { return m_normal; }
        float getAlpha() const { return static_cast<float>(m_alpha) * 0.003921569f; }   // 255 as multiplication
        uint8_t getAlphaByte() const { return m_alpha; }

    protected:
        ClientRadialFloraManager *m_manager;                       // +4

    private:
        void setNormal(const Vector &normal) { m_normal = normal; }
        void setFloraAllowed(bool floraAllowed) { m_floraAllowed = floraAllowed; }
        RadialNode(const RadialNode &);
        RadialNode &operator=(const RadialNode &);

        bool    m_hasFlora;                                        // +8
        bool    m_floraAllowed;                                    // +9
        uint8_t m_alpha;                                           // +0xa
        Vector  m_normal;                                          // +0xc
        friend class ClientRadialFloraManager;
    };

    // ---- the clear flora registry (static, std::map keyed by the object) ----
    static void install();                                         // the registry part only
    static void remove();
    static void addClearFloraObject(const Object *object, const ClearFloraEntryList &clearFloraEntryList);
    static void removeClearFloraObject(const Object *object);
    // test hooks of the registry: number of registered objects
    static int  getNumberOfClearFloraObjects();

    ClientRadialFloraManager(const TerrainAppearance &terrainAppearance, const bool &enabled, float minimumDistance, const float &maximumDistance);
    virtual ~ClientRadialFloraManager() = 0;

    void setDebugName(const std::string &debugName) { *m_debugName = debugName; }
    void initialize(float floraTileSize, float floraTileBorderIgnoreDistance, uint32_t seed);
    void markExtentDirty(const BoxExtent *boxExtent);
    void markRegionDirty(const Rectangle2d &rectangle);
    bool isEnabled() const { return m_enabled; }

    virtual void alter(float time);
    virtual void preRender(const Camera *camera);                  // slot 2 (empty)
    virtual void draw() const = 0;                                 // slot 3
    virtual bool collide(const Vector &start_w, const Vector &end_w, CollisionInfo &result) const
    {
        (void)start_w;
        (void)end_w;
        (void)result;
        return false;
    }
    virtual bool approximateCollide(const Vector &start_w, const Vector &end_w, CollisionInfo &result) const
    {
        (void)start_w;
        (void)end_w;
        (void)result;
        return false;
    }

    // ---- accessors for tests and the derived managers ----
    size_t getNumberOfRadialNodes() const { return m_radialNodeList.size(); }
    RadialNode *getRadialNode(size_t index) const { return m_radialNodeList[index].nodePointer; }
    float getRadialNodeX(size_t index) const { return m_radialNodeList[index].position_x; }
    float getRadialNodeZ(size_t index) const { return m_radialNodeList[index].position_z; }
    unsigned getRadialNodeFlags(size_t index) const { return m_radialNodeList[index].flags; }
    size_t getNumberOfDirtyRegions() const { return m_regionList.size(); }
    const Rectangle2d &getDirtyRegion(size_t index) const { return m_regionList[index]; }
    const Vector &getOldOrigin() const { return m_oldOrigin; }
    float getMapHalfWidthInMeters() const { return m_mapHalfWidthInMeters; }
    float getMinimumDistance() const { return m_minimumDistance; }
    float getFloraTileSize() const { return m_floraTileSize; }
    float getFloraTileBorderIgnoreDistance() const { return m_floraTileBorderIgnoreDistance; }
    uint32_t getSeed() const { return m_seed; }
    const TerrainAppearance &getTerrainAppearance() const { return m_terrainAppearance; }

    // the distance fade of the derived managers' draw (inline arithmetic): 0 outside [minimum, maximum], an s-curve (3 - 2t) t t over the outer 0.375 of the
    // span at both ends (the inner end only when the minimum is not 0), 1 in between
    static float computeFadeAlpha(float minimum, float value, float maximum);

    // place / refresh the radial nodes for a new origin (called by the derived alter)
    void update(const Vector &origin) const;
    void clearRegionList() const { m_regionList.clear(); }
    bool isWithinDirtyRegion(float x, float z) const;

protected:
    static bool shouldClearFlora(float positionX, float positionZ, float mapHalfWidthInMeters);

    virtual RadialNode *createRadialNode(const Vector &position) const = 0;                                 // slot 6
    virtual bool createFlora(float positionX, float positionZ, RadialNode *radialNode, bool &floraAllowed) const = 0;   // slot 7
    virtual void maximumDistanceChanged();                                                                  // slot 8 (base body)

    struct RadialNodeReference
    {
        RadialNode *nodePointer;      // +0
        float       position_x;       // +4
        float       position_z;       // +8
        uint8_t     flags;            // +0xc  bit 0 floraAllowed, bit 1 hasFlora
    };

    void _constructRadialNodeReference(RadialNodeReference &reference, RadialNode *node);
    void _addRadialNode(RadialNode *newRadialNode);

    std::string                *m_debugName;                // +4
    const bool                 &m_enabled;                  // +8 (pointer in the binary)
    bool                        m_lastEnabled;              // +0xc
    const TerrainAppearance    &m_terrainAppearance;        // +0x10
    float                       m_mapHalfWidthInMeters;     // +0x14
    float                       m_minimumDistance;          // +0x18
    const float                &m_maximumDistance;          // +0x1c (pointer in the binary)
    float                       m_lastMaximumDistance;      // +0x20
    float                       m_floraTileSize;            // +0x24
    float                       m_floraTileBorderIgnoreDistance;   // +0x28
    uint32_t                    m_seed;                     // +0x2c
    mutable std::vector<Rectangle2d>         m_regionList;       // +0x30
    mutable std::vector<RadialNodeReference> m_radialNodeList;   // +0x3c
    mutable Vector              m_oldOrigin;                // +0x48

private:
    ClientRadialFloraManager(const ClientRadialFloraManager &);
    ClientRadialFloraManager &operator=(const ClientRadialFloraManager &);
};

#endif
