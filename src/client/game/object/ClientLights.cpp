// ClientLights.cpp -- see ClientLights.h.
#include "ClientLights.h"

#include "Colors.h"
#include "Light.h"

namespace
{
    VectorArgb diffuseOf(const CellLightDescription &d) { return VectorArgb(d.diffuse[0], d.diffuse[1], d.diffuse[2], d.diffuse[3]); }
    VectorArgb specularOf(const CellLightDescription &d) { return VectorArgb(d.specular[0], d.specular[1], d.specular[2], d.specular[3]); }
}

Object *ClientLights::createCellLight(const CellLightDescription &description)
{
    Light *light = 0;
    switch (description.lightType)
    {
    case 0:
        light = new Light(Light::T_ambient, diffuseOf(description));                 // operator new(0x128), then the Light constructor (0, colour)
        break;

    case 1:
    case 3:
        light = new Light(description.lightType == 1 ? Light::T_parallel : Light::T_point, diffuseOf(description));
        if (description.hasTransform)
            light->setTransform_o2p(description.transform);                          // the 48 byte copy + positionAndRotationChanged(false, oldPosition)
        light->setSpecularColor(specularOf(description));                            // +0xd0, luminance +0xe0, scaled colour +0xe8, luminance +0xf8
        if (description.lightType == 3 && description.hasAttenuation)
            light->setAttenuation(description.attenuation[0], description.attenuation[1], description.attenuation[2]);   // +0x100 .. +0x108
        break;

    default:
        return 0;
    }

    // the callers (CellObject::endBaselines): +0x11d := 0 on the first light, +0x11c := 0 on the specular companion
    if (description.diffuseOnly)
        light->setAffectsShadersWithPrecalculatedVertexLighting(false);
    if (description.specularOnly)
        light->setAffectsShadersWithoutPrecalculatedVertexLighting(false);
    return light;
}

Object *ClientLights::createPlayerLight()
{
    Light *const light = new Light(Light::T_point, VectorArgb(1.0f, 0.255f, 0.232f, 0.102f));
    light->setAttenuation(0.0f, 0.1f, 0.0f);                                                       // +0x100 = 0, +0x104 = 0x3dcccccd, +0x108 = 0
    return light;
}

void ClientLights::destroyPlayerLight(Object *light, bool removeFromWorld)
{
    if (!light)
        return;
    if (removeFromWorld)
        light->removeFromWorld();   // vtable +0xc
    delete light;                   // vtable +0
}

void ClientLights::setPlayerLightParameters(Object *light, float range, float linearAttenuation)
{
    Light *const playerLight = static_cast<Light *>(light);
    playerLight->setRange(range);
    playerLight->setAttenuation(playerLight->getConstantAttenuation(), linearAttenuation, playerLight->getQuadraticAttenuation());   // +0x104
}
