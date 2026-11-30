// NebulaManagerClient.cpp -- the client side of the space nebulas.  Points to keep in mind when reading the code:
//
//   * generateShaderPrimitives has no ClientSpaceTerrainAppearance test (the far shells are always built), the frustum test has no clip rectangle and nothing prints metrics;
//   * the nebula / quad visibility tests sum the plane distance in different orders (z y x for the nebula, y z x for the quads) and the squared distances z y x;
//   * handleServerHit builds the lightning from ONE end point (the -2r end, endpoint1 stays zero); the sound volume is ((1 - d / r^2) * ambientVolume) * density.
// Every floating point expression keeps the operand order of the original client; every operation rounds to a float (the retail x87 precision control is 24 bits), which plain float
// arithmetic does.
#include "NebulaManagerClient.h"

#include "Appearance.h"
#include "AppearanceTemplateList.h"
#include "Audio.h"
#include "AudioTypes.h"
#include "Camera.h"
#include "CachedNetworkId.h"
#include "CellProperty.h"
#include "Clock.h"
#include "ClientEffect.h"
#include "ClientEffectTemplate.h"
#include "ClientNebula.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientWorld.h"
#include "CreatureObject.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "ForceFeedbackEffectTemplate.h"
#include "ForceFeedbackEffectTemplateList.h"
#include "Game.h"
#include "GameCamera.h"
#include "GameNetwork.h"
#include "Graphics.h"
#include "InstallTimer.h"
#include "LightningAppearance.h"
#include "Nebula.h"
#include "NebulaManager.h"
#include "NebulaShellShaderPrimitive.h"
#include "NebulaVisualQuad.h"
#include "NebulaVisualQuadShaderGroup.h"
#include "Object.h"
#include "Random.h"
#include "RenderWorld.h"
#include "ShaderPrimitiveSorter.h"
#include "ShaderTemplateList.h"
#include "ShipObject.h"
#include "SoundTemplate.h"
#include "ClientObjectServices.h"
#include "SpaceVisualsExternals.h"
#include "SpaceVisualsX87.h"
#include "Volume.h"
#include "Watcher.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>
#include <vector>

namespace NebulaManagerClientNamespace
{
    typedef Watcher<Object> ObjectWatcher;
    typedef std::pair<NebulaLightningData, ObjectWatcher> LightningObjectPair;

    const float cs_oneOverTwoToThe31 = 4.656613e-10f;

    // configuration (the initial values are the data of the image: are initialised .data, are .bss) -
    float s_orientedPercent = 0.0f;
    int s_numShells = 10;
    bool s_regenerate = false;
    int s_randomSeedOffset = 0;
    VectorArgb s_colorVariance(1.0f, 0.0f, 0.0f, 0.0f);   // static initialiser: the default VectorArgb
    float s_quadGenerationRadius = 0.9f;
    bool s_renderNear = true;
    bool s_renderFar = true;
    int s_maxQuadsPerBuffer = 1000;

    // ---- debug flags / counters -------------------------------------------------------------------------------------------------------------------------------------------
    bool s_showNebulaExtents = false;
    bool s_printMetrics = false;
    bool s_flagsInstalled = false;
    bool s_lightningEnabled = true;
    int s_numLightningsSpawnedThisFrame = 0;
    int s_playerEnteredNebulasCount = 0;
    const ForceFeedbackEffectTemplate *s_inNebulaForceFeedbackEffect = nullptr;
    int s_currentNumShaderPrimitivesNear = 0;
    int s_currentNumShaderPrimitivesFar = 0;
    int s_currentNumQuadsNear = 0;
    int s_currentNumQuadsFar = 0;

    // lightning data lives for 10 seconds after the lightning expires (0x2710)
    const uint32_t s_lightningLifetime = 10000;

    // ---- state ------------------------------------------------------------------------------------------------------------------------------------------------------------
    std::map<int, SoundId> s_nebulaSoundMap;
    std::map<int, ObjectWatcher> s_nebulaObjectMap;
    std::vector<LightningObjectPair> s_lightningObjectVector;
    std::map<CachedNetworkId, float> s_objectsRecentlyHitByLightning;
    ObjectWatcher s_worldRenderObject;                              // the near object
    ObjectWatcher s_worldEnvironmentRenderObject;                   // the far object
    std::map<int, ClientNebula *> s_clientNebulaMap;
    std::vector<NebulaShellShaderPrimitive *> s_nebulaShellShaderPrimitives;

    // ShaderGroupList: the groups of the current frame keyed by shader; the groups are owned
    class ShaderGroupList
    {
    public:
        typedef std::map<const Shader *, NebulaVisualQuadShaderGroup *> ShaderGroupMap;

        ShaderGroupList() {}
        ~ShaderGroupList()
        {
            for (ShaderGroupMap::iterator i = m_shaderGroupMap.begin(); i != m_shaderGroupMap.end(); ++i)
                delete i->second;
            m_shaderGroupMap.clear();
        }

        NebulaVisualQuadShaderGroup *findOrCreateShaderGroup(const Shader &shader)
        {
            ShaderGroupMap::iterator found = m_shaderGroupMap.find(&shader);
            if (found != m_shaderGroupMap.end())
                return found->second;
            NebulaVisualQuadShaderGroup *const group = new NebulaVisualQuadShaderGroup(shader, 0, false);
            m_shaderGroupMap.insert(std::make_pair(&shader, group));
            return group;
        }
        void addShaderGroupData(const NebulaVisualQuadShaderGroup &rhs)
        {
            findOrCreateShaderGroup(rhs.getShader())->addDataFromShaderGroup(rhs);
        }
        void addQuad(const Shader &shader, const NebulaVisualQuad *quad)
        {
            findOrCreateShaderGroup(shader)->addQuad(quad);
        }
        ShaderGroupMap &getShaderGroupMap() { return m_shaderGroupMap; }

    private:
        ShaderGroupList(const ShaderGroupList &);
        ShaderGroupList &operator=(const ShaderGroupList &);
        ShaderGroupMap m_shaderGroupMap;
    };

    std::map<float, ShaderGroupList> s_shaderGroupListShellMap;

    // RTTI "NebulaManagerClientNamespace::MyAppearance", vtable, sizeof 0x5c: Appearance + the DPVS global object (+0x54) + the far flag (+0x58)
    class MyAppearance : public Appearance
    {
    public:
        explicit MyAppearance(bool appearanceIsFar) :
            Appearance(nullptr),
            m_dpvsObject(nullptr),
            m_far(appearanceIsFar)
        {
            m_dpvsObject = ClientObjectDpvs::createGlobalObject(this);              // RenderWorld::createGlobalObject
        }
        virtual ~MyAppearance()
        {
            ClientObjectDpvs::release(m_dpvsObject);
            m_dpvsObject = nullptr;
        }

