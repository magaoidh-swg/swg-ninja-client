// see GameScene.h
#include "GameScene.h"

#include "CameraController.h"
#include "CameraExternals.h"
#include "ConfigClientGame.h"
#include "FreeCamera.h"
#include "InputMap.h"
#include "InputScheme.h"
#include "IoWinManager.h"
#include "Log.h"
#include "ShaderTemplateList.h"
#include "StaticShader.h"
#include "Transform.h"
#include "Vector.h"
#include "X87Precision.h"
#include "clientGraphics/Graphics.h"

#include <cmath>

namespace
{
    const int kEscapeKey = 1;   // DIK_ESCAPE: scancode of the DirectInput keyboard events (CMD_untarget is bound to it in the ground map)

    // GroundScene: setHorizontalFieldOfView(fov * 3.1415927 * 0.0055555557) evaluated on the x87
    float fieldOfViewRadians(float degrees)
    {
        const X87::Rounder r;
        return static_cast<float>(r(r(static_cast<double>(degrees) * 3.1415927f) * 0.0055555557f));
    }
}

GameScene::GameScene() : IoWin("GameScene"), m_camera(nullptr), m_controller(nullptr), m_inputMap(nullptr), m_quitRequested(false), m_open(false) {}

GameScene::~GameScene() { shutdown(); }

bool GameScene::install(int viewportWidth, int viewportHeight)
{
    m_camera = new FreeCamera();
    m_controller = new CameraController(m_camera);
    m_camera->setController(m_controller);                      // Object::setController (the camera owns the controller)
    m_camera->setMessageQueue(m_controller->getMessageQueue());  // FreeCamera +0x248 := the queue of the controller (GroundScene)

    InputScheme::install();
    m_inputMap = InputScheme::loadSchemeWithoutProfile("swg", m_controller->getMessageQueue());   // InputMap +0x0c := the controller's queue
    if (!m_inputMap)
    {
        Log::write("GameScene: the ground input map could not be loaded");
        shutdown();
        return false;
    }

    m_camera->setViewport(0, 0, viewportWidth, viewportHeight);
    m_camera->setNearPlane(ConfigClientGame::getCameraNearPlane());
    m_camera->setFarPlane(ConfigClientGame::getCameraFarPlane());
    m_camera->setHorizontalFieldOfView(fieldOfViewRadians(ConfigClientGame::getCameraFieldOfView()));
    m_camera->setPosition_w(Vector(0.0f, 2.0f, -12.0f));
    m_camera->setActive(true);

    open();   // IoWinManager::open: the scene becomes the top window and receives the events
    m_open = true;
    Log::write("GameScene: FreeCamera at (0, 2, -12), ground input map input/groundinputmap_swg.iff");
    CameraExternals::unimplemented("GameScene: the world, terrain and object renderers are not reconstructed: only the debug grid is drawn");
    return true;
}

void GameScene::shutdown()
{
    if (m_open)
    {
        close();
        m_open = false;
    }
    delete m_inputMap;
    m_inputMap = nullptr;
    if (m_camera)
    {
        delete m_camera;       // also deletes the controller and releases its queue
        m_camera = nullptr;
        m_controller = nullptr;
    }
}

IoResult GameScene::processEvent(IoEvent *event)
{
    if (m_inputMap)
    {
        m_inputMap->processEvent(event);
        if (event->type == IOET_Update)
            m_inputMap->handleRepeats(event->arg3);   // the Update event carries the elapsed time in arg3
    }
    if (event->type == IOET_KeyDown && event->arg2 == kEscapeKey)
        m_quitRequested = true;
    return IOR_Pass;
}

void GameScene::update(float elapsedTime)
{
    if (m_camera)
        m_camera->alter(elapsedTime);
}

Vector GameScene::getCameraPosition() const { return m_camera ? m_camera->getPosition_w() : Vector(); }

void GameScene::render() const
{
    if (!m_camera)
        return;
    m_camera->applyState();   // world-to-camera transform, projection matrix and viewport (Camera::applyState)
    Graphics::setStaticShader(ShaderTemplateList::get3dVertexColorZStaticShader().prepareToView(), 0);
    Graphics::setObjectToWorldTransformAndScale(Transform::identity, Vector::xyz111);

    // ground grid: 41 x 41 lines one meter apart, the two axes brighter
    const float extent = 20.0f;
    for (int i = -20; i <= 20; ++i)
    {
        const VectorArgb color = i == 0 ? VectorArgb(1.0f, 0.75f, 0.75f, 0.75f) : VectorArgb(1.0f, 0.28f, 0.30f, 0.34f);
        Graphics::drawLine(Vector(static_cast<float>(i), 0.0f, -extent), Vector(static_cast<float>(i), 0.0f, extent), color);
        Graphics::drawLine(Vector(-extent, 0.0f, static_cast<float>(i)), Vector(extent, 0.0f, static_cast<float>(i)), color);
    }
    Graphics::drawFrame(2.0f, 255);
    Graphics::drawCube(Vector(6.0f, 1.0f, 6.0f), 1.0f, VectorArgb(1.0f, 1.0f, 0.7f, 0.2f));
    Graphics::drawCube(Vector(-6.0f, 1.0f, 9.0f), 1.0f, VectorArgb(1.0f, 0.2f, 0.8f, 1.0f));
    Graphics::drawCube(Vector(0.0f, 1.0f, 14.0f), 1.0f, VectorArgb(1.0f, 0.9f, 0.3f, 0.9f));
}
