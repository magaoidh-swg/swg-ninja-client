// AnimationMessageAction.cpp -- see AnimationMessageAction.h.
#include "AnimationMessageAction.h"
#include "AnimationControllerHooks.h"
#include "AnimationMessageActionTemplate.h"
#include "Object.h"
#include "PlaybackScript.h"
#include "TransformAnimationController.h"
#include "TransformAnimationResolver.h"
#include <string>

AnimationMessageAction::AnimationMessageAction(const AnimationMessageActionTemplate &triggerTemplate)
    : PlaybackAction(&triggerTemplate),
      m_messageName(nullptr),
      m_animationController(nullptr),
      m_callbackId(-1),
      m_messageReceived(false),
      m_useTemplate(true),
      m_actorIndex(triggerTemplate.getActorIndex())
{
}

AnimationMessageAction::~AnimationMessageAction()
{
    m_animationController = nullptr;
    delete m_messageName;
}

void AnimationMessageAction::notifyActorAdded(PlaybackScript &playbackScript, int actorIndex)
{
    if (actorIndex != m_actorIndex)
        return;
    Object *const actor = playbackScript.getActor(actorIndex);
    if (!actor || !actor->getAppearance())
    {
        m_messageReceived = true;
        return;
    }
    SkeletalAppearance2 *const skeletalAppearance = AnimationControllerHooks::getObjectSkeletalAppearance(*actor);
    if (!skeletalAppearance)
    {
        m_messageReceived = true;
        return;
    }
    TransformAnimationResolver *const resolver = AnimationControllerHooks::getAppearanceAnimationResolver(*skeletalAppearance);
    m_animationController = resolver ? resolver->getAnimationController(0) : nullptr;
    if (!m_animationController)
    {
        m_messageReceived = true;
        return;
    }
    m_callbackId = m_animationController->addAnimationMessageListener(receiveAnimationMessageCallback, this);
}

void AnimationMessageAction::notifyRemovingActor(PlaybackScript &, int actorIndex)
{
    if (actorIndex == m_actorIndex && m_callbackId != -1)
    {
        m_animationController->removeAnimationMessageListener(m_callbackId);
        m_callbackId = -1;
    }
}

bool AnimationMessageAction::update(float, PlaybackScript &script)
{
    if (m_messageReceived)
        return false;
    if (!m_messageName)
    {
        std::string messageName;
        Tag variable = static_cast<const AnimationMessageActionTemplate *>(getPlaybackActionTemplate())->getMessageNameVariable();
        script.getStringVariable(variable, messageName);           // the result is not tested (a missing variable gives the empty name)
        m_messageName = new CrcLowerString(messageName.c_str());
    }
    return true;
}

void AnimationMessageAction::receiveAnimationMessageCallback(void *context, const CrcLowerString &animationMessageName, const TransformAnimationController *)
{
    static_cast<AnimationMessageAction *>(context)->handleAnimationMessage(animationMessageName);
}

void AnimationMessageAction::handleAnimationMessage(const CrcString &messageName)
{
    if (m_messageName && messageName == *m_messageName)       // CrcString::operator==
        m_messageReceived = true;
}
