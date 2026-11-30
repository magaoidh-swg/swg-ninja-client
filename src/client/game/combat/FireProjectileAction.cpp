// FireProjectileAction.cpp -- see FireProjectileAction.h.
#include "FireProjectileAction.h"

#include "AnimationNotification.h"
#include "CallbackAnimationNotification.h"
#include "FireProjectileActionTemplate.h"
#include "PlaybackScript.h"

FireProjectileAction::FireProjectileAction(const FireProjectileActionTemplate &actionTemplate, CallbackAnimationNotification *notification, const char *animationMessageName)
    : PlaybackAction(&actionTemplate), m_notification(notification), m_messageName(animationMessageName, true), m_messageReceived(false), m_elapsedTimeSinceMessage(0.0f)
{
    m_notification->fetch();
    m_notification->addCallback(&FireProjectileAction::animationMessageCallback, this);
}

FireProjectileAction::~FireProjectileAction()
{
    stopListening();
}

void FireProjectileAction::stopListening()
{
    if (m_notification)
    {
        m_notification->removeCallback(&FireProjectileAction::animationMessageCallback, this);
        m_notification->release();
        m_notification = nullptr;
    }
}

void FireProjectileAction::animationMessageCallback(void *context, int channel, const CrcString &animationMessage, float elapsedTimeSinceTrigger)
{
    static_cast<FireProjectileAction *>(context)->handleAnimationMessage(channel, animationMessage, elapsedTimeSinceTrigger);
}

// only the primary channel's message with this action's name fires it
void FireProjectileAction::handleAnimationMessage(int channel, const CrcString &animationMessage, float elapsedTimeSinceTrigger)
{
    if (channel == 0 && animationMessage == m_messageName)
    {
        m_messageReceived = true;
        m_elapsedTimeSinceMessage = elapsedTimeSinceTrigger;
    }
}

// waits for the message, then the template's update fires with the time that passed since the message was signalled; a script whose animation is done ends the action
bool FireProjectileAction::update(float, PlaybackScript &script)
{
    if (!m_notification)
        return false;
    if (m_messageReceived)
        return getPlaybackActionTemplate()->update(m_elapsedTimeSinceMessage, script);      // vtable slot 1 of the template
    return !m_notification->isAnimationDone(0);
}
