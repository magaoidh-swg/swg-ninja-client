// WorldRemaindersBindings.cpp -- see WorldRemaindersBindings.h.
#include "WorldRemaindersBindings.h"

#include "ClearNonCollidableFloraNotification.h"
#include "ClientDataFileExternals.h"
#include "ClientDataFileParts.h"
#include "GlowAppearance.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTerrainModificationNotification.h"
#include "CreatureBuildingExternals.h"
#include "Log.h"
#include "ProceduralTerrainAppearance.h"
#include "Rectangle2d.h"
#include "TerrainModificationHelper.h"
#include "TerrainModificationLayer.h"
#include "TreeFile.h"
#include "Vector2d.h"
#include "WeatherManager.h"
#include "WindControllers.h"

#include <cstdint>
#include <vector>

namespace
{
    const TreeFile *s_files = nullptr;
    bool s_installed = false;

    // ---- banners, flags, the flora clearing ---------------------------------------------------------------------------------------------------------------
    void windVelocity(Vector &velocity_w) { velocity_w = WeatherManager::getScaledWindVelocity_w(); }

    Controller *createFlagController(Object &flagObject, float windSpeedScale, float maxAnimationSpeed)
    {
        return new FlagController(&flagObject, windSpeedScale, maxAnimationSpeed);                                      // 0x14 bytes in the original
    }

    Controller *createBannerController(Object &bannerObject, float windSpeedScale, float liftRadiansPerUnitSpeed, float maxAnimationSpeed)
    {
        return new BannerController(&bannerObject, windSpeedScale, liftRadiansPerUnitSpeed, maxAnimationSpeed);         // 0x18 bytes in the original
    }

    const ObjectNotification *getClearNonCollidableFloraNotification() { return &ClearNonCollidableFloraNotification::getInstance(); }

    // GlowData::createAppearance -> a new GlowAppearance (0x6c bytes in the original) from the GlowData members at +0x58, +0x5c, &+0x30, +0x40, +0x44, +0x48;
    // unbound, the glows of the client data files -- ship engines and boosters, lights -- are not created
    Appearance *createGlowAppearance(const GlowData &glow)
    {
        return new GlowAppearance(glow.m_shaderTemplateFront, glow.m_shaderTemplateBack, glow.m_color, glow.m_scaleMin, glow.m_scaleMaxFront, glow.m_scaleMaxBack);
    }

    // ---- the terrain modification layers ----------------------------------------------------------------------------------------------------------------
    ProceduralTerrainAppearance *terrainOf(void *terrainAppearance) { return static_cast<ProceduralTerrainAppearance *>(terrainAppearance); }

    // the opaque layer pointer the notification hands over is the TerrainLayerBase of the object's LayerProperty
    TerrainModificationLayer *layerOf(const void *layer)
    {
        return layer ? dynamic_cast<TerrainModificationLayer *>(const_cast<TerrainLayerBase *>(static_cast<const TerrainLayerBase *>(layer))) : nullptr;
    }

    // TerrainModificationHelper::importLayer(name): Iff::open(name, true) -- a file that does not exist gives NULL
    TerrainLayerBase *findTerrainLayer(const char *fileName)
    {
        std::vector<uint8_t> bytes;
        if (!s_files || !fileName || !s_files->open(fileName, bytes))
            return nullptr;
        std::string error;
        TerrainModificationLayer *const layer = TerrainModificationLayer::import(bytes, &error);
        if (!layer)
            Log::write("WorldRemaindersBindings: the terrain layer '%s' could not be loaded: %s", fileName, error.c_str());
        return layer;
    }

    void addLayer(void *terrain, void *layer)
    {
        if (terrain && layer)
            terrainOf(terrain)->addLayer(static_cast<TerrainLayerBase *>(layer));
    }

    void removeLayer(void *terrain, void *layer)
    {
        if (terrain && layer)
            terrainOf(terrain)->removeLayer(static_cast<TerrainLayerBase *>(layer));
    }