        // the environment is rendered first in, so the primitives go in back to front
        virtual void render() const
        {
            const bool renderNear = !m_far && NebulaManagerClient::Config::getRenderNear();
            const bool renderFar = m_far && NebulaManagerClient::Config::getRenderFar();
            for (std::vector<NebulaShellShaderPrimitive *>::const_reverse_iterator i = s_nebulaShellShaderPrimitives.rbegin(); i != s_nebulaShellShaderPrimitives.rend(); ++i)
            {
                NebulaShellShaderPrimitive *const shaderPrimitive = *i;
                if (renderFar)
                {
                    if (shaderPrimitive->isOutsideFarPlane())
                        ShaderPrimitiveSorter::add(*shaderPrimitive);
                }
                else if (renderNear)
                {
                    if (!shaderPrimitive->isOutsideFarPlane())
                        ShaderPrimitiveSorter::add(*shaderPrimitive);
                }
            }
        }

        bool isFar() const { return m_far; }

    protected:
        virtual DPVS::Object *getDpvsObject() const { return m_dpvsObject; }

    private:
        MyAppearance();
        MyAppearance(const MyAppearance &);
        MyAppearance &operator=(const MyAppearance &);

        DPVS::Object *m_dpvsObject;   // +0x54
        bool m_far;                   // +0x58
    };

    const Camera *getGameCamera()
    {
        return dynamic_cast<const Camera *>(Game::getCamera());     // Game::getCamera
    }

    // the squared distance as the compiler summed it: (dz^2 + dy^2) + dx^2 of (a - b)
    inline float distanceSquaredZYX(const Vector &a, const Vector &b)
    {
        const float dx = a.x - b.x;
        const float dy = a.y - b.y;
        const float dz = a.z - b.z;
        return (dz * dz + dy * dy) + dx * dx;
    }

    // nebula level frustum test: the plane distance is summed ((nz * pz) + (ny * py)) + (nx * px), then the plane constant is added
    bool testSphereAgainstFrustumNebula(const Volume &frustum, const Sphere &sphere_c)
    {
        const Vector &p = sphere_c.getCenter();
        const float radius = sphere_c.getRadius();
        for (int i = 0; i < 6; ++i)
        {
            if (i == 1)   // the far plane is skipped
                continue;
            const Plane &plane = frustum.getPlane(i);
            const Vector &n = plane.getNormal();
            const float distance = ((n.z * p.z) + (n.y * p.y)) + (n.x * p.x) + plane.getD();
            if (distance > radius)
                return false;
        }
        return true;
    }

    // quad level frustum test: the plane distance is summed ((py * ny) + (pz * nz)) + (px * nx), then the plane constant is added
    bool testSphereAgainstFrustumQuad(const Volume &frustum, const Sphere &sphere_c)
    {
        const Vector &p = sphere_c.getCenter();
        const float radius = sphere_c.getRadius();
        for (int i = 0; i < 6; ++i)
        {
            if (i == 1)
                continue;
            const Plane &plane = frustum.getPlane(i);
            const Vector &n = plane.getNormal();
            const float distance = ((p.y * n.y) + (p.z * n.z)) + (p.x * n.x) + plane.getD();
            if (distance > radius)
                return false;
        }
        return true;
    }

    // r * 2^-31 stored to a float (the lightning end points, colours)
    inline float unitRandom(int32_t r)
    {
        return static_cast<float>(static_cast<double>(r) * static_cast<double>(cs_oneOverTwoToThe31));
    }

    // randomReal(low, high) as the callers of the original inline it: ((high - low) * r) * 2^-31 + low with the first product rounded to a float
    inline float randomRealInline(int32_t r, float low, float high)
    {
        const float range = high - low;
        const float product = SpaceVisualsX87::multiplyIntByFloat(r, range);
        return product * cs_oneOverTwoToThe31 + low;
    }

    void createEffect(const ClientEffectTemplate *effectTemplate, const Vector &position)
    {
        if (!effectTemplate)
            return;
        ClientEffect *const clientEffect = effectTemplate->createClientEffect(CellProperty::getWorldCellProperty(), position, Vector::unitY);
        clientEffect->execute();
        delete clientEffect;
    }
}

using namespace NebulaManagerClientNamespace;

VectorArgb NebulaManagerClient::ms_currentNebulaCameraHue(0.0f, 0.0f, 0.0f, 0.0f);   // the black with alpha 0 written by updateCameraHue

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void NebulaManagerClient::install()
{
    InstallTimer const installTimer("NebulaManagerClient::install");
    NebulaShellShaderPrimitive::install();
    NebulaVisualQuad::install();
    s_inNebulaForceFeedbackEffect = ForceFeedbackEffectTemplateList::fetch(std::string("forcefeedback/nebula_rumble.ffe"), false);
    ExitChain::add(&NebulaManagerClient::Diagnostics::remove, "NebulaManagerClient");
}

// releases the force feedback template and deletes the near, then the far object
void NebulaManagerClient::Diagnostics::remove()
{
    if (s_inNebulaForceFeedbackEffect)
        ForceFeedbackEffectTemplateList::release(s_inNebulaForceFeedbackEffect);

    if (Object *const nearObject = s_worldRenderObject.getPointer())
    {
        delete nearObject;
        s_worldRenderObject = static_cast<Object *>(nullptr);
    }
    if (Object *const farObject = s_worldEnvironmentRenderObject.getPointer())
    {
        delete farObject;
        s_worldEnvironmentRenderObject = static_cast<Object *>(nullptr);
    }
}

Vector NebulaManagerClient::findVectorFarPoint(const Vector &v, float radius)
{
    const float x = (v.x <= 0.0f) ? v.x - radius : radius + v.x;
    const float y = (v.y <= 0.0f) ? v.y - radius : radius + v.y;
    const float z = (v.z <= 0.0f) ? v.z - radius : radius + v.z;
    return Vector(x, y, z);
}

void NebulaManagerClient::render()
{
    const Camera *const camera = getGameCamera();
    if (camera && s_showNebulaExtents)
    {
        static std::vector<const Nebula *> nebulaVector;   // function local static (guard)
        nebulaVector.clear();
        NebulaManager::getNebulasInSphere(camera->getPosition_w(), camera->getFarPlane() + camera->getFarPlane(), nebulaVector);
        Graphics::setStaticShader(ShaderTemplateList::get3dVertexColorAZStaticShader(), 0);
        Graphics::setObjectToWorldTransformAndScale(Transform::identity, Vector::xyz111);
        for (std::vector<const Nebula *>::const_iterator i = nebulaVector.begin(); i != nebulaVector.end(); ++i)
        {
            const Nebula *const nebula = *i;
            if (nebula->getDensity() > 0.0f)
                Graphics::drawSphere2(nebula->getSphere().getCenter(), nebula->getSphere().getRadius(), 10, 24, 24, nebula->getColor());
        }
    }
}

void NebulaManagerClient::updateCameraHue()
{
    ms_currentNebulaCameraHue = VectorArgb::solidBlack;
    ms_currentNebulaCameraHue.a = 0.0f;
}

