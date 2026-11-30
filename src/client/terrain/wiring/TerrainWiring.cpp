// see TerrainWiring.h
// C4099: two unrelated types named CollisionInfo exist (struct in ClientWorld.h, class in ShaderPrimitive.h / ClientRadialFloraManager.h): the forward declarations of other packages differ in
// the class key only; not this package's to rename
#pragma warning(disable : 4099)
#include "TerrainWiring.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "CelestialObject.h"
#include "CellProperty.h"
#include "ClientTerrainCollaborators.h"
#include "ClientWorld.h"
#include "ConfigClientTerrain.h"
#include "ConfigFile.h"
#include "FileName.h"
#include "GameCamera.h"
#include "Graphics.h"
#include "GraphicsOptionTags.h"
#include "GroundEnvironment.h"
#include "EnvironmentExternals.h"
#include "GroundEnvironmentExternals.h"
#include "InteriorEnvironmentBlockManager.h"
#include "Log.h"
#include "Object.h"
#include "PortalProperty.h"
#include "PortalPropertyTemplate.h"
#include "ProceduralTerrainAppearance.h"
#include "ProceduralTerrainAppearanceTemplate.h"
#include "RenderWorld.h"
#include "ShadowVolume.h"
#include "SpaceTerrainAppearanceTemplate.h"
#include "SkyHooks.h"
#include "Tag.h"
#include "TerrainObject.h"
#include "TerrainSorterPrimitive.h"

#include <cmath>

typedef ClientProceduralTerrainAppearance CPTA;

namespace
{
    bool s_installed = false;
    const Camera *s_camera = nullptr;                   // ClientWorld::ms_useCamera

    // ---- the seams of GroundEnvironment ----------------------------------------------------------------------------------------
    void addObjectNotifications(Object &object) { RenderWorld::addObjectNotifications(object); }
    void addPreSceneObject(Object &object) { RenderWorld::addPreSceneObject(object); }
    void removePreSceneObject(Object &object) { RenderWorld::removePreSceneObject(object); }
    void ignoreLight(Object &) {}                                                                  // see TerrainWiring::install
    void setEnvironmentActive(bool active) { RenderWorld::setClearDepthAndStencilBeforeResolve(active); }
    void setSkyEnvironmentTexture(const Texture *texture) { CellProperty::getWorldCellProperty()->setEnvironmentTexture(texture); }
    bool supportsTerrainClouds()
    {
        return CPTA::isDot3Enabled(GraphicsOptionTags::get(TAG_STR("DOT3")), Graphics::getShaderCapability(), CPTA::getSystemMemoryMegabytes());
    }
    const void *getDefaultInteriorEnvironmentBlock()
    {
        return InteriorEnvironmentBlockManager::isInstalled() ? InteriorEnvironmentBlockManager::getDefaultEnvironmentBlock() : nullptr;
    }
    // GroundEnvironment::alter: the reference object outside the world cell, inside a building: the (building short name, cell name) block
    bool findInteriorEnvironmentBlock(const Object *referenceObject, const void *&block)
    {
        if (!referenceObject || referenceObject->isInWorldCell() || !InteriorEnvironmentBlockManager::isInstalled())
            return false;
        const CellProperty *const cell = referenceObject->getParentCell();
        if (!cell || !cell->getPortalProperty())                                                    // cell +0x20
            return false;
        const char *const shortName = cell->getPortalProperty()->getPortalPropertyTemplate().getShortName().getString();
        block = InteriorEnvironmentBlockManager::getEnvironmentBlock(shortName, cell->getCellName());
        return true;
    }
    void setFlareColor(const VectorArgb &color) { GameCamera::setScreenColor(color); }
    void setFlareEnabled(bool enabled) { GameCamera::setScreenColorDisabled(enabled); }             // the same store
    void setShadowColor(const VectorArgb &color) { ShadowVolume::setShadowColor(color); }
    void setSunDirection(const Vector &direction_w, bool viewer) { ShadowVolume::setDirectionToLight(direction_w, viewer); }
    void setTerrainSunDirection(const Vector &direction_w) { CPTA::setLastCameraPosition(direction_w); }
    void applyFog(bool enabled, const VectorArgb &color, float density)
    {
        CellProperty *const cell = CellProperty::getWorldCellProperty();
        cell->setFogEnabled(enabled);
        cell->setFogColor(PackedArgb(color));
        cell->setFogDensity(density);
    }

    // ---- SetupClientGame's flora / celestial hooks ----------------------------------------------------------------------------
    void floraCreated(Object &object)
    {
        RenderWorld::addObjectNotifications(object);
        object.addNotification(ClientWorld::getTangibleFloraNotification());
    }
    void celestialCreated(Object &object) { object.addNotification(ClientWorld::getIntangibleNotification()); }

    // ---- the world cell render hooks --------------------------------------------------------------------------------------------
    void preVisibilityTraversal()
    {
        if (TerrainObject *const terrain = TerrainObject::getInstance())
            terrain->preRender(s_camera);
    }
    void postRender()
    {
        if (TerrainObject *const terrain = TerrainObject::getInstance())
            terrain->postRender();
    }
    void preDraw() { (void)TerrainSorterPrimitive::flush(); }
    void exitCell() { TerrainSorterPrimitive::clear(); }

    bool hooksApply()
    {
        TerrainObject *const terrain = TerrainObject::getInstance();
        return terrain && terrain->isInWorld() && dynamic_cast<CPTA *>(terrain->getAppearance()) != nullptr;
    }

    inline double fmodDouble(double a, double b) { return std::fmod(a, b); }
}

