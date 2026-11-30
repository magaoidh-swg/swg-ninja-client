// HyperspaceStages.cpp -- see HyperspaceStages.h.
#include "HyperspaceStages.h"

#include "ShipObject.h"   // first: ShipBitArray.h needs std::numeric_limits<>::max() before windows.h defines the max macro

#include "Appearance.h"
#include "AppearanceTemplateList.h"
#include "Audio.h"
#include "Bloom.h"
#include "CameraMath.h"
#include "CameraExternals.h"
#include "CellProperty.h"
#include "ClientEffect.h"
#include "ClientEffectTemplate.h"
#include "ClientEffectTemplateList.h"
#include "ClientWorld.h"
#include "CockpitCamera.h"
#include "ContainedByProperty.h"
#include "CrcStrings.h"
#include "ExitChain.h"
#include "GameCamera.h"
#include "Game.h"
#include "Graphics.h"
#include "Iff.h"
#include "InstallTimer.h"
#include "MemoryBlockManagedObject.h"
#include "Object.h"
#include "ParticleEffectAppearance.h"
#include "PortalProperty.h"
#include "RenderWorld.h"
#include "ShadowVolume.h"
#include "ShipController.h"
#include "SetupClientParticle.h"
#include "SoundTemplateList.h"
#include "SpaceControlExternals.h"
#include "Tag.h"
#include "Transform.h"
#include "World.h"
#include "X87Precision.h"

#include <cstdio>
#include <cstring>

namespace HyperspaceStages
{
    namespace
    {
        // the statics of the translation unit (enter, leave, third person: zero until the file is read; the disable delay: the
        // initial value is 0x40a00000 = 5.0f, which the DATA chunk of the file replaces)
        CockpitStageData s_enterCockpitStageData;
        CockpitStageData s_leaveCockpitStageData;
        ThirdPersonStageData s_thirdPersonStageData;
        float s_secondsToDisableOtherObjects = 5.0f;
        std::vector<const SoundTemplate *> s_cachedSounds;
        bool s_installed = false;

        const char *const cs_iffHyperspaceFileName = "scene/hyperspace.iff";
        const char *const cs_cockpitCellNames[] = { "cockpit", "bridge", nullptr };

        void d_deactivateSpaceEnvironment()
        {
            SpaceControlExternals::unimplemented("HyperspaceStages::deactivateSpaceEnvironmentObjects: TerrainObject::getInstance->getAppearance as a ClientSpaceTerrainAppearance "
                                                 "-> getSpaceEnvironment() -> disableEnvironmentForHyperspace() (the space terrain belongs to another library)");
        }
        Object *d_getPlayer() { return Game::getPlayer(); }
        const SoundTemplate *d_fetchSoundTemplate(const char *path) { return SoundTemplateList::fetch(path); }
        void d_releaseSoundTemplate(const SoundTemplate *soundTemplate) { SoundTemplateList::release(soundTemplate); }
        void d_playSound(const char *path)
        {
            if (path && *path)    // the image hands the (possibly empty) name on as a TemporaryCrcString; an empty name plays nothing
                Audio::playSound(path);
        }

        Appearance *d_createAppearance(const char *path) { return AppearanceTemplateList::createAppearance(path); }
        const ClientEffectTemplate *d_fetchClientEffectTemplate(const char *path) { return ClientEffectTemplateList::fetch(CrcLowerString(path)); }

        Services makeDefaults()
        {
            Services s;
            s.deactivateSpaceEnvironment = &d_deactivateSpaceEnvironment;
            s.getPlayer = &d_getPlayer;
            s.fetchSoundTemplate = &d_fetchSoundTemplate;
            s.releaseSoundTemplate = &d_releaseSoundTemplate;
            s.playSound = &d_playSound;
            s.createAppearance = &d_createAppearance;
            s.fetchClientEffectTemplate = &d_fetchClientEffectTemplate;
            return s;
        }
        Services &storage()
        {
            static Services s_services = makeDefaults();
            return s_services;
        }

