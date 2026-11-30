// HyperspaceIoWin.cpp -- see HyperspaceIoWin.h (the io window; the stages, the data and the loader are HyperspaceStages')
#include "HyperspaceIoWin.h"

#include "Appearance.h"
#include "Audio.h"
#include "ClientSpaceTerrainAppearance.h"
#include "CockpitCamera.h"
#include "CollisionCallbacks.h"
#include "Game.h"
#include "GroundScene.h"
#include "IoWinManager.h"
#include "Message.h"
#include "PlayerShipController.h"
#include "Receiver.h"
#include "ShipDynamicsModel.h"
#include "ShipObject.h"
#include "SpaceEnvironment.h"
#include "TerrainObject.h"

namespace HyperspaceIoWinNamespace
{
    bool s_playHyperspaceBeforeSceneChange = false;

    HyperspaceIoWin::Stage *getCurrentStage(const std::deque<HyperspaceIoWin::Stage *> &stages) { return stages.empty() ? nullptr : stages.front(); }
    HyperspaceIoWin::Stage *popAndGetNextStage(std::deque<HyperspaceIoWin::Stage *> &stages)
    {
        if (stages.empty())
            return nullptr;
        stages.pop_front();
        return getCurrentStage(stages);
    }

    void deactivateSpaceEnvironmentService() { HyperspaceIoWin::deactivateSpaceEnvironmentObjects(); }
}

using namespace HyperspaceIoWinNamespace;

// the callback object of the original: the IoWin is told when the scene changes
class HyperspaceIoWin::SceneChangedReceiver : public MessageDispatch::Receiver
{
public:
    explicit SceneChangedReceiver(HyperspaceIoWin &owner) : m_owner(owner) { connectToMessage("Game::SCENE_CHANGED"); }
    virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
    {
        if (message.isType("Game::SCENE_CHANGED"))
            m_owner.onSceneChanged();
    }

private:
    SceneChangedReceiver(const SceneChangedReceiver &);
    SceneChangedReceiver &operator=(const SceneChangedReceiver &);
    HyperspaceIoWin &m_owner;
};

// ---------------------------------------------------------------------------------------------------------------------------------------------
// statics

void HyperspaceIoWin::install()
{
    HyperspaceStages::services().deactivateSpaceEnvironment = &deactivateSpaceEnvironmentService;    // the stages' seam to the space terrain
    HyperspaceStages::install();                                            // InstallTimer, ExitChain "HyperspaceIoWinNamespace::remove"
}

void HyperspaceIoWin::remove()
{
    HyperspaceStages::remove();
}

bool HyperspaceIoWin::getPlayHyperspaceBeforeSceneChange() { return s_playHyperspaceBeforeSceneChange; }
void HyperspaceIoWin::setPlayHyperspaceBeforeSceneChange(bool play) { s_playHyperspaceBeforeSceneChange = play; }

