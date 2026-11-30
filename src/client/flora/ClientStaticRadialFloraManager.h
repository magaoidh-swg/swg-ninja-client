// ClientStaticRadialFloraManager (StaticRadialNode, StaticFloraNode)
// ClientStaticRadialFloraManager.h
//
#ifndef SWG_CLIENT_FLORA_CLIENTSTATICRADIALFLORAMANAGER_H
#define SWG_CLIENT_FLORA_CLIENTSTATICRADIALFLORAMANAGER_H

#include "ClientRadialFloraManager.h"

#include <vector>

class ClientStaticRadialFloraManager : public ClientRadialFloraManager
{
public:
    // ClientProceduralTerrainAppearance::findStaticNonCollidableFlora (the member function the original stores)
    typedef bool (*FindFloraFunction)(const TerrainAppearance &terrainAppearance, float positionX, float positionZ, ProceduralTerrainAppearance::StaticFloraData &staticFloraData, bool &floraAllowed);

    static void install();
    static void remove();

    ClientStaticRadialFloraManager(const TerrainAppearance &terrainAppearance, const bool &enabled, float minimumDistance, const float &maximumDistance, FindFloraFunction findFloraFunction);
    virtual ~ClientStaticRadialFloraManager();

    virtual void alter(float elapsedTime);
    virtual void draw() const;
    virtual bool collide(const Vector &start_w, const Vector &end_w, CollisionInfo &result) const;
    virtual bool approximateCollide(const Vector &start_w, const Vector &end_w, CollisionInfo &result) const;

    class StaticFloraNode;
    class StaticRadialNode;
    int getNumberOfFloraNodes() const { return static_cast<int>(m_floraNodeList.size()); }

protected:
    virtual RadialNode *createRadialNode(const Vector &position) const;
    virtual bool createFlora(float positionX, float positionZ, RadialNode *radialNode, bool &floraAllowed) const;
    virtual void maximumDistanceChanged();

private:
    ClientStaticRadialFloraManager(const ClientStaticRadialFloraManager &);
    ClientStaticRadialFloraManager &operator=(const ClientStaticRadialFloraManager &);

    mutable std::vector<StaticFloraNode *> m_floraNodeList;     // +0x54
    FindFloraFunction                      m_findFloraFunction; // +0x60
};

#endif