void NebulaManagerClient::loadScene(const std::string &sceneId)
{
    if (!s_flagsInstalled)
    {
        DebugFlags::registerFlag(s_showNebulaExtents, "ClientGame/NebulaManagerClient", "showNebulaExtents");
        DebugFlags::registerFlag(s_lightningEnabled, "ClientGame/NebulaManagerClient", "lightningEnabled");
        DebugFlags::registerFlag(s_printMetrics, "ClientGame/NebulaManagerClient", "printMetrics");
        s_flagsInstalled = true;
    }

    NebulaManager::setClearFunction(&NebulaManagerClient::clear);
    NebulaManager::loadScene(sceneId);
    if (sceneId.empty())
        return;

    const NebulaManager::NebulaVector &nebulaVector = NebulaManager::getNebulaVector();
    for (NebulaManager::NebulaVector::const_iterator i = nebulaVector.begin(); i != nebulaVector.end(); ++i)
    {
        const int nebulaId = (*i)->getId();
        ClientNebula *const clientNebula = new ClientNebula(nebulaId);
        if (!s_clientNebulaMap.insert(std::make_pair(nebulaId, clientNebula)).second)
            delete clientNebula;   // the original leaks the duplicate
    }

    const SpaceVisualsExternals::SpaceTerrain terrain = SpaceVisualsExternals::hooks().querySpaceTerrain();
    if (!terrain.hasTerrainObject)
    {
        Warning("NebulaManagerClient::loadScene() [%s] with no terrain object", sceneId.c_str());
        return;
    }
    if (!terrain.hasSpaceAppearance)
        return;

    if (s_worldEnvironmentRenderObject.getPointer() == nullptr)
    {
        Object *const object = new Object;
        object->setDebugName("NebulaManagerClient far appearance");
        object->setAppearance(new MyAppearance(true));
        SpaceVisualsExternals::hooks().addSpaceEnvironmentObject(object);
        s_worldEnvironmentRenderObject = object;
    }
    if (s_worldRenderObject.getPointer() == nullptr)
    {
        Object *const nearObject = new Object;
        nearObject->setDebugName("NebulaManagerClient near appearance");
        nearObject->setAppearance(new MyAppearance(false));
        RenderWorld::addObjectNotifications(*nearObject);
        nearObject->addToWorld();
        nearObject->scheduleForAlter();
        s_worldRenderObject = nearObject;
    }
}

void NebulaManagerClient::clear()
{
    s_shaderGroupListShellMap.clear();

    for (std::map<int, ClientNebula *>::iterator i = s_clientNebulaMap.begin(); i != s_clientNebulaMap.end(); ++i)
        delete i->second;
    s_clientNebulaMap.clear();

    for (std::vector<NebulaShellShaderPrimitive *>::iterator i = s_nebulaShellShaderPrimitives.begin(); i != s_nebulaShellShaderPrimitives.end(); ++i)
        delete *i;
    s_nebulaShellShaderPrimitives.clear();

    s_objectsRecentlyHitByLightning.clear();

    for (std::map<int, ObjectWatcher>::iterator i = s_nebulaObjectMap.begin(); i != s_nebulaObjectMap.end(); ++i)
        delete i->second.getPointer();
    s_nebulaObjectMap.clear();

    for (std::vector<LightningObjectPair>::iterator i = s_lightningObjectVector.begin(); i != s_lightningObjectVector.end(); ++i)
        delete i->second.getPointer();
    s_lightningObjectVector.clear();

    for (std::map<int, SoundId>::iterator i = s_nebulaSoundMap.begin(); i != s_nebulaSoundMap.end(); ++i)
        Audio::stopSound(i->second, 0.0f);
    s_nebulaSoundMap.clear();
}

const ClientNebula *NebulaManagerClient::getClientNebulaById(int id)
{
    std::map<int, ClientNebula *>::const_iterator found = s_clientNebulaMap.find(id);
    return found != s_clientNebulaMap.end() ? found->second : nullptr;
}

void NebulaManagerClient::handlePlayerEnter(int id)
{
    const Nebula *const nebula = NebulaManager::getNebulaById(id);
    if (!nebula || !(nebula->getDensity() > 0.0f))
        return;

    ++s_playerEnteredNebulasCount;

    const std::string &ambientSound = nebula->getAmbientSound();
    if (!ambientSound.empty())
    {
        std::map<int, SoundId>::iterator found = s_nebulaSoundMap.find(id);
        if (found != s_nebulaSoundMap.end() && Audio::isSoundValid(found->second))
            return;

        const SoundId soundId = Audio::playSound(ambientSound.c_str());
        s_nebulaSoundMap[id] = soundId;
        Audio::setSoundVolume(soundId, 0.0f);
    }
}

void NebulaManagerClient::handlePlayerExit(int id)
{
    const Nebula *const nebula = NebulaManager::getNebulaById(id);
    if (!nebula)
        return;

    --s_playerEnteredNebulasCount;
    std::map<int, SoundId>::iterator found = s_nebulaSoundMap.find(id);
    if (found != s_nebulaSoundMap.end())
    {
        const SoundId soundId = found->second;
        Audio::stopSound(soundId, 0.0f);
        s_nebulaSoundMap.erase(found);
    }
}