    float generateHeightExpensive(void *terrain, const Vector2d &position)
    {
        return terrain ? terrainOf(terrain)->generateHeight_expensive(position) : 0.0f;
    }

    void prepareGenerator(void *terrain)
    {
        if (terrain)
            terrainOf(terrain)->prepareGenerator();
    }

    void invalidateRegion(void *terrain, const Rectangle2d &extent)
    {
        if (terrain)
            terrainOf(terrain)->invalidateRegion(extent);
    }

    void layerCalculateExtent(void *layer)
    {
        if (TerrainModificationLayer *const modification = layerOf(layer))
            modification->getLayer().calculateExtent();
    }

    bool layerGetExtent(const void *layer, Rectangle2d &extent)                                                         // +0x52 flag, +0x54 .. +0x60 rectangle
    {
        const TerrainModificationLayer *const modification = layerOf(layer);
        if (!modification || !modification->getLayer().useExtent)
            return false;
        const swg::terrain::Rect2 &r = modification->getLayer().extent;
        extent.set(r.x0, r.z0, r.x1, r.z1);
        return true;
    }

    void layerSetPosition(void *layer, const Vector2d &position)
    {
        if (TerrainModificationLayer *const modification = layerOf(layer))
        {
            swg::terrain::Vec2 center;
            center.x = position.x;
            center.z = position.y;
            swg::terrain::TerrainModificationHelper::setPosition(modification->getLayer(), center);
        }
    }

    void layerSetRotation(void *layer, float rotation)
    {
        if (TerrainModificationLayer *const modification = layerOf(layer))
            swg::terrain::TerrainModificationHelper::setRotation(modification->getLayer(), rotation);
    }

    void layerSetHeight(void *layer, float height)
    {
        if (TerrainModificationLayer *const modification = layerOf(layer))
            swg::terrain::TerrainModificationHelper::setHeight(modification->getLayer(), height);
    }

    const ObjectNotification *getTerrainModificationNotification() { return &ClientObjectTerrainModificationNotification::getInstance(); }
}

void WorldRemaindersBindings::setFiles(const TreeFile *files) { s_files = files; }

void WorldRemaindersBindings::install()
{
    ClientWind::setVelocityFunction(&windVelocity);

    ClientDataFileExternals::Hooks &data = ClientDataFileExternals::hooks();
    data.createFlagController = &createFlagController;
    data.createBannerController = &createBannerController;
    data.getClearNonCollidableFloraNotification = &getClearNonCollidableFloraNotification;
    data.createGlowAppearance = &createGlowAppearance;

    CreatureBuildingExternals::hooks().findTerrainLayer = &findTerrainLayer;
    ClientObjectExternals::hooks().getTerrainModificationNotification = &getTerrainModificationNotification;

    ClientObjectTerrainModificationNotification::TerrainHooks &terrain = ClientObjectTerrainModificationNotification::terrainHooks();
    terrain.addLayer = &addLayer;
    terrain.removeLayer = &removeLayer;
    terrain.generateHeightExpensive = &generateHeightExpensive;
    terrain.prepareGenerator = &prepareGenerator;
    terrain.invalidateRegion = &invalidateRegion;
    terrain.layerCalculateExtent = &layerCalculateExtent;
    terrain.layerGetExtent = &layerGetExtent;
    terrain.layerSetPosition = &layerSetPosition;
    terrain.layerSetRotation = &layerSetRotation;
    terrain.layerSetHeight = &layerSetHeight;
    s_installed = true;
}

bool WorldRemaindersBindings::isInstalled()
{
    return s_installed && ClientDataFileExternals::hooks().createFlagController == &createFlagController &&
           ClientDataFileExternals::hooks().createBannerController == &createBannerController &&
           ClientDataFileExternals::hooks().getClearNonCollidableFloraNotification == &getClearNonCollidableFloraNotification &&
           CreatureBuildingExternals::hooks().findTerrainLayer == &findTerrainLayer &&
           ClientObjectTerrainModificationNotification::terrainHooks().addLayer == &addLayer;
}
