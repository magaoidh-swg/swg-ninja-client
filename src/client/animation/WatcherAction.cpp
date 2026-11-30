// WatcherAction.cpp -- see WatcherAction.h.
#include "WatcherAction.h"

#include "Object.h"
#include "WatcherActionTemplate.h"

WatcherAction::WatcherAction() : PlaybackAction(nullptr), m_watcher(nullptr) {}

WatcherAction::WatcherAction(const WatcherActionTemplate &actionTemplate) : PlaybackAction(&actionTemplate), m_watcher(nullptr) {}

WatcherAction::~WatcherAction()
{
    delete m_watcher;   // `(*vtbl[0])(1)` on the watcher
}

// stall while the watched object is alive
bool WatcherAction::update(float, PlaybackScript &)
{
    return m_watcher != nullptr && m_watcher->getPointer() != nullptr;
}

void WatcherAction::setWatcherObject(Object *object)
{
    if (!m_watcher)
        m_watcher = new Watcher<Object>(object);
    else
        *m_watcher = object;
}

Object *WatcherAction::getWatcherObject() const
{
    return m_watcher ? m_watcher->getPointer() : nullptr;
}