void NebulaManagerClient::update(float elapsedTime)
{
    CreatureObject *const player = Game::getPlayerCreature();
    if (!player)
        return;

    updateCameraHue();

    // the shells around the camera
    const Camera *const camera = getGameCamera();
    if (camera)
        updateClientNebulaData(camera->getTransform_o2w().getPosition_p(), SpaceVisualsExternals::hooks().getGlobalNebulaRange());

    const Vector pos_w = player->findPosition_w();

    // the ambient sounds follow how deep the player is inside the nebulas
    for (std::map<int, SoundId>::iterator it = s_nebulaSoundMap.begin(); it != s_nebulaSoundMap.end();)
    {
        const Nebula *const nebula = NebulaManager::getNebulaById(it->first);
        if (!nebula || !Audio::isSoundValid(it->second))
        {
            Audio::stopSound(it->second, 0.0f);
            s_nebulaSoundMap.erase(it++);
            continue;
        }

        const float density = nebula->getDensity();
        if (density > 0.0f)
        {
            const float radius = nebula->getSphere().getRadius();
            if (radius > 0.0f)
            {
                const float distanceSquared = distanceSquaredZYX(pos_w, nebula->getSphere().getCenter());
                float volume = ((1.0f - distanceSquared / (radius * radius)) * nebula->getAmbientSoundVolume()) * density;
                if (volume < 0.0f)
                    volume = 0.0f;
                else if (volume > 1.0f)
                    volume = 1.0f;
                Audio::setSoundVolume(it->second, volume);
            }
        }
        ++it;
    }

    // alter the nebula objects
    for (std::map<int, ObjectWatcher>::iterator it = s_nebulaObjectMap.begin(); it != s_nebulaObjectMap.end(); ++it)
        it->second.getPointer()->scheduleForAlter();

    handleEnqueuedLightningEvents();

    // the camera shake of a ship inside a nebula
    ShipObject *const playerShipObject = ShipObject::getPilotedShip(*player);
    if (playerShipObject)
    {
        GameCamera *const gameCamera = dynamic_cast<GameCamera *>(Game::getCamera());
        const ShipObject::IntVector &shipNebulaIntVector = playerShipObject->getNebulas();
        if (gameCamera && !gameCamera->isJitterActive())
        {
            float maxJitterAngle = 0.0f;
            for (ShipObject::IntVector::const_iterator it = shipNebulaIntVector.begin(); it != shipNebulaIntVector.end(); ++it)
            {
                const Nebula *const nebula = NebulaManager::getNebulaById(*it);
                if (!nebula)
                    continue;
                const float cameraJitterAngle = nebula->getCameraJitterAngle();
                if (!(cameraJitterAngle > 0.0f))
                    continue;
                const float nebulaRadius = nebula->getSphere().getRadius();
                if (!(nebulaRadius > 0.0f))
                    continue;
                const float density = nebula->getDensity();
                if (!(density > 0.0f))
                    continue;
                const float distanceSquared = distanceSquaredZYX(pos_w, nebula->getSphere().getCenter());
                const float desiredJitterAngle = ((1.0f - distanceSquared / (nebulaRadius * nebulaRadius)) * density) * cameraJitterAngle;
                if (maxJitterAngle < desiredJitterAngle)
                    maxJitterAngle = desiredJitterAngle;
            }

            if (maxJitterAngle > 0.0f)
            {
                // randomReal(0.1, 3.0) inlined: r * 1.3504178e-09 + 0.1
                const float duration = SpaceVisualsX87::multiplyIntByFloat(Random::random(), 1.3504178e-09f) + 0.1f;
                const Vector k = gameCamera->getTransform_o2w().getLocalFrameK_p();
                gameCamera->shake(k, duration, maxJitterAngle, 1.0f);
            }
        }
    }

    // the single player test lightning
    if (Game::getSinglePlayer())
        generateTestLightningEvents(elapsedTime);
}

void NebulaManagerClient::enqueueLightning(const NebulaLightningData &nebulaLightningData)
{
    if (!s_lightningEnabled)
        return;

    const Nebula *const nebula = NebulaManager::getNebulaById(nebulaLightningData.nebulaId);
    if (!nebula)
    {
        Warning("NebulaManagerClient::enqueueLightning invalid nebula [%d]", nebulaLightningData.nebulaId);
        return;
    }
    if (nebula->getLightningAppearance().empty())
    {
        Warning("NebulaManagerClient::enqueueLightning nebula [%d] has no lighting appearance", nebulaLightningData.nebulaId);
        return;
    }

    s_lightningObjectVector.push_back(LightningObjectPair(nebulaLightningData, ObjectWatcher()));
    ++s_numLightningsSpawnedThisFrame;
}

const NebulaLightningData *NebulaManagerClient::findNebulaLightningData(uint16_t lightningId)
{
    for (std::vector<LightningObjectPair>::const_iterator i = s_lightningObjectVector.begin(); i != s_lightningObjectVector.end(); ++i)
        if (i->first.lightningId == lightningId)
            return &i->first;
    return nullptr;
}

