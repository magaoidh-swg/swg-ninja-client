// ClientLocalWaterManager (LocalShaderPrimitive)
// ClientLocalWaterManager.h
//
#ifndef SWG_CLIENT_WATER_CLIENTLOCALWATERMANAGER_H
#define SWG_CLIENT_WATER_CLIENTLOCALWATERMANAGER_H

#include "WaterManager.h"
#include "Vector.h"
#include "Vector2d.h"

#include <vector>

class Appearance;

class ClientLocalWaterManager : public WaterManager
{
public:
    class LocalShaderPrimitive;

    explicit ClientLocalWaterManager(const Appearance &appearance);
    virtual ~ClientLocalWaterManager();
    virtual void alter(float elapsedTime);
    virtual void draw() const;

    // a quad (4 vertices, indices 0 1 2 0 2 3)
    void addWater(const char *debugName, const char *shaderTemplateName, float shaderSize, const std::vector<Vector> &vertices, const Vector2d &direction, float velocity);
    // a polygon at `height`
    void addWater(const char *debugName, const char *shaderTemplateName, float shaderSize, const std::vector<Vector2d> &pointList, float height, const Vector2d &direction, float velocity);

private:
    const Appearance                   &m_appearance;
    std::vector<LocalShaderPrimitive *> *m_localShaderPrimitiveList;
};

#endif