        // The camera placement shared by the cockpit stage's begin and draw: the parent cell, the hyperspace offset of the source camera with the portal
        // transitions off, active.
        void placeCameraAtCockpit(GameCamera &camera, CellProperty *cell, const Transform &offset)
        {
            camera.setParentCell(cell);                                                    // vtable +0x34
            CellProperty::setPortalTransitionsEnabled(false);
            camera.setTransform_o2p(offset);                                               // the 12 floats copied to +0x50, then positionAndRotationChanged (+0x58)
            CellProperty::setPortalTransitionsEnabled(true);
            camera.setActive(true);                                                        // vtable +0x30
        }

        // SaveCameraParameters (save from the source camera, restore into the stage camera) as the stages inline it: the near plane (+0xf8), far plane (+0xfc) and horizontal field
        // of view (+0x100) are copied, then GameCamera::setFlag208(false)
        void copyCameraParameters(const Camera &source, GameCamera &camera)
        {
            camera.setNearPlane(source.getNearPlane());
            camera.setFarPlane(source.getFarPlane());
            camera.setHorizontalFieldOfView(source.getHorizontalFieldOfView());
            camera.setFlag208(false);
        }

        // read_misc of 4 bytes: the dword as it is (a float returned through the x87 stack would quiet a signalling NaN)
        float readFloatRaw(Iff &iff)
        {
            const uint32_t bits = iff.read_uint32();
            float value;
            std::memcpy(&value, &bits, 4);
            return value;
        }

        // the scene render both stages share; the cockpit stage wraps it in the bloom pre / post pass, the third person stage does not
        void clearAndRenderScene(GameCamera &camera)
        {
            Graphics::clearViewport(false, 0, true, 1.0f, true, 0);                       // the colour is not cleared
            ClientWorld::addRenderHookFunctions(&camera);
            camera.renderScene();
            ClientWorld::removeRenderHookFunctions();
            ShadowVolume::renderShadowAlpha(&camera);
        }
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------- data
    const CockpitStageData &getEnterCockpitStageData() { return s_enterCockpitStageData; }
    const CockpitStageData &getLeaveCockpitStageData() { return s_leaveCockpitStageData; }
    const ThirdPersonStageData &getThirdPersonStageData() { return s_thirdPersonStageData; }
    float getSecondsToDisableOtherObjects() { return s_secondsToDisableOtherObjects; }
    void setStageDataForTesting(const CockpitStageData &enter, const ThirdPersonStageData &thirdPerson, const CockpitStageData &leave, float secondsToDisableOtherObjects)
    {
        s_enterCockpitStageData = enter;
        s_thirdPersonStageData = thirdPerson;
        s_leaveCockpitStageData = leave;
        s_secondsToDisableOtherObjects = secondsToDisableOtherObjects;
    }

    Services &services() { return storage(); }
    void resetServices() { storage() = makeDefaults(); }

    const char *const *cockpitCellNames() { return cs_cockpitCellNames; }

    Vector getCameraOffsetDirection() { return Vector(0.0f, 0.1f, -1.0f); }                // 0, 0x3dcccccd, 0xbf800000

    void advanceThirdPersonTransform(Transform &transform, float elapsedTime, float speed, float radianRollsPerSecond)
    {
        const X87::Rounder r;
        float(&m)[3][4] = transform.matrix;
        const float radiansToRoll = static_cast<float>(r(static_cast<double>(radianRollsPerSecond) * elapsedTime));   // fld; fmul time; fstp
        const double distanceToMove = r(static_cast<double>(speed) * elapsedTime);                                     // fld; fmul time (kept on the stack)
        // the rotation of (0, 0, distance): (m[r][0] + m[r][1]) * 0.0 + m[r][2] * distance -- the z row first, the x row adds m01 to m00 in that order
        const float z = static_cast<float>(r(r(r(static_cast<double>(m[2][0]) + m[2][1]) * 0.0) + r(static_cast<double>(m[2][2]) * distanceToMove)));
        const float y = static_cast<float>(r(r(r(static_cast<double>(m[1][0]) + m[1][1]) * 0.0) + r(static_cast<double>(m[1][2]) * distanceToMove)));
        const float x = static_cast<float>(r(r(r(static_cast<double>(m[0][1]) + m[0][0]) * 0.0) + r(static_cast<double>(m[0][2]) * distanceToMove)));
        // fld v.x; fadd tx; fstp tx (each component)
        m[0][3] = static_cast<float>(r(static_cast<double>(x) + m[0][3]));
        m[1][3] = static_cast<float>(r(static_cast<double>(y) + m[1][3]));
        m[2][3] = static_cast<float>(r(static_cast<double>(z) + m[2][3]));
        transform.roll_l(radiansToRoll);
    }