void NebulaManagerClient::handleEnqueuedLightningEvents()
{
    s_numLightningsSpawnedThisFrame = 0;

    const Camera *const camera = getGameCamera();
    const Vector cameraPos_w = camera ? camera->getTransform_o2w().getPosition_p() : Vector::zero;

    uint32_t syncStamp;
    if (Game::getSinglePlayer())
        syncStamp = static_cast<uint32_t>(static_cast<int32_t>(SpaceVisualsExternals::hooks().getElapsedTime() * 1000.0f));   // times 1000.0, truncated
    else
        syncStamp = GameNetwork::getServerSyncStampLong();

    for (std::vector<LightningObjectPair>::iterator it = s_lightningObjectVector.begin(); it != s_lightningObjectVector.end();)
    {
        NebulaLightningData &nebulaLightningData = it->first;
        ObjectWatcher &objectWatcher = it->second;

        const Nebula *const nebula = NebulaManager::getNebulaById(nebulaLightningData.nebulaId);
        if (!nebula || nebula->getLightningAppearance().empty())
        {
            it = s_lightningObjectVector.erase(it);
            continue;
        }

        // lightning that starts in the future waits
        if (nebulaLightningData.syncStampStart > syncStamp)
        {
            ++it;
            continue;
        }

        // finished lightning: remove the object, keep the data a while longer so server notifications about it can still be matched
        if (nebulaLightningData.syncStampEnd < syncStamp)
        {
            Object *const lightning = objectWatcher.getPointer();
            if (lightning)
            {
                SpaceVisualsExternals::hooks().detachSoundsFromObject(lightning, 1.0f);
                delete lightning;
            }
            if (syncStamp - nebulaLightningData.syncStampEnd > s_lightningLifetime)
                it = s_lightningObjectVector.erase(it);
            else
                ++it;
            continue;
        }

        LightningAppearance *lightningAppearance = nullptr;
        if (objectWatcher.getPointer() == nullptr)
        {
            lightningAppearance = LightningAppearance::asLightningAppearance(AppearanceTemplateList::createAppearance(nebula->getLightningAppearance().c_str()));
            if (lightningAppearance == nullptr)
            {
                Warning("NebulaManagerClient unable to create lightning appearance [%s]", nebula->getLightningAppearance().c_str());
                // the original dereferences the empty watcher right after this warning; the bolt is simply skipped here
                ++it;
                continue;
            }

            Object *const lightningObject = new Object;
            objectWatcher = lightningObject;
            lightningObject->setAppearance(lightningAppearance);
            RenderWorld::addObjectNotifications(*lightningObject);
            lightningObject->addToWorld();

            // the bolt scale: Vector::approximateMagnitude of the end point delta (sorted |dx|, |dy|, |dz|), divided by 15, clamped to [1, 1024]
            float dz = std::fabs(nebulaLightningData.endpoint0.z - nebulaLightningData.endpoint1.z);
            float dy = std::fabs(nebulaLightningData.endpoint0.y - nebulaLightningData.endpoint1.y);
            float dx = std::fabs(nebulaLightningData.endpoint0.x - nebulaLightningData.endpoint1.x);
            float smallest = dz;   // the compare / swap network of the instantiated Vector::approximateMagnitude
            float middle = dy;
            float largest = dx;
            if (middle < smallest)
            {
                const float t = smallest;
                smallest = middle;
                middle = t;
            }
            if (largest < smallest)
            {
                const float t = smallest;
                smallest = largest;
                largest = t;
            }
            if (largest < middle)
            {
                const float t = middle;
                middle = largest;
                largest = t;
            }
            float boltScale = (largest + (middle * 0.34375f + smallest * 0.25f)) * 0.06666667f;
            if (boltScale < 1.0f)
                boltScale = 1.0f;
            else if (boltScale > 1024.0f)
                boltScale = 1024.0f;
            lightningAppearance->setUniformScale(boltScale);

            // colour modifier: lerp(lightningColor, lightningColorRamp, random)
            const float colorT = unitRandom(Random::random());
            const VectorArgb &color = nebula->getLightningColor();
            const VectorArgb &ramp = nebula->getLightningColorRamp();
            lightningAppearance->setColorModifier(VectorArgb((ramp.a - color.a) * colorT + color.a, (ramp.r - color.r) * colorT + color.r, (ramp.g - color.g) * colorT + color.g,
                                                            (ramp.b - color.b) * colorT + color.b));

            const int numBolts = Random::random() % (LightningAppearance::getMaxBoltCount() - 1) + 2;
            for (int i = 0; i < numBolts; ++i)
                lightningAppearance->setBolt(i, Vector(nebulaLightningData.endpoint0.x, nebulaLightningData.endpoint0.y, nebulaLightningData.endpoint0.z),
                                             Vector(nebulaLightningData.endpoint1.x, nebulaLightningData.endpoint1.y, nebulaLightningData.endpoint1.z));

            // the object sits at the middle of the bolt
            lightningObject->move_o(Vector((nebulaLightningData.endpoint1.x + nebulaLightningData.endpoint0.x) * 0.5f, (nebulaLightningData.endpoint1.y + nebulaLightningData.endpoint0.y) * 0.5f,
                                           (nebulaLightningData.endpoint1.z + nebulaLightningData.endpoint0.z) * 0.5f));

            const Vector endpoint0(nebulaLightningData.endpoint0.x, nebulaLightningData.endpoint0.y, nebulaLightningData.endpoint0.z);
            const Vector endpoint1(nebulaLightningData.endpoint1.x, nebulaLightningData.endpoint1.y, nebulaLightningData.endpoint1.z);

            // the one shot sound is only played when it can be heard at the closest point of the bolt
            if (!nebula->getLightningSound().empty())
            {
                const Vector closestPointOnLightning = cameraPos_w.findClosestPointOnLineSegment(endpoint0, endpoint1);
                const ClientNebula *const clientNebula = getClientNebulaById(nebulaLightningData.nebulaId);
                if (clientNebula)
                {
                    const SoundTemplate *const soundTemplate = clientNebula->getLightningSoundTemplate();
                    if (soundTemplate)
                    {
                        const float maximumSoundDistance = Audio::getFallOffDistance(soundTemplate->getDistanceAtMaxVolume());
                        const float dx2 = cameraPos_w.x - closestPointOnLightning.x;
                        const float dy2 = cameraPos_w.y - closestPointOnLightning.y;
                        const float dz2 = cameraPos_w.z - closestPointOnLightning.z;
                        if ((dy2 * dy2 + dx2 * dx2) + dz2 * dz2 < maximumSoundDistance * maximumSoundDistance)
                            Audio::playSound(nebula->getLightningSound().c_str(), closestPointOnLightning, nullptr);
                    }
                }
            }
            if (!nebula->getLightningSoundLoop().empty())
                SpaceVisualsExternals::hooks().attachSoundToObject(nebula->getLightningSoundLoop().c_str(), lightningObject);
        }
        else
        {
            lightningAppearance = dynamic_cast<LightningAppearance *>(objectWatcher.getPointer()->getAppearance());
        }

        objectWatcher.getPointer()->scheduleForAlter();
        const float currentElapsedTime = SpaceVisualsExternals::hooks().getElapsedTime();

        // client side collisions of the bolt with ships
        if (lightningAppearance)
        {
            Vector startPosition_w(nebulaLightningData.endpoint0.x, nebulaLightningData.endpoint0.y, nebulaLightningData.endpoint0.z);
            const Vector endPosition_w(nebulaLightningData.endpoint1.x, nebulaLightningData.endpoint1.y, nebulaLightningData.endpoint1.z);
            const Object *excludeObject = nullptr;
            const unsigned collisionFlags = ClientWorld::CF_tangible | ClientWorld::CF_childObjects | ClientWorld::CF_disablePortalCrossing;   // 0x1084

            Vector unitLightningRay(endPosition_w.x - startPosition_w.x, endPosition_w.y - startPosition_w.y, endPosition_w.z - startPosition_w.z);
            if (unitLightningRay.normalize())
            {
                // CollideParameters (constructor, setQuality(1)): +0 quality (medium), +4 type (collidable); ClientWorld::collide passes the pointer through
                // to the appearances' collide functions, which read exactly these two ints
                struct LocalCollideParameters { int quality; int type; };
                const LocalCollideParameters collideParameters = { 1, 0 };
                for (int i = 0; i < 10; ++i)
                {
                    CollisionInfo result;
                    if (ClientWorld::collide(CellProperty::getWorldCellProperty(), startPosition_w, endPosition_w, &collideParameters, result, collisionFlags, excludeObject) &&
                        result.m_object != nullptr)
                    {
                        excludeObject = result.m_object;
                        const Object *const rootParent = excludeObject->getRootParent();
                        const ClientObject *const clientRootParent = const_cast<Object *>(rootParent)->asClientObject();
                        if (clientRootParent && const_cast<ClientObject *>(clientRootParent)->asShipObject())
                        {
                            std::map<CachedNetworkId, float>::iterator hit = s_objectsRecentlyHitByLightning.find(CachedNetworkId(*rootParent));
                            if (hit == s_objectsRecentlyHitByLightning.end() || hit->second < currentElapsedTime)
                            {
                                const ClientNebula *const clientNebula = getClientNebulaById(nebulaLightningData.nebulaId);
                                if (clientNebula)
                                {
                                    createEffect(clientNebula->getClientHitLightningClientEffectTemplate(), result.m_point);
                                    s_objectsRecentlyHitByLightning[CachedNetworkId(*rootParent)] = currentElapsedTime + 2.0f;
                                }
                            }
                        }

                        // advance the start behind the object, but not past the end
                        const float sphereRadius = rootParent->getAppearanceSphereRadius();
                        const float ex = endPosition_w.x - result.m_point.x;
                        const float ey = endPosition_w.y - result.m_point.y;
                        const float ez = endPosition_w.z - result.m_point.z;
                        if (!((ez * ez + ex * ex) + ey * ey <= sphereRadius * sphereRadius))
                        {
                            startPosition_w = Vector(result.m_point.x + unitLightningRay.x * sphereRadius, result.m_point.y + unitLightningRay.y * sphereRadius,
                                                     result.m_point.z + unitLightningRay.z * sphereRadius);
                            excludeObject = rootParent;
                            continue;
                        }
                    }
                    break;
                }
            }
        }
        ++it;
    }
}

