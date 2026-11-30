// see ClientTerrainCollaborators.h
// C4099: two unrelated types named CollisionInfo exist (struct in ClientWorld.h, class in ShaderPrimitive.h / ClientRadialFloraManager.h): the forward declarations of other packages differ in
// the class key only; not this package's to rename
#pragma warning(disable : 4099)
#include "ClientTerrainCollaborators.h"

#include "AppearanceTemplate.h"
#include "BoxExtent.h"
#include "CellProperty.h"
#include "ClientDynamicRadialFloraManager.h"
#include "ClientWorld.h"
#include "EnvironmentLight.h"
#include "Light.h"
#include "RenderWorld.h"
#include "ClientGlobalWaterManager2.h"
#include "ClientLocalWaterManager.h"
#include "ClientRadialFloraManager.h"
#include "ClientStaticRadialFloraManager.h"
#include "ClientTerrainClientChunk.h"
#include "ConfigClientTerrain.h"
#include "EnvironmentBlockManager.h"
#include "FileName.h"
#include "GraphicsOptionTags.h"
#include "GroundEnvironment.h"
#include "GroundEnvironmentExternals.h"
#include "ProceduralTerrainAppearance.h"
#include "ProceduralTerrainAppearanceTemplate.h"
#include "Rectangle2d.h"
#include "Tag.h"
#include "Terrain.h"
#include "TerrainShaderManager.h"
#include "TerrainWaterObjects.h"
#include "WaterManager.h"

#include <cstring>
#include <string>

namespace
{
    // the find functions the original stores in the flora managers (member functions of the appearance)
    bool findStaticNonCollidableFlora(const TerrainAppearance &appearance, float x, float z, ProceduralTerrainAppearance::StaticFloraData &data, bool &floraAllowed)
    {
        return static_cast<const ClientProceduralTerrainAppearance &>(appearance).findStaticNonCollidableFlora(x, z, data, floraAllowed);
    }

    bool convertDynamic(bool found, const ClientProceduralTerrainAppearance::DynamicFloraResult &result, ClientDynamicRadialFloraManager::DynamicFloraData &data)
    {
        if (!found)
            return false;
        data.colorR = result.color.r;
        data.colorG = result.color.g;
        data.colorB = result.color.b;
        data.familyChildData = result.familyChildData;
        return true;
    }

    bool findDynamicNearFlora(const TerrainAppearance &appearance, float x, float z, ClientDynamicRadialFloraManager::DynamicFloraData &data, bool &inside)
    {
        ClientProceduralTerrainAppearance::DynamicFloraResult result;
        return convertDynamic(static_cast<const ClientProceduralTerrainAppearance &>(appearance).findDynamicNearFlora(x, z, result, inside), result, data);
    }

    bool findDynamicFarFlora(const TerrainAppearance &appearance, float x, float z, ClientDynamicRadialFloraManager::DynamicFloraData &data, bool &inside)
    {
        ClientProceduralTerrainAppearance::DynamicFloraResult result;
        return convertDynamic(static_cast<const ClientProceduralTerrainAppearance &>(appearance).findDynamicFarFlora(x, z, result, inside), result, data);
    }

    inline swg::terrain::PackedRgb toTerrainRgb(const PackedRgb &color)
    {
        swg::terrain::PackedRgb result;
        result.r = color.r;
        result.g = color.g;
        result.b = color.b;
        return result;
    }

    const int kManagerStatic = 1;       // invalidateFloraRectangle mask bit 0: the static non collidable manager
    const int kManagerFar = 2;          // bit 1: the dynamic far manager
    const int kManagerNear = 4;         // bit 2: the dynamic near manager
}

// =====================================================================================================================================
// the state of the one live appearance
// =====================================================================================================================================

struct ClientTerrainCollaborators::State : public GroundEnvironmentTerrain, public EnvironmentFamilyLookup
{
    explicit State(ClientProceduralTerrainAppearance &newAppearance)
    : appearance(newAppearance), environment(nullptr), staticNonCollidable(nullptr), dynamicFar(nullptr), dynamicNear(nullptr), localWater(nullptr), waterObjects(0)
    {
        for (int i = 0; i < 4; ++i)
            lights[i] = nullptr;
    }
    virtual ~State() {}