    void load_0000(Iff &iff)
    {
        iff.enterForm(TAG(0, 0, 0, 0));
        iff.enterChunk(TAG(D, A, T, A));
        s_secondsToDisableOtherObjects = readFloatRaw(iff);
        iff.exitChunk();

        iff.enterChunk(TAG(S, T, G, 1));
        s_enterCockpitStageData.cockpitStageTime = readFloatRaw(iff);
        s_enterCockpitStageData.particleAppearancePath = iff.read_string();                // read_stdstring
        s_enterCockpitStageData.clientEffectTemplatePath = iff.read_string();
        s_enterCockpitStageData.particleOffset = readFloatRaw(iff);
        s_enterCockpitStageData.hyperspaceCockpitSoundPath = iff.read_string();
        iff.exitChunk();

        iff.enterChunk(TAG(S, T, G, 2));
        s_thirdPersonStageData.thirdPersonStageTime = readFloatRaw(iff);
        s_thirdPersonStageData.hyperspaceSpeed = readFloatRaw(iff);
        s_thirdPersonStageData.hyperspaceRadianRollsPerSecond = readFloatRaw(iff);
        s_thirdPersonStageData.hyperspaceSoundPath = iff.read_string();
        iff.exitChunk();

        iff.enterChunk(TAG(S, T, G, 3));
        s_leaveCockpitStageData.cockpitStageTime = readFloatRaw(iff);
        s_leaveCockpitStageData.particleAppearancePath = iff.read_string();
        s_leaveCockpitStageData.clientEffectTemplatePath = iff.read_string();
        s_leaveCockpitStageData.particleOffset = readFloatRaw(iff);
        s_leaveCockpitStageData.hyperspaceCockpitSoundPath = iff.read_string();
        iff.exitChunk();

        iff.exitForm();
    }

    bool load()
    {
        bool opened = false;
        std::vector<uint8_t> bytes;
        if (CameraExternals::hooks().loadFile && CameraExternals::hooks().loadFile(cs_iffHyperspaceFileName, bytes))
        {
            opened = true;
            Iff iff(bytes);
            (void)load(iff);
        }
        // the sound templates of the three stages are fetched and kept so the sounds are in memory when a stage begins (enter, leave, third person: the order of the checks)
        if (!s_enterCockpitStageData.hyperspaceCockpitSoundPath.empty())
            s_cachedSounds.push_back(services().fetchSoundTemplate(s_enterCockpitStageData.hyperspaceCockpitSoundPath.c_str()));
        if (!s_leaveCockpitStageData.hyperspaceCockpitSoundPath.empty())
            s_cachedSounds.push_back(services().fetchSoundTemplate(s_leaveCockpitStageData.hyperspaceCockpitSoundPath.c_str()));
        if (!s_thirdPersonStageData.hyperspaceSoundPath.empty())
            s_cachedSounds.push_back(services().fetchSoundTemplate(s_thirdPersonStageData.hyperspaceSoundPath.c_str()));
        return opened;
    }

    bool load(Iff &iff)                                                                     // the FORM HYPR part
    {
        bool loaded = false;
        iff.enterForm(TAG(H, Y, P, R));                                                     // the answer is not used
        // the image asks for the name without the end-of-form test; the test only keeps an empty form from failing here
        if (!iff.atEndOfForm() && iff.getCurrentName() == TAG(0, 0, 0, 0))
        {
            load_0000(iff);
            loaded = true;
        }
        // any other version: the image only formats the tag and the location into a buffer that is not used
        iff.exitForm();
        return loaded;
    }

    void remove()
    {
        for (std::vector<const SoundTemplate *>::const_iterator i = s_cachedSounds.begin(); i != s_cachedSounds.end(); ++i)
            if (*i)
                services().releaseSoundTemplate(*i);
        s_cachedSounds.clear();
        s_installed = false;
    }