// the single player lightning simulation
void NebulaManagerClient::generateTestLightningEvents(float elapsedTime)
{
    if (!Game::getSinglePlayer())
        return;

    const NebulaManager::NebulaVector &nebulaVector = NebulaManager::getNebulaVector();
    for (NebulaManager::NebulaVector::const_iterator it = nebulaVector.begin(); it != nebulaVector.end(); ++it)
    {
        const Nebula *const nebula = *it;
        if (!(nebula->getDensity() > 0.0f))
            continue;
        if (nebula->getLightningAppearance().empty())
            continue;
        const float lightningFrequency = nebula->getLightningFrequency();
        if (!(lightningFrequency > 0.0f))
            continue;

        const float scaled = lightningFrequency * elapsedTime;
        // the scaled value is kept only when scaled < 0.5 (an unordered compare takes 0.5)
        const float averageLightningCountThisFrame = (scaled < 0.5f) ? scaled : 0.5f;
        // r * 2^-31: the product is rounded to 24 bits on the x87 stack before the compare
        const float draw = unitRandom(Random::random());
        if (!(draw < averageLightningCountThisFrame))
            continue;

        const float radius = nebula->getSphere().getRadius() * 0.3f;
        const Vector &center = nebula->getSphere().getCenter();
        const int lightningDurationMaxMs = static_cast<int>(nebula->getLightningDurationMax() * 1000.0f);

        NebulaLightningData nebulaLightningData;
        const int32_t startOffset = static_cast<int32_t>(SpaceVisualsExternals::hooks().getElapsedTime() * -1000.0f);   // 1000 - (elapsed * -1000 truncated)
        const int32_t start = 1000 - startOffset;
        const int half = lightningDurationMaxMs / 2;
        const int duration = Random::random() % (lightningDurationMaxMs - half + 1) + half;
        nebulaLightningData.syncStampStart = static_cast<uint32_t>(start);
        nebulaLightningData.syncStampEnd = static_cast<uint32_t>(duration + start);
        nebulaLightningData.nebulaId = nebula->getId();

        // end point 0 then end point 1: x, y, z each as randomReal(center - radius, center + radius)
        const float cx[3] = { center.x, center.y, center.z };
        float result[6];
        for (int i = 0; i < 6; ++i)
        {
            const float c = cx[i % 3];
            const float high = radius + c;
            const float low = c - radius;
            result[i] = randomRealInline(Random::random(), low, high);
        }
        nebulaLightningData.endpoint0.x = result[0];
        nebulaLightningData.endpoint0.y = result[1];
        nebulaLightningData.endpoint0.z = result[2];
        nebulaLightningData.endpoint1.x = result[3];
        nebulaLightningData.endpoint1.y = result[4];
        nebulaLightningData.endpoint1.z = result[5];
        enqueueLightning(nebulaLightningData);
    }
}

void NebulaManagerClient::handleServerHit(const ClientObject &victim, const NebulaLightningHitData &nebulaLightningHitData)
{
    const float currentElapsedTime = SpaceVisualsExternals::hooks().getElapsedTime();
    const ShipObject *const shipVictim = victim.asShipObject();
    if (!shipVictim)
    {
        Warning("NebulaManagerClient::handleServerHit on non-ship [%s]", victim.getNetworkId().getValueString().c_str());
        return;
    }

    const NebulaLightningData *const nebulaLightningData = findNebulaLightningData(nebulaLightningHitData.lightningId);
    const Transform &victimTransform_w = victim.getTransform_o2w();
    const Vector victimPos_w(victimTransform_w.matrix[0][3], victimTransform_w.matrix[1][3], victimTransform_w.matrix[2][3]);

    int nebulaId = 0;
    if (!nebulaLightningData)
    {
        float outMinDistance = 0.0f;
        float outMaxDistance = 0.0f;
        const Nebula *const nebula = NebulaManager::getClosestNebula(victimPos_w, 128.0f, outMinDistance, outMaxDistance);
        if (!nebula)
            return;
        nebulaId = nebula->getId();
    }
    else
        nebulaId = nebulaLightningData->nebulaId;

    // if no nebula is nearby, do nothing
    if (nebulaId == 0)
        return;

    const float currentSpeed = shipVictim->getCurrentSpeed();
    const float distancePerFrame = Clock::frameTime() * currentSpeed;
    const float shipSphereRadius = victim.getAppearanceSphereRadius();
    float offsetForward;
    if (nebulaLightningHitData.side == 0)
        offsetForward = shipSphereRadius * 0.5f + distancePerFrame;   // front
    else
        offsetForward = distancePerFrame;                              // back

    // a ship that was not hit by lightning recently gets a bolt across its nose
    std::map<CachedNetworkId, float>::const_iterator recent = s_objectsRecentlyHitByLightning.find(CachedNetworkId(victim));
    if (recent == s_objectsRecentlyHitByLightning.end() || currentElapsedTime < recent->second)
    {
        const float y = shipSphereRadius * -2.0f;
        const Transform &o2p = victim.getTransform_o2p();
        const float (&m)[3][4] = o2p.matrix;
        NebulaLightningData newNebulaLightningData;
        newNebulaLightningData.lightningId = nebulaLightningHitData.lightningId;
        newNebulaLightningData.nebulaId = nebulaId;
        const uint32_t serverStamp = GameNetwork::getServerSyncStampLong();
        newNebulaLightningData.syncStampStart = serverStamp - 1;
        newNebulaLightningData.syncStampEnd = (serverStamp - 1) + 2000;
        newNebulaLightningData.endpoint0.x = (((y * m[0][1]) + (offsetForward * m[0][2])) + (m[0][0] * 0.0f)) + m[0][3];
        newNebulaLightningData.endpoint0.y = (((y * m[1][1]) + (offsetForward * m[1][2])) + (m[1][0] * 0.0f)) + m[1][3];
        newNebulaLightningData.endpoint0.z = (((y * m[2][1]) + (offsetForward * m[2][2])) + (m[2][0] * 0.0f)) + m[2][3];
        enqueueLightning(newNebulaLightningData);
    }

    // the damage effect
    const ClientNebula *const clientNebula = getClientNebulaById(nebulaId);
    if (clientNebula)
        createEffect(clientNebula->getServerHitLightningClientEffectTemplate(), Vector(victimPos_w.x, victimPos_w.y, victimPos_w.z + offsetForward));
}

void NebulaManagerClient::handleServerEnvironmentalDamage(const ClientObject &victim, const EnvironmentalHitData &environmentalHitData)
{
    const ClientNebula *const clientNebula = getClientNebulaById(environmentalHitData.nebulaId);
    if (clientNebula)
    {
        const Transform &t = victim.getTransform_o2w();
        createEffect(clientNebula->getEnvironmentalDamageClientEffectTemplate(), Vector(t.matrix[0][3], t.matrix[1][3], t.matrix[2][3]));
    }
}

