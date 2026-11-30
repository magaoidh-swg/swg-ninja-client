// TemporaryAttachedObjectAction.cpp -- see TemporaryAttachedObjectAction.h.
#include "TemporaryAttachedObjectAction.h"

#include "CrcStrings.h"
#include "Object.h"
#include "ObjectTemplateList.h"
#include "PlaybackScript.h"
#include "RenderWorld.h"
#include "SkeletalAppearance2.h"
#include "TemporaryAttachedObjectActionTemplate.h"

#include <string>

namespace
{
    const Tag TAG_AWPN = TAG(A, W, P, N);                  // the object variable "weapon of the attack"
    const char *const cs_holdLeftHardpointName = "hold_l";     // ConstCharCrcString, static initialiser
    const char *const cs_holdRightHardpointName = "hold_r";    // ConstCharCrcString, static initialiser
    std::string s_temporaryString;
}

TemporaryAttachedObjectAction::TemporaryAttachedObjectAction(const TemporaryAttachedObjectActionTemplate &actionTemplate)
    : PlaybackAction(&actionTemplate), m_temporaryObject()
{
}

TemporaryAttachedObjectAction::~TemporaryAttachedObjectAction() {}

const TemporaryAttachedObjectActionTemplate &TemporaryAttachedObjectAction::getOurTemplate() const
{
    return *static_cast<const TemporaryAttachedObjectActionTemplate *>(getPlaybackActionTemplate());
}

bool TemporaryAttachedObjectAction::update(float, PlaybackScript &script)
{
    const TemporaryAttachedObjectActionTemplate &actionTemplate = getOurTemplate();
    if (actionTemplate.getIsCreateCommand())
    {
        Object *const actorObject = script.getActor(actionTemplate.getActorIndex());
        if (!actorObject)
            return false;
        SkeletalAppearance2 *const appearance = dynamic_cast<SkeletalAppearance2 *>(actorObject->getAppearance());
        if (!appearance)
            return false;

        if (!script.getStringVariable(actionTemplate.getHardpointNameVariable(), s_temporaryString))
            return false;
        const CrcLowerString hardpointName(s_temporaryString.c_str());

        if (!script.getStringVariable(actionTemplate.getObjectTemplateNameVariable(), s_temporaryString))
            return false;
        Object *const attachedObject = ObjectTemplateList::createObject(s_temporaryString);
        if (!attachedObject)
            return false;

        m_temporaryObject = attachedObject;
        RenderWorld::addObjectNotifications(*attachedObject);
        appearance->attach(attachedObject, hardpointName);

        // an object in a hand is the weapon of the attack
        if (hardpointName == ConstCharCrcString(cs_holdRightHardpointName) || hardpointName == ConstCharCrcString(cs_holdLeftHardpointName))
            script.setObjectVariable(TAG_AWPN, attachedObject);
    }
    else
    {
        // the destroy command: the create command's action removes its object again
        PlaybackAction *const createCommand = script.getAction(actionTemplate.getCreateCommandThreadIndex(), actionTemplate.getCreateCommandActionIndex());
        if (TemporaryAttachedObjectAction *const createAction = dynamic_cast<TemporaryAttachedObjectAction *>(createCommand))
            createAction->destroyObject(script);
    }
    return false;
}

void TemporaryAttachedObjectAction::cleanup(PlaybackScript &script)
{
    if (m_temporaryObject.getPointer())
        destroyObject(script);
}

void TemporaryAttachedObjectAction::destroyObject(PlaybackScript &script)
{
    if (!m_temporaryObject.getPointer())
        return;
    Object *const actorObject = script.getActor(getOurTemplate().getActorIndex());
    if (!actorObject)
        return;
    SkeletalAppearance2 *const appearance = dynamic_cast<SkeletalAppearance2 *>(actorObject->getAppearance());
    if (!appearance)
        return;
    appearance->detach(m_temporaryObject.getPointer());
    m_temporaryObject->kill();                                   // vtable slot 6
    m_temporaryObject = nullptr;
}