    void install()
    {
        InstallTimer const installTimer("HyperspaceIoWin::install");
        load();
        ExitChain::add(&remove, "HyperspaceIoWinNamespace::remove");
        s_installed = true;
    }
    bool isInstalled() { return s_installed; }
    int getCachedSoundCount() { return static_cast<int>(s_cachedSounds.size()); }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------- helpers
    CellProperty *findShipCameraCell(ShipObject *shipObject)
    {
        if (PortalProperty *const portalProperty = shipObject ? static_cast<PortalProperty *>(shipObject->getPortalProperty()) : nullptr)
        {
            for (int i = 0; cs_cockpitCellNames[i]; ++i)
                if (CellProperty *const cell = portalProperty->getCell(cs_cockpitCellNames[i]))
                    return cell;
        }
        return shipObject ? shipObject->getParentCell() : nullptr;
    }

    Object *findTopMostRootObject(Object *object)
    {
        if (!object)
            return nullptr;
        Object *topObject = object;
        do
        {
            for (Object *parent = topObject->getParent(); parent; parent = topObject->getParent())
                topObject = parent;
            ContainedByProperty *containedBy = topObject->getContainedByProperty();         // vtable +0x24
            while (containedBy)
            {
                Object *const container = containedBy->getContainedBy();
                if (!container)
                    break;
                topObject = container;
                containedBy = topObject->getContainedByProperty();
            }
        } while (topObject->getParent());
        return topObject;
    }

    void deactivateSpaceEnvironmentObjects()
    {
        services().deactivateSpaceEnvironment();
    }

    void disableOtherObjectsThisFrame(const ShipObject *playerShip, const Object *currentCamera)
    {
        for (int list = 0; list < 2; ++list)                                                // WOL_Tangible, WOL_TangibleNotTargetable
        {
            const int count = World::getNumberOfObjects(list);
            for (int index = 0; index < count; ++index)
            {
                Object *const root = findTopMostRootObject(World::getObject(list, index));
                if (root != playerShip && root != currentCamera)
                    if (CameraExternals::hooks().renderWorldHideObject)
                        CameraExternals::hooks().renderWorldHideObject(root);               // RenderWorld::recursivelyDisableDpvsObjectsForThisRender
            }
        }
    }