void NebulaManagerClient::updateClientNebulaData(const Vector &center, float range)
{
    if (range < 0.0f)
        WarningStrictFatal("Sphere has negative radius!");   // the Sphere constructor of the temporary sphere

    ShaderGroupList masterShaderGroupList;

    const Camera *const camera = getGameCamera();
    if (!camera)
        return;
    const Volume &frustum = camera->getFrustumVolume();

    const bool forceRegenerate = Config::getRegenerate();
    if (forceRegenerate)
        Config::setRegenerate(false);

    // the ranges (squared) the shells start at
    typedef std::map<float, const Shader *> RangeShaderMap;
    RangeShaderMap rangeShaderMap;
    const int numberOfRanges = Config::getNumShells() > 1 ? Config::getNumShells() : 1;
    {
        const float numRangesFactor = 1.0f / static_cast<float>(numberOfRanges);
        const float increment = (numRangesFactor * camera->getFarPlane() + camera->getFarPlane()) * numRangesFactor;
        for (int i = 0; i < numberOfRanges; ++i)
        {
            const float distance = static_cast<float>(i) * increment;
            const float rangeSquared = distance * distance;
            rangeShaderMap.insert(std::make_pair(rangeSquared, static_cast<const Shader *>(nullptr)));
        }
    }

    for (std::map<int, ClientNebula *>::iterator it = s_clientNebulaMap.begin(); it != s_clientNebulaMap.end(); ++it)
    {
        ClientNebula *const clientNebula = it->second;
        const Nebula *const nebula = NebulaManager::getNebulaById(clientNebula->getId());
        if (!(nebula->getDensity() > 0.0f))
            continue;

        const Sphere &sphere = nebula->getSphere();
        const float reach = sphere.getRadius() + range;
        if (!(distanceSquaredZYX(center, sphere.getCenter()) < reach * reach))
        {
            // out of range of the camera: free the quads
            if (clientNebula->isPopulated())
                clientNebula->clear();
            continue;
        }

        // force the nebulas to regenerate
        if (forceRegenerate && clientNebula->isPopulated())
            clientNebula->clear();
        if (!clientNebula->isPopulated())
            clientNebula->populate();

        NebulaVisualQuadShaderGroup *const shaderGroup = clientNebula->getNebulaVisualQuadShaderGroup();
        if (shaderGroup)
        {
            // the nearest and farthest points of the nebula along the line to the camera delimit the shells it spans
            Vector sphereToCamera_w(center.x - sphere.getCenter().x, center.y - sphere.getCenter().y, center.z - sphere.getCenter().z);
            sphereToCamera_w.approximateNormalize();
            const float radius = sphere.getRadius();
            const Vector sphereRadiusToCamera(sphereToCamera_w.x * radius, sphereToCamera_w.y * radius, sphereToCamera_w.z * radius);
            const Vector sphereNearEdge(sphere.getCenter().x - sphereRadiusToCamera.x, sphere.getCenter().y - sphereRadiusToCamera.y, sphere.getCenter().z - sphereRadiusToCamera.z);
            const Vector sphereFarEdge(sphereRadiusToCamera.x + sphere.getCenter().x, sphereRadiusToCamera.y + sphere.getCenter().y, sphereRadiusToCamera.z + sphere.getCenter().z);
            const float rangeSquaredNear = distanceSquaredZYX(sphereNearEdge, center);
            const float rangeSquaredFar = distanceSquaredZYX(sphereFarEdge, center);
            rangeShaderMap.insert(std::make_pair(rangeSquaredNear, &shaderGroup->getShader()));
            rangeShaderMap.insert(std::make_pair(rangeSquaredFar, &shaderGroup->getShader()));
        }

        // test the nebula against the view frustum
        const Sphere sphere_c = camera->rotateTranslate_w2o(sphere);
        if (!testSphereAgainstFrustumNebula(frustum, sphere_c))
            continue;
        if (shaderGroup)
            masterShaderGroupList.addShaderGroupData(*shaderGroup);
    }

    // the shells: a new shell starts at every range that is at least 10 (squared) metres from the last one and does not repeat the last shader
    s_shaderGroupListShellMap.clear();
    {
        const Shader *lastShader = nullptr;
        float lastRangeSquared = -10000.0f;   // 0xc61c4000
        for (RangeShaderMap::const_iterator it = rangeShaderMap.begin(); it != rangeShaderMap.end(); ++it)
        {
            const float rangeSquared = it->first;
            const Shader *const shader = it->second;
            if (shader != nullptr && shader == lastShader)
                continue;
            if (rangeSquared - lastRangeSquared < 10.0f)
                continue;
            s_shaderGroupListShellMap[rangeSquared];
            lastShader = shader;
            lastRangeSquared = rangeSquared;
        }
    }

    // the visible quads of the master list go into the shell they start in
    ShaderGroupList::ShaderGroupMap &masterShaderGroupMap = masterShaderGroupList.getShaderGroupMap();
    for (ShaderGroupList::ShaderGroupMap::iterator sgm = masterShaderGroupMap.begin(); sgm != masterShaderGroupMap.end(); ++sgm)
    {
        const Shader *const shader = sgm->first;
        const NebulaVisualQuadShaderGroup::NebulaVisualQuadVector &quads = sgm->second->getNebulaVisualQuads();
        for (NebulaVisualQuadShaderGroup::NebulaVisualQuadVector::const_iterator q = quads.begin(); q != quads.end(); ++q)
        {
            const NebulaVisualQuad &quad = **q;
            const Sphere &sphere = quad.getSphere();
            const Sphere sphere_c = camera->rotateTranslate_w2o(sphere);
            if (!testSphereAgainstFrustumQuad(frustum, sphere_c))
                continue;

            Vector sphereToCamera_w(center.x - sphere.getCenter().x, center.y - sphere.getCenter().y, center.z - sphere.getCenter().z);
            sphereToCamera_w.approximateNormalize();
            const float radius = sphere.getRadius();
            const Vector sphereNearEdge(sphere.getCenter().x - sphereToCamera_w.x * radius, sphere.getCenter().y - sphereToCamera_w.y * radius,
                                        sphere.getCenter().z - sphereToCamera_w.z * radius);
            const float rangeSquared = distanceSquaredZYX(sphereNearEdge, center);

            std::map<float, ShaderGroupList>::iterator shell = s_shaderGroupListShellMap.lower_bound(rangeSquared);
            if (shell != s_shaderGroupListShellMap.begin())
                --shell;
            shell->second.addQuad(*shader, &quad);
        }
    }

    generateShaderPrimitives();
}