void TerrainWiring::install()
{
    GroundEnvironmentExternals::Hooks &h = GroundEnvironmentExternals::hooks();
    SkyHooks::install();                                                                            // the star / sky / cloud / celestial / planet appearances, wind, planet day
    h.renderWorldAddObject = &addPreSceneObject;
    h.renderWorldRemoveObject = &removePreSceneObject;
    h.renderWorldAddLight = &ignoreLight;                                                           // the environment's EnvironmentLight objects have no region of influence: the
    h.renderWorldRemoveLight = &ignoreLight;                                                        // render pipeline Light twins are added by ClientTerrainCollaborators
    h.renderWorldSetEnvironmentActive = &setEnvironmentActive;
    h.setSkyEnvironmentTexture = &setSkyEnvironmentTexture;
    h.supportsTerrainClouds = &supportsTerrainClouds;
    h.getDefaultInteriorEnvironmentBlock = &getDefaultInteriorEnvironmentBlock;
    h.findInteriorEnvironmentBlock = &findInteriorEnvironmentBlock;
    h.setFlareColor = &setFlareColor;
    h.setFlareEnabled = &setFlareEnabled;
    h.setShadowColor = &setShadowColor;
    h.setSunDirection = &setSunDirection;
    h.setTerrainSunDirection = &setTerrainSunDirection;
    h.applyFog = &applyFog;
    EnvironmentExternals::Hooks &environment = EnvironmentExternals::hooks();
    environment.addObjectNotifications = &addObjectNotifications;
    environment.removeObjectNotifications = &removePreSceneObject;
    // createCubeTexture keeps its default (TextureList::fetch(cube map)); the SkyHooks set getShaderCapability, setPlanetDay, setWindSpeedScale

    ProceduralTerrainAppearance::setCreateFloraHookFunction(&floraCreated);
    CelestialObject::setNotificationFunction(&celestialCreated);
    CPTA::setDefaultCollaborators(&ClientTerrainCollaborators::getInstance());
    s_installed = true;
}

bool TerrainWiring::isInstalled() { return s_installed; }

// terrain object, appearance, time of day
TerrainObject *TerrainWiring::createTerrainObject(const char *terrainFileName, float timeInSeconds, std::string *error)
{
    destroyTerrainObject();

    // the file must be a procedural terrain that loaded, or a space terrain (FORM STAT, ClientSpaceTerrainAppearanceTemplate) -- the original Fatals inside
    //   the template load
    {
        const AppearanceTemplate *const fetched = AppearanceTemplateList::fetch(terrainFileName);
        const ProceduralTerrainAppearanceTemplate *const appearanceTemplate = dynamic_cast<const ProceduralTerrainAppearanceTemplate *>(fetched);
        const bool loaded = (appearanceTemplate && appearanceTemplate->isTerrainLoaded()) || dynamic_cast<const SpaceTerrainAppearanceTemplate *>(fetched) != nullptr;
        if (fetched)
            AppearanceTemplateList::release(fetched);
        if (!loaded)
        {
            if (error)
                *error = std::string("'") + terrainFileName + "' is neither a procedural nor a space terrain appearance template";
            return nullptr;
        }
    }

    TerrainObject *const terrain = new TerrainObject(ClientWorld::getIntangibleNotification());
    terrain->setDebugName("terrain");
    TerrainObject::setUseCache(false);
    RenderWorld::addObjectNotifications(*terrain);
    Appearance *const appearance = AppearanceTemplateList::createAppearance(terrainFileName);
    terrain->setAppearance(appearance);
    terrain->addToWorld();                                                                          // vtable +8

    //-- the time of day
    float time;
    if (!ConfigClientTerrain::getUseNormalizedTime())
    {
        const float cycleTime = terrain->getEnvironmentCycleTime();                                 // slot 73
        time = static_cast<float>(fmodDouble(static_cast<double>(timeInSeconds), static_cast<double>(cycleTime)));
        time = time / terrain->getEnvironmentCycleTime();
    }
    else
        time = static_cast<float>(fmodDouble(static_cast<double>(ConfigClientTerrain::getEnvironmentNormalizedStartTime()), 1.0));
    terrain->setTime(time, true);
    return terrain;
}

void TerrainWiring::destroyTerrainObject()
{
    TerrainObject *const terrain = TerrainObject::getInstance();
    if (!terrain)
        return;
    if (terrain->isInWorld())
        terrain->removeFromWorld();
    delete terrain;
}

void TerrainWiring::forceTimeOfDay(float fractionOfCycle)
{
    if (TerrainObject *const terrain = TerrainObject::getInstance())
        terrain->setTime(fractionOfCycle, true);
}

void TerrainWiring::addRenderHooks(const Camera *camera)
{
    s_camera = camera;
    if (!hooksApply())
        return;
    const CellProperty *const cell = CellProperty::getWorldCellProperty();
    cell->addPreVisibilityTraversalRenderHookFunction(&preVisibilityTraversal);
    cell->addPreDrawRenderHookFunction(&preDraw);
    cell->addExitRenderHookFunction(&exitCell);
    cell->addExitRenderHookFunction(&postRender);
}

void TerrainWiring::removeRenderHooks()
{
    s_camera = nullptr;
    if (!hooksApply())
        return;
    const CellProperty *const cell = CellProperty::getWorldCellProperty();
    cell->removePreVisibilityTraversalRenderHookFunction(&preVisibilityTraversal);
    cell->removePreDrawRenderHookFunction(&preDraw);
    cell->removeExitRenderHookFunction(&exitCell);
    cell->removeExitRenderHookFunction(&postRender);
}
