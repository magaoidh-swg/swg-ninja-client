// ClientGlobalWaterManager2 (Static / Dynamic / Local ShaderPrimitive)
// ClientGlobalWaterManager2.h
//
#ifndef SWG_CLIENT_WATER_CLIENTGLOBALWATERMANAGER2_H
#define SWG_CLIENT_WATER_CLIENTGLOBALWATERMANAGER2_H

#include "WaterManager.h"
#include "Rectangle2d.h"

class Appearance;

class ClientGlobalWaterManager2 : public WaterManager
{
public:
    class LocalShaderPrimitive;
    class StaticShaderPrimitive;
    class DynamicShaderPrimitive;

    static void install();      // ExitChain::add of remove
    static void remove();

    ClientGlobalWaterManager2(const Appearance &appearance, float mapWidthInMeters, const char *shaderTemplateName, float shaderSize, float height,
                              const Rectangle2d *clipRegion);
    virtual ~ClientGlobalWaterManager2();
    virtual void alter(float elapsedTime);
    virtual void draw() const;

private:
    const Appearance      &m_appearance;
    LocalShaderPrimitive  *m_localShaderPrimitive;
};

#endif