    // GroundEnvironmentTerrain (what GroundEnvironment reads from the appearance)
    virtual const char *getTerrainTemplateName() const { return appearance.getTemplate()->getName(); }
    virtual const EnvironmentFamilyLookup *getEnvironmentGroup() const { return this; }
    virtual bool getEnvironmentFamilyId(const Vector &position_w, int &familyId) const { return appearance.findEnvironment(position_w, familyId); }

    // EnvironmentFamilyLookup (EnvironmentGroup)
    virtual bool hasFamily(const char *familyName) const { return findFamily(familyName) != nullptr; }
    virtual int getFamilyId(const char *familyName) const
    {
        const swg::terrain::EnvironmentFamily *const family = findFamily(familyName);
        return family ? family->id : -1;
    }
    const swg::terrain::EnvironmentFamily *findFamily(const char *familyName) const
    {
        const std::vector<swg::terrain::EnvironmentFamily> &families = appearance.getTemplate()->getTerrain().environments();
        for (size_t i = 0; i < families.size(); ++i)
            if (_stricmp(families[i].name.c_str(), familyName) == 0)
                return &families[i];
        return nullptr;
    }

    // The environment keeps its four lights as EnvironmentLight (the data half of the original Light class, see EnvironmentLight.h: it has no region of influence and takes no
    // part in the render pipeline).  The render pipeline lights are real Light objects (RenderWorld region of influence, ShaderPrimitiveSorter), so every frame the four
    // are brought to the state of their EnvironmentLight twin: the colours with their intensities and the transform (the original writes them into one object).
    void createLights()
    {
        static const Light::Type types[4] = { Light::T_ambient, Light::T_parallel, Light::T_parallel, Light::T_parallel };
        for (int i = 0; i < 4; ++i)
        {
            lights[i] = new Light(types[i], VectorArgb::solidBlack);
            lights[i]->setActive(true);                                  // Light::setRegionOfInfluenceEnabled does nothing for an inactive light
            ClientWorld::addLight(lights[i]);
            RenderWorld::addPreSceneLight(*lights[i]);                   // the pre scene objects are lit by them too
        }
    }
    void destroyLights()
    {
        for (int i = 0; i < 4; ++i)
        {
            if (!lights[i])
                continue;
            RenderWorld::removePreSceneLight(*lights[i]);
            ClientWorld::removeLight(lights[i]);
            delete lights[i];
            lights[i] = nullptr;
        }
    }
    void syncLights()
    {
        if (!environment)
            return;
        const EnvironmentLight *const source[4] = { environment->getAmbientLight(), environment->getMainLight(), environment->getFillLight(), environment->getBounceLight() };
        for (int i = 0; i < 4; ++i)
        {
            if (!lights[i] || !source[i])
                continue;
            lights[i]->setDiffuseColor(source[i]->getDiffuseColor());
            lights[i]->setDiffuseIntensity(source[i]->getDiffuseIntensity());
            lights[i]->setSpecularColor(source[i]->getSpecularColor());
            lights[i]->setSpecularIntensity(source[i]->getSpecularIntensity());
            lights[i]->setTransform_o2p(source[i]->getTransform_o2p());
        }
    }

    ClientProceduralTerrainAppearance                              &appearance;
    GroundEnvironment                 *environment;            // +0x1d0
    Light                             *lights[4];              // ambient, main, fill, bounce (the render pipeline twins of the environment's lights)
    ClientRadialFloraManager          *staticNonCollidable;    // +0x1c4
    ClientRadialFloraManager          *dynamicFar;             // +0x1c0
    ClientRadialFloraManager          *dynamicNear;            // +0x1bc
    std::vector<ClientRadialFloraManager *> floraList;         // +0x1b8
    std::vector<WaterManager *>        waterList;              // +0x1c8
    ClientLocalWaterManager           *localWater;             // +0x1cc
    int                                waterObjects;
};

// =====================================================================================================================================
// the collaborators
// =====================================================================================================================================

ClientTerrainCollaborators::ClientTerrainCollaborators() : m_state(nullptr) {}
ClientTerrainCollaborators::~ClientTerrainCollaborators() { delete m_state; }

