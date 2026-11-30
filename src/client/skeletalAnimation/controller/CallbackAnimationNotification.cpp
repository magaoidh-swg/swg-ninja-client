// CallbackAnimationNotification.cpp -- see CallbackAnimationNotification.h.
#include "CallbackAnimationNotification.h"

// the memory block manager only
void CallbackAnimationNotification::install() {}
void CallbackAnimationNotification::remove() {}

CallbackAnimationNotification::CallbackAnimationNotification() : AnimationNotification(), m_callbacks() {}

void CallbackAnimationNotification::addCallback(Callback callback, void *context)
{
    CallbackInfo info;
    info.m_callback = callback;
    info.m_context = context;
    m_callbacks.push_back(info);
}

void CallbackAnimationNotification::removeCallback(Callback callback, void *context)
{
    if (m_callbacks.empty())
        return;
    size_t found = m_callbacks.size() - 1;      // not found: the original erases at `end`, i.e. shrinks by one element
    for (size_t i = 0; i < m_callbacks.size(); ++i)
    {
        if (m_callbacks[i].m_callback == callback && m_callbacks[i].m_context == context)
        {
            found = i;
            break;
        }
    }
    m_callbacks.erase(m_callbacks.begin() + static_cast<std::ptrdiff_t>(found));
}

void CallbackAnimationNotification::handleAnimationMessage(int channel, const CrcString &animationMessage, float elapsedTimeSinceTrigger)
{
    // index loop: a callback may add or remove callbacks
    for (size_t i = 0; i < m_callbacks.size(); ++i)
        m_callbacks[i].m_callback(m_callbacks[i].m_context, channel, animationMessage, elapsedTimeSinceTrigger);
}
