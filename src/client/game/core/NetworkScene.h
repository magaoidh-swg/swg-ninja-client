// NetworkScene (RTTI vtable for the MessageDispatch::Receiver sub-object at +0x10)
// NetworkScene.h
//
#ifndef SWG_CLIENT_GAME_CORE_NETWORKSCENE_H
#define SWG_CLIENT_GAME_CORE_NETWORKSCENE_H

#include "Scene.h"

#include <cstddef>
#include <cstdint>

class Object;

class NetworkScene : public Scene
{
public:
    explicit NetworkScene(const char *debugName);
    virtual ~NetworkScene();

    virtual IoResult processEvent(IoEvent *event);

    // Game::getPlayer reads this (+0x1c)
    Object *getPlayer() const { return m_player; }
    void setPlayer(Object *player) { m_player = player; }

    // one application message of the server stream (MessageDispatch::Receiver::receiveMessage -> GroundScene::receiveMessage)
    virtual void receiveMessage(const uint8_t *data, size_t size);

    bool getToggle() const { return m_toggle; }                    // +0x40
    void enableToggle();
    void setToggle(bool value);

    // forwards the camera to CuiObjectTextManager::drawObjectLabels, a class of the user interface libraries above this one; the application
    // plugs it in here.  Without it drawHud logs UNIMPLEMENTED once and draws nothing.
    typedef void (*DrawHudFunction)(Object *camera);
    static void setDrawHudFunction(DrawHudFunction function);
    static DrawHudFunction getDrawHudFunction();

protected:
    void drawHud(Object *camera) const;

    Object *m_player;       // +0x1c
    bool m_toggle;          // +0x40
    bool m_toggleEnabled;   // +0x48
};

#endif