ClientTerrainCollaborators &ClientTerrainCollaborators::getInstance()
{
    static ClientTerrainCollaborators s_instance;
    return s_instance;
}

// the manager part
void ClientTerrainCollaborators::appearanceCreated(ClientProceduralTerrainAppearance &appearance)
{
    delete m_state;
    m_state = new State(appearance);
    State &state = *m_state;
    const ProceduralTerrainAppearanceTemplate &appearanceTemplate = *appearance.getTemplate();
    const swg::terrain::Terrain &terrain = appearanceTemplate.getTerrain();

    //-- the radial flora managers (far, static non collidable, near: the order of the original's list)
    if (ConfigClientTerrain::getEnableFlora())
    {
        const ProceduralTerrainAppearanceTemplate::FloraTier &far = appearanceTemplate.getDynamicFarFloraTier();
        const ProceduralTerrainAppearanceTemplate::FloraTier &nonCollidable = appearanceTemplate.getStaticNonCollidableFloraTier();
        const ProceduralTerrainAppearanceTemplate::FloraTier &near = appearanceTemplate.getDynamicNearFloraTier();

        if (!terrain.radials().empty() && far.minimumDistance < far.maximumDistance)
        {
            ClientProceduralTerrainAppearance::setDynamicFarFloraDistance(far.maximumDistance);
            ClientDynamicRadialFloraManager *const manager = new ClientDynamicRadialFloraManager(appearance, ClientProceduralTerrainAppearance::getDynamicFarFloraEnabledReference(), far.minimumDistance,
                                                                                                ClientProceduralTerrainAppearance::getDynamicFarFloraDistanceReference(), &findDynamicFarFlora, false);
            manager->setDebugName("FloraDynamicFar");
            manager->initialize(far.tileSize, far.tileBorder, static_cast<uint32_t>(far.seed));
            state.dynamicFar = manager;
            state.floraList.push_back(manager);
        }
        if (!terrain.flora().empty() && nonCollidable.minimumDistance < nonCollidable.maximumDistance)
        {
            ClientStaticRadialFloraManager *const manager = new ClientStaticRadialFloraManager(appearance, ClientProceduralTerrainAppearance::getStaticNonCollidableFloraEnabledReference(),
                                                                                              nonCollidable.minimumDistance, ClientProceduralTerrainAppearance::getStaticNonCollidableFloraDistanceReference(),
                                                                                              &findStaticNonCollidableFlora);
            manager->setDebugName("FloraStaticNonCollidable");
            manager->initialize(nonCollidable.tileSize, nonCollidable.tileBorder, static_cast<uint32_t>(nonCollidable.seed));
            state.staticNonCollidable = manager;
            state.floraList.push_back(manager);
        }
        if (!terrain.radials().empty() && near.minimumDistance < near.maximumDistance)
        {
            ClientDynamicRadialFloraManager *const manager = new ClientDynamicRadialFloraManager(appearance, ClientProceduralTerrainAppearance::getDynamicNearFloraEnabledReference(), near.minimumDistance,
                                                                                                ClientProceduralTerrainAppearance::getDynamicNearFloraDistanceReference(), &findDynamicNearFlora, true);
            manager->setDebugName("FloraDynamicNear");
            manager->initialize(near.tileSize, near.tileBorder, static_cast<uint32_t>(near.seed));
            state.dynamicNear = manager;
            state.floraList.push_back(manager);
        }
    }

    //-- the water managers: the 'DX9 ' option tag (0x44583920) gates both
    if (GraphicsOptionTags::get(TAG_STR("DX9 ")))
    {
        if (appearanceTemplate.getUseGlobalWaterTable())
        {
            const FileName shader(FileName::P_shader, appearanceTemplate.getGlobalWaterTableShader(), nullptr);
            state.waterList.push_back(new ClientGlobalWaterManager2(appearance, appearanceTemplate.getMapWidthInMeters(), shader.getString(),
                                                                    appearanceTemplate.getGlobalWaterTableShaderSize(), appearanceTemplate.getGlobalWaterTableHeight(), nullptr));
        }
        state.localWater = new ClientLocalWaterManager(appearance);
        if (state.localWater)
            state.waterList.push_back(state.localWater);
    }
    if (state.localWater)
    {
        const TerrainWaterObjects::Result result = TerrainWaterObjects::create(appearance, appearanceTemplate, *state.localWater, state.waterList);
        state.waterObjects = result.polygons + result.rectangles + result.globalRectangles + result.riverQuads;
    }

    //-- the environment (time of day, sky, sun, moons, stars, clouds, lights, fog)
    state.environment = new GroundEnvironment(&state, appearanceTemplate.getEnvironmentCycleTime());
    state.createLights();
    state.syncLights();
}