    void letterBoxCamera(GameCamera *camera)
    {
        int minimumX = 0;
        int minimumY = 0;
        int maximumX = 0;
        int maximumY = 0;
        camera->getViewport(minimumX, minimumY, maximumX, maximumY);                         // x0, y0, width, height in the image: the stores of the original are kept
        const int originalWidth = maximumY - minimumX;
        const int originalHeight = maximumY - minimumX;
        const int newHeight = static_cast<int>(static_cast<float>(originalWidth) * 0.42553192f);   // fild; fmul (0x3ed9df52, 1 / 2.35f); __ftol
        const int heightDifferenceHalf = (originalHeight - newHeight) / 2;
        camera->setViewport(minimumX, minimumY + heightDifferenceHalf, maximumX, maximumY - heightDifferenceHalf);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------- Stage
    Stage::Stage() {}
    Stage::~Stage() {}

    // ---------------------------------------------------------------------------------------------------------------------------------------------------- CockpitStage
    CockpitStage::CockpitStage(CockpitCamera *sourceCamera, ShipObject *playerShip)
    : Stage(),
      m_sourceCamera(sourceCamera),
      m_camera(new GameCamera),
      m_playerShip(playerShip),
      m_elapsedTime(0.0f),
      m_particleObject(),
      m_deactivatedEnvironment(false)
    {
    }

    CockpitStage::~CockpitStage()
    {
        delete m_camera;
        if (m_particleObject.getPointer())
        {
            delete m_particleObject.getPointer();                                            // vtable slot 0 with 1
            m_particleObject = nullptr;
        }
    }

    const CockpitStageData &CockpitStage::getStageData() const { return s_enterCockpitStageData; }
    bool CockpitStage::hideOtherObjects() const { return true; }

    void CockpitStage::begin()
    {
        if (!m_sourceCamera.getPointer() || !m_playerShip.getPointer())
            return;
        const CockpitStageData &data = getStageData();                                       // vtable slot 6

        services().playSound(data.hyperspaceCockpitSoundPath.c_str());
        CellProperty *const cell = findShipCameraCell(m_playerShip.getPointer());
        placeCameraAtCockpit(*m_camera, cell, m_sourceCamera->getHyperspaceCameraOffset());
        copyCameraParameters(*m_sourceCamera.getPointer(), *m_camera);
        ClientWorld::addCamera(m_camera);

        // a ship without a portal property (not a pob ship) hides the player from its own cockpit camera
        if (!m_playerShip->getPortalProperty())
            m_camera->addObjectToHide(services().getPlayer());

        // the particle effect hung in front of the camera
        if (Appearance *const appearance = services().createAppearance(data.particleAppearancePath.c_str()))
        {
            ParticleEffectAppearance *const particleEffectAppearance = ParticleEffectAppearance::asParticleEffectAppearance(appearance);
            if (!particleEffectAppearance)
            {
                delete appearance;                                                           // vtable slot 0 with 1
            }
            else
            {
                Object *const particleObject = new MemoryBlockManagedObject;
                m_particleObject = particleObject;
                particleObject->setAppearance(particleEffectAppearance);
                particleEffectAppearance->setEnabled(true);
                RenderWorld::addObjectNotifications(*particleObject);
                SetupClientParticle::addNotifications(*particleObject);
                particleObject->addToWorld();                                                // vtable +8
                particleObject->scheduleForAlter();                                          // vtable +0x3c
                // the identity moved along its z axis by the offset: rotate (0, 0, offset) with the copy and add it to the translation
                Transform transform;
                const Vector moved = CameraMath::rotateL2P_4361f0(transform, Vector(0.0f, 0.0f, data.particleOffset));
                transform.move_p(moved);
                particleObject->setTransform_o2p(transform);                                 // 12 floats copied to +0x50, positionAndRotationChanged (+0x58)
                m_camera->addChildObject_o(particleObject);
            }
        }

        // the client effect played at the camera
        if (const ClientEffectTemplate *const effectTemplate = services().fetchClientEffectTemplate(data.clientEffectTemplatePath.c_str()))
        {
            const Vector position(m_camera->getPosition_p());                               // +0x5c / +0x6c / +0x7c
            ClientEffect *const effect = effectTemplate->createClientEffect(cell, position, Vector::unitY);        // template, cell, position
            effect->execute();                                                               // vtable +4
            delete effect;                                                                   // vtable +0
            effectTemplate->release();
        }
    }

    void CockpitStage::alter(float time)
    {
        const X87::Rounder r;
        m_elapsedTime = static_cast<float>(r(static_cast<double>(time) + m_elapsedTime));   // fld time; fadd +0x18; fstp
    }

    const char *CockpitStage::getName() const { return "CockpitStage"; }

    void CockpitStage::draw()
    {
        if (!m_sourceCamera.getPointer() || !m_playerShip.getPointer())
            return;
        if (hideOtherObjects() && s_secondsToDisableOtherObjects < m_elapsedTime)           // vtable +0x1c; the disable delay < elapsed
        {
            if (!m_deactivatedEnvironment)
            {
                deactivateSpaceEnvironmentObjects();
                m_deactivatedEnvironment = true;
            }
            disableOtherObjectsThisFrame(m_playerShip.getPointer(), m_camera);
        }
        Bloom::preSceneRender();
        placeCameraAtCockpit(*m_camera, findShipCameraCell(m_playerShip.getPointer()), m_sourceCamera->getHyperspaceCameraOffset());
        clearAndRenderScene(*m_camera);
        Bloom::postSceneRender();
    }

    bool CockpitStage::isDone() const
    {
        return getStageData().cockpitStageTime < m_elapsedTime;
    }

    void CockpitStage::finish()
    {
        ClientWorld::removeCamera(m_camera);
        if (Object *const particleObject = m_particleObject.getPointer())
            particleObject->removeFromWorld();                                               // vtable +0xc
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------- CockpitLeaveStage
    CockpitLeaveStage::CockpitLeaveStage(CockpitCamera *sourceCamera, ShipObject *playerShip)
    : CockpitStage(sourceCamera, playerShip)
    {
    }
    CockpitLeaveStage::~CockpitLeaveStage() {}
    const char *CockpitLeaveStage::getName() const { return "CockpitLeaveStage"; }
    const CockpitStageData &CockpitLeaveStage::getStageData() const { return s_leaveCockpitStageData; }
    bool CockpitLeaveStage::hideOtherObjects() const { return false; }

    // ---------------------------------------------------------------------------------------------------------------------------------------------------- ThirdPersonStage
    ThirdPersonStage::ThirdPersonStage(CockpitCamera *sourceCamera, ShipObject *playerShip)
    : Stage(),
      m_sourceCamera(sourceCamera),
      m_camera(new GameCamera),
      m_playerShip(playerShip),
      m_elapsedTime(0.0f)
    {
    }
    ThirdPersonStage::~ThirdPersonStage() { delete m_camera; }

    void ThirdPersonStage::begin()
    {
        if (!m_sourceCamera.getPointer() || !m_playerShip.getPointer())
            return;
        services().playSound(s_thirdPersonStageData.hyperspaceSoundPath.c_str());

        // the camera stands behind and a little above the ship at the camera's maximum zoom out: each component of the direction times the zoom, the rotation
        // of the copy, its sum with the translation
        const X87::Rounder r;
        const double maximumZoom = static_cast<double>(m_sourceCamera->getMaximumZoomOutSetting());
        const Vector direction(getCameraOffsetDirection());
        const Vector offset_p(static_cast<float>(r(direction.x * maximumZoom)), static_cast<float>(r(direction.y * maximumZoom)), static_cast<float>(r(direction.z * maximumZoom)));
        CellProperty *const cell = m_playerShip->getParentCell();
        Transform targetTransform = m_playerShip->getTransform_o2c();
        const Vector moved = CameraMath::rotateL2P_4361f0(targetTransform, offset_p);
        targetTransform.matrix[0][3] = static_cast<float>(r(static_cast<double>(targetTransform.matrix[0][3]) + moved.x));
        targetTransform.matrix[1][3] = static_cast<float>(r(static_cast<double>(targetTransform.matrix[1][3]) + moved.y));
        targetTransform.matrix[2][3] = static_cast<float>(r(static_cast<double>(targetTransform.matrix[2][3]) + moved.z));

        m_camera->setParentCell(cell);
        CellProperty::setPortalTransitionsEnabled(false);
        m_camera->setTransform_o2p(targetTransform);
        CellProperty::setPortalTransitionsEnabled(true);
        m_camera->setActive(true);
        copyCameraParameters(*m_sourceCamera.getPointer(), *m_camera);
        ClientWorld::addCamera(m_camera);
        deactivateSpaceEnvironmentObjects();
    }

    void ThirdPersonStage::alter(float time)
    {
        if (!m_sourceCamera.getPointer() || !m_playerShip.getPointer())
            return;
        const X87::Rounder r;
        m_elapsedTime = static_cast<float>(r(static_cast<double>(time) + m_elapsedTime));   // fld time; fadd +0x18; fstp
        Transform transform_o(m_playerShip->getTransform_o2p());                             // 12 floats from ship + 0x50
        advanceThirdPersonTransform(transform_o, time, s_thirdPersonStageData.hyperspaceSpeed, s_thirdPersonStageData.hyperspaceRadianRollsPerSecond);
        m_playerShip->setTransform_o2p(transform_o);                                         // the 12 floats back, positionAndRotationChanged (+0x58)
        if (ShipController *const controller = dynamic_cast<ShipController *>(m_playerShip->getController()))
            controller->setShipDynamicsModelTransform(transform_o);
    }

    void ThirdPersonStage::draw()
    {
        if (!m_sourceCamera.getPointer() || !m_playerShip.getPointer())
            return;
        disableOtherObjectsThisFrame(m_playerShip.getPointer(), m_camera);                   // unconditional here (no bloom pass either)
        CellProperty *const cell = m_playerShip->getParentCell();
        Transform targetTransform = m_playerShip->getTransform_o2c();
        targetTransform.setPosition_p(m_camera->getTransform_o2c().getPosition_p());         // the camera keeps its position, takes the ship's orientation
        m_camera->setParentCell(cell);
        CellProperty::setPortalTransitionsEnabled(false);
        m_camera->setTransform_o2p(targetTransform);
        CellProperty::setPortalTransitionsEnabled(true);
        m_camera->setActive(true);
        clearAndRenderScene(*m_camera);
    }

    bool ThirdPersonStage::isDone() const { return s_thirdPersonStageData.thirdPersonStageTime < m_elapsedTime; }

    void ThirdPersonStage::finish() { ClientWorld::removeCamera(m_camera); }
    const char *ThirdPersonStage::getName() const { return "ThirdPersonStage"; }
}
