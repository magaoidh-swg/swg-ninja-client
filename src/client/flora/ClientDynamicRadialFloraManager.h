// ClientDynamicRadialFloraManager (DynamicRadialNode, FloraRenderBucket, FloraRenderBucket::LocalShaderPrimitive)
// ClientDynamicRadialFloraManager.h
//
#ifndef SWG_CLIENT_FLORA_CLIENTDYNAMICRADIALFLORAMANAGER_H
#define SWG_CLIENT_FLORA_CLIENTDYNAMICRADIALFLORAMANAGER_H

#include "ClientRadialFloraManager.h"
#include "Colors.h"

#include <vector>

namespace swg { namespace terrain { struct RadialChild; } }

class ClientDynamicRadialFloraManager : public ClientRadialFloraManager
{
public:
    // ClientProceduralTerrainAppearance::DynamicFloraData: the colour of the cell and the radial group child of its flora info
    struct DynamicFloraData
    {
        DynamicFloraData() : colorR(0), colorG(0), colorB(0), familyChildData(nullptr) {}
        uint8_t                          colorR, colorG, colorB;
        const swg::terrain::RadialChild *familyChildData;
    };
    // ClientProceduralTerrainAppearance::findDynamicNearFlora / findDynamicFarFlora
    typedef bool (*FindFloraFunction)(const TerrainAppearance &terrainAppearance, float positionX, float positionZ, DynamicFloraData &dynamicFloraData, bool &floraAllowed);

    static void install();      // the shared quad index buffer and the DynamicRadialNode block manager
    static void remove();

    ClientDynamicRadialFloraManager(const TerrainAppearance &terrainAppearance, const bool &enabled, float minimumDistance, const float &maximumDistance,
                                    FindFloraFunction findFloraFunction, bool applyColor);
    virtual ~ClientDynamicRadialFloraManager();

    virtual void alter(float elapsedTime);
    virtual void draw() const;

    class DynamicRadialNode;
    class FloraRenderBucket;

    // diagnostics (replay report, tests)
    int getNumberOfFloraBuckets() const { return static_cast<int>(m_floraBucketList.size()); }
    int getNumberOfQueuedNodes() const;                       // radial nodes in the render buckets after the last draw
    int getNumberOfPrimitives() const;                        // quad primitives created by the last draw
    double getFloraSwayAngle() const { return m_floraSwayAngle; }

protected:
    virtual RadialNode *createRadialNode(const Vector &position) const;
    virtual bool createFlora(float positionX, float positionZ, RadialNode *radialNode, bool &floraAllowed) const;
    virtual void maximumDistanceChanged();

private:
    struct FloraBucket
    {
        explicit FloraBucket(float newRingDistance) : ringDistance(newRingDistance) {}
        float                           ringDistance;                // +0 (raw, not squared)
        std::vector<FloraRenderBucket *> belowWater;                 // +4
        std::vector<FloraRenderBucket *> aboveWater;                 // +0x10
    };

    ClientDynamicRadialFloraManager(const ClientDynamicRadialFloraManager &);
    ClientDynamicRadialFloraManager &operator=(const ClientDynamicRadialFloraManager &);

    void internalInitialize();
    void freeBuckets();
    void clearBuckets() const;
    void drawBuckets() const;
    void addToBucket(const Vector &position, float depth, const DynamicRadialNode *node) const;

    friend class FloraRenderBucket;

    double                      m_floraSwayAngle;       // +0x58
    mutable std::vector<FloraBucket> m_floraBucketList; // +0x60
    FindFloraFunction           m_findFloraFunction;    // +0x6c
    bool                        m_applyColor;           // +0x70
};

#endif