// the manager part
void ClientTerrainCollaborators::appearanceDestroying(ClientProceduralTerrainAppearance &appearance)
{
    if (!m_state || &m_state->appearance != &appearance)
        return;
    State *const state = m_state;
    m_state = nullptr;
    // the order: the flora managers, the water managers, then the environment
    for (size_t i = 0; i < state->floraList.size(); ++i)
        delete state->floraList[i];
    state->floraList.clear();
    for (size_t i = 0; i < state->waterList.size(); ++i)
        delete state->waterList[i];
    state->waterList.clear();
    state->destroyLights();
    delete state->environment;
    state->environment = nullptr;
    delete state;
}

ClientTerrainBlend::Resolver *ClientTerrainCollaborators::createShaderManager(const ProceduralTerrainAppearanceTemplate &appearanceTemplate)
{
    return new TerrainShaderManager(appearanceTemplate.getTerrain());
}

void ClientTerrainCollaborators::destroyShaderManager(ClientTerrainBlend::Resolver *shaderManager) { delete static_cast<TerrainShaderManager *>(shaderManager); }

const Shader *ClientTerrainCollaborators::getEnvironmentDot3ShaderKey() const
{
    return m_state && m_state->environment ? m_state->environment->getTerrainCloudShader() : nullptr;
}

// ---- flora ----------------------------------------------------------------------------------------------------------------------

void ClientTerrainCollaborators::alterFlora(float time)
{
    if (!m_state)
        return;
    for (size_t i = 0; i < m_state->floraList.size(); ++i)
        m_state->floraList[i]->alter(time);
}

void ClientTerrainCollaborators::preRenderFlora(const Camera *camera)
{
    if (!m_state)
        return;
    for (size_t i = 0; i < m_state->floraList.size(); ++i)
        m_state->floraList[i]->preRender(camera);
}

void ClientTerrainCollaborators::renderFlora()
{
    if (!m_state)
        return;
    for (size_t i = 0; i < m_state->floraList.size(); ++i)
        m_state->floraList[i]->draw();
}

void ClientTerrainCollaborators::invalidateFloraRectangle(const float rectangle[4], unsigned managerMask)
{
    if (!m_state)
        return;
    const Rectangle2d region(rectangle[0], rectangle[1], rectangle[2], rectangle[3]);
    if ((managerMask & static_cast<unsigned>(kManagerStatic)) && m_state->staticNonCollidable)
        m_state->staticNonCollidable->markRegionDirty(region);
    if ((managerMask & static_cast<unsigned>(kManagerFar)) && m_state->dynamicFar)
        m_state->dynamicFar->markRegionDirty(region);
    if ((managerMask & static_cast<unsigned>(kManagerNear)) && m_state->dynamicNear)
        m_state->dynamicNear->markRegionDirty(region);
}

bool ClientTerrainCollaborators::collideStaticFlora(const Vector &start_o, const Vector &end_o, void *collisionInfo)
{
    if (!m_state || !m_state->staticNonCollidable)
        return false;
    return m_state->staticNonCollidable->collide(start_o, end_o, *static_cast<CollisionInfo *>(collisionInfo));
}

bool ClientTerrainCollaborators::approximateCollideStaticFlora(const Vector &start_o, const Vector &end_o, void *collisionInfo)
{
    if (!m_state || !m_state->staticNonCollidable)
        return false;
    return m_state->staticNonCollidable->approximateCollide(start_o, end_o, *static_cast<CollisionInfo *>(collisionInfo));
}

void ClientTerrainCollaborators::addClearNonCollidableFloraObject(const Object *object, const ClientProceduralTerrainAppearance::ClearFloraEntryList &entries)
{
    ClientRadialFloraManager::addClearFloraObject(object, entries);
}

