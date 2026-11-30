// GroundEnvironmentExternals.h -- the seams between GroundEnvironment (this library) and the rendering / terrain classes of other libraries.
//
#ifndef SWG_CLIENT_ENVIRONMENT_GROUNDENVIRONMENTEXTERNALS_H
#define SWG_CLIENT_ENVIRONMENT_GROUNDENVIRONMENTEXTERNALS_H

#include "Colors.h"
#include "Vector.h"

#include <cstdint>

class Appearance;
class Object;
class Texture;

namespace GroundEnvironmentExternals
{
    struct Hooks
    {
        // ---- RenderWorld (clientGraphics render pipeline) --------------------------------------------------------------------------------------
        void (*renderWorldAddObject)(Object &object);               // RenderWorld::addPreSceneObject (object list)
        void (*renderWorldRemoveObject)(Object &object);            // RenderWorld::removePreSceneObject
        void (*renderWorldAddLight)(Object &light);                 // RenderWorld::addPreSceneLight (light list)
        void (*renderWorldRemoveLight)(Object &light);              // RenderWorld::removePreSceneLight
        void (*renderWorldSetEnvironmentActive)(bool active);       // set false by the constructor and the destructor
        // the sky environment cube map of the scene (singleton, +0x40 with add/release reference)
        void (*setSkyEnvironmentTexture)(const Texture *texture);
        // Graphics::setGlobalTexture(tag, texture) (plugin slot 52): GroundEnvironment::updateWaterEnvironmentMap publishes the painted cube map as the global texture '_SKY'.
        // The default calls Graphics when an API is installed and logs UNIMPLEMENTED otherwise.
        void (*setGlobalTexture)(uint32_t tag, const Texture &texture);

        // ---- appearances of the sky objects (src/client/environment/sky, installed by SkyHooks::install) --------------------------------------
        Appearance *(*createStarAppearance)(const char *colorRampFileName, int numberOfStars, bool space);        // 0x168 bytes; the data half is StarField
        // a 0x5c byte appearance ("appearance/gradient_sky.msh" dome with the gradient texture) when the shader capability is above 0x100, else
        // a 0x60 byte one that uses the sky environment cube map
        Appearance *(*createGradientSkyAppearance)(const char *gradientSkyTextureName, const Texture *skyEnvironmentMap, int shaderCapability);
        Appearance *(*createCloudLayerAppearance)(const char *shaderTemplateName, float size, float speed);
        // GradientSkyAppearance::setTime(float) after the RTTI test; false when the appearance is not a gradient sky
        bool (*setGradientSkyTime)(Appearance *appearance, float normalizedTimeRatio);
        // Graphics::getShaderCapability
        int (*getShaderCapability)();
        // the DOT3 option tag is supported, shader capability > 0x100 and the system class above 0x176
        bool (*supportsTerrainClouds)();
        // TextureList::fetch(bool renderTarget, bool cubeMap, width, height, 1 mip, {TF_ARGB_8888}, 1) for the 32x32 sky and 1x1 clear colour cube maps
        Texture *(*createCubeTexture)(int size);

        // ---- interior environment blocks (clientObject InteriorEnvironmentBlockManager) -------------------------------------------------------------
        const void *(*getDefaultInteriorEnvironmentBlock)();
        // the cell of `referenceObject` when it is not in the world cell and has an owner building: block = InteriorEnvironmentBlockManager::get
        // false when the object is in the world cell / has no cell owner
        bool (*findInteriorEnvironmentBlock)(const Object *referenceObject, const void *&block);

        // ---- global render state setters ------------------------------------------------------------------------------------------------------
        void (*setFlareColor)(const VectorArgb &color);
        void (*setFlareEnabled)(bool enabled);
        void (*setShadowColor)(const VectorArgb &color);            // shadows on when alpha > 0
        void (*setSunDirection)(const Vector &direction_w, bool b);
        void (*setTerrainSunDirection)(const Vector &direction_w);
        void (*setPlanetDay)(bool day);
        void (*setWindSpeedScale)(float scale);
        void (*applyFog)(bool enabled, const VectorArgb &color, float density);   // Graphics fog, gated
    };

    Hooks &hooks();
    void resetHooks();
}

#endif
