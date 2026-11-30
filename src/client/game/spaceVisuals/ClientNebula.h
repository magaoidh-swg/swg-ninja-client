// ClientNebula.h -- the client side of one sharedGame Nebula: the preloaded assets (lightning appearance, sounds, client effects) and the generated quads.
#ifndef SWG_CLIENT_GAME_SPACEVISUALS_CLIENTNEBULA_H
#define SWG_CLIENT_GAME_SPACEVISUALS_CLIENTNEBULA_H

#include "Colors.h"
#include "Vector.h"

#include <vector>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class AppearanceTemplate;
class ClientEffectTemplate;
class Light;
class NebulaVisualQuadShaderGroup;
class SoundTemplate;

class ClientNebula
{
public:
    // the quad colours darkened towards black by the main parallel light.  `vectorToNebulaCenter` must be (approximately) normalized, `distanceRatioFromNebulaCenter`
    // is the generation distance as a fraction of the generation radius; `colors` and `modifiedColors` hold four colours each.
    static void modifyColors(const Vector &vectorToNebulaCenter, float distanceRatioFromNebulaCenter, const VectorArgb *colors, VectorArgb *modifiedColors,
                             const std::vector<const Light *> &parallelLights);

    explicit ClientNebula(int nebulaId);
    ~ClientNebula();

    int getId() const { return m_nebulaId; }
    bool isPopulated() const { return m_isPopulated; }
    void populate();
    void clear();

    NebulaVisualQuadShaderGroup *getNebulaVisualQuadShaderGroup() const { return m_nebulaVisualQuadShaderGroup; }
    const AppearanceTemplate *getLightningAppearanceTemplate() const { return m_lightningAppearanceTemplate; }
    const SoundTemplate *getLightningSoundTemplate() const { return m_lightningSoundTemplate; }
    const ClientEffectTemplate *getClientHitLightningClientEffectTemplate() const { return m_clientHitLightningClientEffectTemplate; }
    const ClientEffectTemplate *getServerHitLightningClientEffectTemplate() const { return m_serverHitLightningClientEffectTemplate; }
    const ClientEffectTemplate *getEnvironmentalDamageClientEffectTemplate() const { return m_environmentalDamageClientEffectTemplate; }

    // the debug flag ClientGame/NebulaManagerClient printClientNebulaPopulate (registered by the first constructor)
    static void setPrintClientNebulaPopulate(bool value);

private:
    ClientNebula();
    ClientNebula(const ClientNebula &);
    ClientNebula &operator=(const ClientNebula &);

    void setPopulated(bool populated);

    NebulaVisualQuadShaderGroup *m_nebulaVisualQuadShaderGroup;              // +0
    int m_nebulaId;                                                          // +4
    bool m_isPopulated;                                                      // +8
    const AppearanceTemplate *m_lightningAppearanceTemplate;                 // +0xc
    const SoundTemplate *m_lightningSoundTemplate;                           // +0x10
    const ClientEffectTemplate *m_clientHitLightningClientEffectTemplate;    // +0x14
    const ClientEffectTemplate *m_serverHitLightningClientEffectTemplate;    // +0x18
    const ClientEffectTemplate *m_environmentalDamageClientEffectTemplate;   // +0x1c
};

SWG_ORIGINAL_LAYOUT(sizeof(ClientNebula) == 0x20, "ClientNebula is 0x20 bytes (operator new)");

#endif