void HyperspaceIoWin::deactivateSpaceEnvironmentObjects()
{
    TerrainObject *const terrainObject = TerrainObject::getInstance();
    Appearance *const appearance = terrainObject ? terrainObject->getAppearance() : nullptr;
    if (ClientSpaceTerrainAppearance *const clientSpaceTerrainAppearance = dynamic_cast<ClientSpaceTerrainAppearance *>(appearance))
        clientSpaceTerrainAppearance->getSpaceEnvironment().disableEnvironmentForHyperspace();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// HyperspaceIoWin

HyperspaceIoWin::HyperspaceIoWin(CockpitCamera *sourceCamera, ShipObject *playerShip, State state, bool testing)
    : IoWin("HyperspaceIoWin"),
      m_stages(),
      m_sourceCamera(sourceCamera),                                         // +0x34
      m_playerShip(playerShip),                                             // +0x3c
      m_currentStageToRender(nullptr),                                      // +0x44
      m_cameraModeToRestore(0),                                             // +0x48
      m_showCockpit(CockpitCamera::getShowCockpit()),
      m_fieldOfView(GroundScene::getFieldOfViewDegrees()),
      m_currentState(state),                                                // +0x54
      m_clampMovementToZoneVolume(ShipDynamicsModel::getClampMovementToZoneVolume()),
      m_sceneChangedReceiver(nullptr)
{
    if (testing)
        (void)load();
    m_sceneChangedReceiver = new SceneChangedReceiver(*this);

    if (GroundScene *const groundScene = dynamic_cast<GroundScene *>(Game::getScene()))
    {
        m_cameraModeToRestore = groundScene->getCurrentCameraIndex();
        groundScene->setCurrentCamera(GroundScene::CI_cockpit);
    }
    if (sourceCamera)
        sourceCamera->setIsInHyperspace(true);
    GroundScene::setFieldOfViewDegrees(60.0f);
    CollisionCallbacks::setIgnoreCollision(true);                           // no asteroid stops the jump
    ShipDynamicsModel::setClampMovementToZoneVolume(false);
    if (playerShip)
        if (PlayerShipController *const controller = dynamic_cast<PlayerShipController *>(playerShip->getController()))   // the controller is at +0x2c
        {
            controller->setThrottlePosition(0.0f, true);
            controller->lockInputState(true, false);
        }
    if (Audio::isInstalled())
        Audio::silenceAll();
    setPlayHyperspaceBeforeSceneChange(m_currentState == S_enter);
    if (m_currentState == S_enter)
    {
        m_stages.push_back(new HyperspaceStages::CockpitStage(sourceCamera, playerShip));     // 0x28 bytes in the original
        m_stages.push_back(new HyperspaceStages::ThirdPersonStage(sourceCamera, playerShip)); // 0x1c bytes in the original
    }
    else
        m_stages.push_back(new HyperspaceStages::CockpitLeaveStage(sourceCamera, playerShip));   // 0x28 bytes in the original
    open();
}

HyperspaceIoWin::~HyperspaceIoWin()
{
    delete m_sceneChangedReceiver;
    m_sceneChangedReceiver = nullptr;
    CollisionCallbacks::setIgnoreCollision(false);
    ShipDynamicsModel::setClampMovementToZoneVolume(m_clampMovementToZoneVolume);
    if (ShipObject *const playerShip = m_playerShip.getPointer())
        if (PlayerShipController *const controller = dynamic_cast<PlayerShipController *>(playerShip->getController()))
            controller->lockInputState(false, false);
    if (IoWinManager::installed)
        IoWinManager::queueInputReset();
    IoWinManager::discardUserInputUntilNextProcessEvents();
    GroundScene::setFieldOfViewDegrees(m_fieldOfView);
    if (GroundScene *const groundScene = dynamic_cast<GroundScene *>(Game::getScene()))
        groundScene->setCurrentCamera(m_cameraModeToRestore);
    CockpitCamera::setShowCockpit(m_showCockpit);
    if (CockpitCamera *const sourceCamera = m_sourceCamera.getPointer())
        sourceCamera->setIsInHyperspace(false);
    m_currentStageToRender = nullptr;                                       // +0x44 := 0
    // the jump fades the sound out (the scene change follows), the arrival fades it back in
    if (Audio::isInstalled())
    {
        if (m_currentState == S_enter)
            Audio::silenceAll();
        else
            Audio::beginFadeIn();
    }
    // the stages the deque still holds are not deleted by the original's deque destructor (it frees the blocks only); processEvent / onSceneChanged deleted them
    m_stages.clear();
}

IoResult HyperspaceIoWin::processEvent(IoEvent *event)
{
    Stage *stage = getCurrentStage(m_stages);
    if (!stage)
        return IOR_BlockKillMe;                                             // 6
    switch (event->type)
    {
    case IOET_WindowClose:
    case IOET_WindowKill:
        return IOR_PassKillMe;                                              // 5
    case IOET_Update:
        if (!m_currentStageToRender)
            stage->begin();                                                 // vtable +4
        if (stage->isDone())                                                // vtable +0x10
        {
            stage->finish();                                                // vtable +0x14
            delete stage;                                                   // vtable +0 (1)
            stage = popAndGetNextStage(m_stages);
            if (stage)
                stage->begin();
        }
        m_currentStageToRender = stage;                                     // +0x44
        if (!stage)
            return IOR_BlockKillMe;
        stage->alter(event->arg3);                                          // vtable +8
        return IOR_Pass;
    case IOET_Character:
    case IOET_KeyDown:
    case IOET_KeyUp:
    case IOET_JoystickMove:
    case IOET_JoystickButtonDown:
    case IOET_JoystickButtonUp:
    case IOET_JoystickPovHat:
    case IOET_JoystickSlider:
    case IOET_MouseMove:
    case IOET_MouseButtonDown:
    case IOET_MouseButtonUp:
        return IOR_Block;                                                   // 2: the input does not reach the scene during the jump
    default:
        break;
    }
    return IOR_Pass;
}

// only the current stage draws (the scene below is not drawn: the stage renders the world through its own camera)
void HyperspaceIoWin::draw() const
{
    if (m_currentStageToRender)
        m_currentStageToRender->draw();                                     // vtable +0xc
}

void HyperspaceIoWin::onSceneChanged()
{
    Stage *stage = getCurrentStage(m_stages);
    while (stage)
    {
        stage->finish();
        delete stage;
        stage = popAndGetNextStage(m_stages);
    }
    m_currentStageToRender = nullptr;
    IoWinManager::close(this);
}
