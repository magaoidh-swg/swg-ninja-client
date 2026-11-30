// ShowAttachedObjectAction.cpp -- see ShowAttachedObjectAction.h.
#include "ShowAttachedObjectAction.h"
#include "AnimationControllerHooks.h"
#include "CrcStrings.h"
#include "Object.h"
#include "PlaybackScript.h"
#include "ShowAttachedObjectActionTemplate.h"
#include <string>

void ShowAttachedObjectAction::install() {}
void ShowAttachedObjectAction::remove() {}

ShowAttachedObjectAction::ShowAttachedObjectAction(const ShowAttachedObjectActionTemplate &actionTemplate) : PlaybackAction(&actionTemplate), m_objectIsHidden(false) {}

namespace
{
    const ShowAttachedObjectActionTemplate &getOurTemplate(const PlaybackAction &action)
    {
        return *static_cast<const ShowAttachedObjectActionTemplate *>(action.getPlaybackActionTemplate());
    }

    // the actor's skeletal appearance and the index of the attachment in the hardpoint named by the script variable, -1 when anything is missing
    int findAttachment(const ShowAttachedObjectActionTemplate &actionTemplate, PlaybackScript &script, SkeletalAppearance2 *&appearance)
    {
        appearance = nullptr;
        Object *const actor = script.getActor(actionTemplate.getActorIndex());
        if (!actor)
            return -1;
        appearance = AnimationControllerHooks::getObjectSkeletalAppearance(*actor);
        if (!appearance)
            return -1;
        Tag hardpointVariable = actionTemplate.getHardpointNameVariable();
        std::string hardpointName;
        if (!script.getStringVariable(hardpointVariable, hardpointName))
            return -2;
        const TemporaryCrcString hardpoint(hardpointName.c_str(), false);
        return AnimationControllerHooks::findAttachmentIndexByHardpoint(*appearance, hardpoint);
    }
}

bool ShowAttachedObjectAction::update(float, PlaybackScript &script)
{
    const ShowAttachedObjectActionTemplate &actionTemplate = getOurTemplate(*this);
    if (!actionTemplate.isShowCommand())
    {
        SkeletalAppearance2 *appearance = nullptr;
        const int attachmentIndex = findAttachment(actionTemplate, script, appearance);
        if (attachmentIndex >= 0)
        {
            AnimationControllerHooks::hideAttachment(*appearance, attachmentIndex, true);
            m_objectIsHidden = true;
        }
    }
    else
    {
        PlaybackAction *const hideCommand = script.getAction(actionTemplate.getHideCommandThreadIndex(), actionTemplate.getHideCommandActionIndex());
        if (hideCommand)
            static_cast<ShowAttachedObjectAction *>(hideCommand)->showObject(script);
    }
    return false;
}

void ShowAttachedObjectAction::cleanup(PlaybackScript &playbackScript)
{
    if (m_objectIsHidden)
        showObject(playbackScript);
}

void ShowAttachedObjectAction::showObject(PlaybackScript &script)
{
    if (!m_objectIsHidden)
        return;
    SkeletalAppearance2 *appearance = nullptr;
    const int attachmentIndex = findAttachment(getOurTemplate(*this), script, appearance);
    if (attachmentIndex >= 0)
    {
        AnimationControllerHooks::hideAttachment(*appearance, attachmentIndex, false);
        m_objectIsHidden = false;
    }
}
