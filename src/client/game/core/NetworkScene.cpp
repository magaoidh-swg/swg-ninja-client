// see NetworkScene.h
#include "NetworkScene.h"

#include "ClientWorldExternals.h"
#include "CoreDiag.h"

NetworkScene::NetworkScene(const char *debugName) : Scene(debugName), m_player(nullptr), m_toggle(false), m_toggleEnabled(false) {}

// the Receiver sub-object's disconnect from the messages and the IoWin destructor chain are the members' own destructors here
NetworkScene::~NetworkScene() {}

IoResult NetworkScene::processEvent(IoEvent *event)
{
    if (event->type == IOET_Update)
    {
        // an empty function
    }
    else if (event->type == IOET_Character && (event->arg2 == 0x4e || event->arg2 == 0x6e))
    {
        setToggle(!m_toggle);
        return IOR_Pass;
    }
    return IOR_Pass;
}

void NetworkScene::enableToggle()
{
    setToggle(m_toggle);
    m_toggleEnabled = true;
}

void NetworkScene::setToggle(bool value)
{
    if (m_toggleEnabled)
        m_toggle = value;
}

void NetworkScene::receiveMessage(const uint8_t *, size_t) {}

namespace
{
    NetworkScene::DrawHudFunction s_drawHud = nullptr;
}

void NetworkScene::setDrawHudFunction(DrawHudFunction function) { s_drawHud = function; }
NetworkScene::DrawHudFunction NetworkScene::getDrawHudFunction() { return s_drawHud; }

void NetworkScene::drawHud(Object *camera) const
{
    if (s_drawHud)
    {
        s_drawHud(camera);
        return;
    }
    CoreDiag::unimplementedOnce("NetworkScene::drawHud ->: no draw function is installed (the HUD / UI overlay of the scene is the UI package's)");
}