void NebulaManagerClient::generateShaderPrimitives()
{
    s_currentNumShaderPrimitivesNear = 0;
    s_currentNumShaderPrimitivesFar = 0;
    s_currentNumQuadsNear = 0;
    s_currentNumQuadsFar = 0;

    const Camera *const camera = getGameCamera();
    if (!camera)
        return;

    const float farPlaneSquared = camera->getFarPlane() * camera->getFarPlane();
    const Vector cameraPos_w = camera->getTransform_o2w().getPosition_p();

    for (std::vector<NebulaShellShaderPrimitive *>::iterator i = s_nebulaShellShaderPrimitives.begin(); i != s_nebulaShellShaderPrimitives.end(); ++i)
        delete *i;
    s_nebulaShellShaderPrimitives.clear();

    for (std::map<float, ShaderGroupList>::iterator it = s_shaderGroupListShellMap.begin(); it != s_shaderGroupListShellMap.end();)
    {
        ShaderGroupList &shaderGroupList = it->second;
        ++it;
        // the last shell and every shell that starts beyond the far plane is drawn outside the far plane
        const bool isOutsideFarPlane = (it == s_shaderGroupListShellMap.end()) || (farPlaneSquared < it->first);

        ShaderGroupList::ShaderGroupMap &shaderGroupMap = shaderGroupList.getShaderGroupMap();
        for (ShaderGroupList::ShaderGroupMap::iterator sgm = shaderGroupMap.begin(); sgm != shaderGroupMap.end(); ++sgm)
        {
            NebulaVisualQuadShaderGroup *const shaderGroup = sgm->second;
            shaderGroup->sortQuads(cameraPos_w);
            const int totalQuads = static_cast<int>(shaderGroup->getNebulaVisualQuads().size());
            const NebulaVisualQuadShaderGroup::NebulaVisualQuadVector &quads = shaderGroup->getNebulaVisualQuads();
            for (int quadBegin = 0; quadBegin < totalQuads; quadBegin += s_maxQuadsPerBuffer)
            {
                const int quadEnd = (s_maxQuadsPerBuffer + quadBegin <= totalQuads) ? s_maxQuadsPerBuffer + quadBegin : totalQuads;
                const float endQuadRangeSquared = -quads[static_cast<size_t>(quadEnd - 1)]->getSort();
                NebulaShellShaderPrimitive *const shaderPrimitive = new NebulaShellShaderPrimitive(*shaderGroup, quadBegin, quadEnd, endQuadRangeSquared, isOutsideFarPlane);
                s_nebulaShellShaderPrimitives.push_back(shaderPrimitive);
                if (isOutsideFarPlane)
                {
                    ++s_currentNumShaderPrimitivesFar;
                    s_currentNumQuadsFar += quadEnd - quadBegin;
                }
                else
                {
                    ++s_currentNumShaderPrimitivesNear;
                    s_currentNumQuadsNear += quadEnd - quadBegin;
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
// Config
void NebulaManagerClient::Config::setOrientedPercent(float f) { s_orientedPercent = f; }
void NebulaManagerClient::Config::setNumShells(int i) { s_numShells = i; }
void NebulaManagerClient::Config::setRegenerate(bool b) { s_regenerate = b; }
void NebulaManagerClient::Config::setRandomSeedOffset(int i) { s_randomSeedOffset = i; }
void NebulaManagerClient::Config::setColorVariance(const VectorArgb &v) { s_colorVariance = v; }
void NebulaManagerClient::Config::setQuadGenerationRadius(float f) { s_quadGenerationRadius = f; }
void NebulaManagerClient::Config::setRenderNear(bool b) { s_renderNear = b; }
void NebulaManagerClient::Config::setRenderFar(bool b) { s_renderFar = b; }
float NebulaManagerClient::Config::getOrientedPercent() { return s_orientedPercent; }
int NebulaManagerClient::Config::getNumShells() { return s_numShells; }
bool NebulaManagerClient::Config::getRegenerate() { return s_regenerate; }
int NebulaManagerClient::Config::getRandomSeedOffset() { return s_randomSeedOffset; }
const VectorArgb &NebulaManagerClient::Config::getColorVariance() { return s_colorVariance; }
float NebulaManagerClient::Config::getQuadGenerationRadius() { return s_quadGenerationRadius; }
bool NebulaManagerClient::Config::getRenderNear() { return s_renderNear; }
bool NebulaManagerClient::Config::getRenderFar() { return s_renderFar; }

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
// diagnostics
int NebulaManagerClient::Diagnostics::getNumberOfClientNebulas() { return static_cast<int>(s_clientNebulaMap.size()); }
int NebulaManagerClient::Diagnostics::getNumberOfShells() { return static_cast<int>(s_shaderGroupListShellMap.size()); }
int NebulaManagerClient::Diagnostics::getNumberOfShellPrimitives() { return static_cast<int>(s_nebulaShellShaderPrimitives.size()); }
const NebulaShellShaderPrimitive *NebulaManagerClient::Diagnostics::getShellPrimitive(int index) { return s_nebulaShellShaderPrimitives[static_cast<size_t>(index)]; }
int NebulaManagerClient::Diagnostics::getNumberOfLightnings() { return static_cast<int>(s_lightningObjectVector.size()); }
const NebulaLightningData *NebulaManagerClient::Diagnostics::getLightningData(int index) { return &s_lightningObjectVector[static_cast<size_t>(index)].first; }
Object *NebulaManagerClient::Diagnostics::getLightningObject(int index) { return s_lightningObjectVector[static_cast<size_t>(index)].second.getPointer(); }
int NebulaManagerClient::Diagnostics::getNumberOfRecentlyHitObjects() { return static_cast<int>(s_objectsRecentlyHitByLightning.size()); }
int NebulaManagerClient::Diagnostics::getNumberOfNebulaSounds() { return static_cast<int>(s_nebulaSoundMap.size()); }
int NebulaManagerClient::Diagnostics::getNumberOfLightningsSpawnedThisFrame() { return s_numLightningsSpawnedThisFrame; }
int NebulaManagerClient::Diagnostics::getPlayerEnteredNebulasCount() { return s_playerEnteredNebulasCount; }
int NebulaManagerClient::Diagnostics::getShaderPrimitiveCount(bool farShell) { return farShell ? s_currentNumShaderPrimitivesFar : s_currentNumShaderPrimitivesNear; }
int NebulaManagerClient::Diagnostics::getQuadCount(bool farShell) { return farShell ? s_currentNumQuadsFar : s_currentNumQuadsNear; }
Object *NebulaManagerClient::Diagnostics::getNearObject() { return s_worldRenderObject.getPointer(); }
Object *NebulaManagerClient::Diagnostics::getFarObject() { return s_worldEnvironmentRenderObject.getPointer(); }
void NebulaManagerClient::Diagnostics::setShowNebulaExtents(bool value) { s_showNebulaExtents = value; }
void NebulaManagerClient::Diagnostics::setLightningEnabled(bool value) { s_lightningEnabled = value; }
bool NebulaManagerClient::Diagnostics::getLightningEnabled() { return s_lightningEnabled; }
void NebulaManagerClient::Diagnostics::setMaxQuadsPerBuffer(int value) { s_maxQuadsPerBuffer = value; }
int NebulaManagerClient::Diagnostics::getMaxQuadsPerBuffer() { return s_maxQuadsPerBuffer; }
