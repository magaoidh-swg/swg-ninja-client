// Scene (constructor, destructor, quit; RTTI vtable)
// Scene.h
//
#ifndef SWG_CLIENT_GAME_CORE_SCENE_H
#define SWG_CLIENT_GAME_CORE_SCENE_H

#include "IoWin.h"

class Scene : public IoWin
{
public:
    explicit Scene(const char *debugName) : IoWin(debugName), m_isOver(false) {}
    virtual ~Scene() {}

    virtual void quit() { m_isOver = true; }
    bool isOver() const { return m_isOver; }

protected:
    bool m_isOver;    // +0x0c
};

#endif