void ClientTerrainCollaborators::removeClearNonCollidableFloraObject(const Object *object)
{
    ClientRadialFloraManager::removeClearFloraObject(object);
}

// ---- water ----------------------------------------------------------------------------------------------------------------------

void ClientTerrainCollaborators::alterWater(float time)
{
    if (!m_state)
        return;
    for (size_t i = 0; i < m_state->waterList.size(); ++i)
        m_state->waterList[i]->alter(time);
}

void ClientTerrainCollaborators::renderWater()
{
    if (!m_state)
        return;
    for (size_t i = 0; i < m_state->waterList.size(); ++i)
        m_state->waterList[i]->draw();
}

// ---- environment ----------------------------------------------------------------------------------------------------------------

bool ClientTerrainCollaborators::hasEnvironment() const { return m_state && m_state->environment; }
void ClientTerrainCollaborators::alterEnvironment(float time)
{
    if (!hasEnvironment())
        return;
    m_state->environment->alter(time);
    m_state->syncLights();
}

// the fog of the environment goes to the world cell (enabled flag, colour, density); the DebugFlags gate is on by default
void ClientTerrainCollaborators::renderEnvironment()
{
    if (!hasEnvironment())
        return;
    const GroundEnvironment &environment = *m_state->environment;
    GroundEnvironmentExternals::hooks().applyFog(environment.getFogEnabled(), environment.getFogColorValue(), environment.getFogDensity());
}

bool ClientTerrainCollaborators::getPauseEnvironment() const { return hasEnvironment() ? m_state->environment->getPaused() : false; }
void ClientTerrainCollaborators::setPauseEnvironment(bool pause) { if (hasEnvironment()) m_state->environment->setPaused(pause); }
swg::terrain::PackedRgb ClientTerrainCollaborators::getClearColor() const { return hasEnvironment() ? toTerrainRgb(m_state->environment->getClearColor()) : swg::terrain::PackedRgb(); }
swg::terrain::PackedRgb ClientTerrainCollaborators::getFogColor() const { return hasEnvironment() ? toTerrainRgb(m_state->environment->getFogColor()) : swg::terrain::PackedRgb(); }
float ClientTerrainCollaborators::getFogDensity() const { return hasEnvironment() ? m_state->environment->getFogDensity() : 0.0f; }
float ClientTerrainCollaborators::getTime() const
{
    return hasEnvironment() ? m_state->environment->getCurrentTime() / m_state->environment->getCycleTime() : 0.0f;
}
void ClientTerrainCollaborators::getTime(int &hour, int &minute) const
{
    hour = hasEnvironment() ? m_state->environment->getHour() : 0;
    minute = hasEnvironment() ? m_state->environment->getMinute() : 0;
}
void ClientTerrainCollaborators::setTime(float time, bool force) { if (hasEnvironment()) m_state->environment->setTime(time, force); }
bool ClientTerrainCollaborators::isDay() const { return hasEnvironment() ? m_state->environment->isDay() : true; }

// ---- diagnostics ----------------------------------------------------------------------------------------------------------------

GroundEnvironment *ClientTerrainCollaborators::getEnvironment() const { return m_state ? m_state->environment : nullptr; }
ClientRadialFloraManager *ClientTerrainCollaborators::getStaticNonCollidableFloraManager() const { return m_state ? m_state->staticNonCollidable : nullptr; }
ClientRadialFloraManager *ClientTerrainCollaborators::getDynamicFarFloraManager() const { return m_state ? m_state->dynamicFar : nullptr; }
ClientRadialFloraManager *ClientTerrainCollaborators::getDynamicNearFloraManager() const { return m_state ? m_state->dynamicNear : nullptr; }
int ClientTerrainCollaborators::getNumberOfFloraManagers() const { return m_state ? static_cast<int>(m_state->floraList.size()) : 0; }
int ClientTerrainCollaborators::getNumberOfWaterManagers() const { return m_state ? static_cast<int>(m_state->waterList.size()) : 0; }
int ClientTerrainCollaborators::getNumberOfWaterObjects() const { return m_state ? m_state->waterObjects : 0; }
