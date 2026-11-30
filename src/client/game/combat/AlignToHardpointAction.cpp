// AlignToHardpointAction.cpp -- see AlignToHardpointAction.h.
#include "AlignToHardpointAction.h"

#include "AlignToHardpointActionTemplate.h"
#include "Appearance.h"
#include "CrcStrings.h"
#include "Object.h"
#include "PlaybackScript.h"
#include "RemoteCreatureController.h"
#include "Transform.h"

#include <string>

AlignToHardpointAction::AlignToHardpointAction(const AlignToHardpointActionTemplate &actionTemplate) : PlaybackAction(&actionTemplate) {}

AlignToHardpointAction::~AlignToHardpointAction() {}

const AlignToHardpointActionTemplate &AlignToHardpointAction::getOurTemplate() const
{
    return *static_cast<const AlignToHardpointActionTemplate *>(getPlaybackActionTemplate());
}

// the mover takes the cell of the alignment actor and the transform alignmentActor->getTransform_o2c * hardpoint.  Nothing happens (and the action
// ends) when an actor, the alignment actor's appearance, the hardpoint name variable (the four letter tag text of the release build's dropped warning) or the
// hardpoint is missing.
bool AlignToHardpointAction::update(float, PlaybackScript &script)
{
    const AlignToHardpointActionTemplate &actionTemplate = getOurTemplate();
    Object *const mover = script.getActor(actionTemplate.getMoveActorIndex());
    if (!mover)
        return false;
    Object *const aligner = script.getActor(actionTemplate.getAlignmentActorIndex());
    if (!aligner)
        return false;
    const Appearance *const appearance = aligner->getAppearance();
    if (!appearance)
        return false;

    std::string hardpointName;
    if (!script.getStringVariable(actionTemplate.getAlignmentHardpointNameVariable(), hardpointName))
        return false;
    Transform hardpointTransform;
    {
        const CrcLowerString crcHardpointName(hardpointName.c_str());
        if (!appearance->findHardpoint(crcHardpointName, hardpointTransform))                 // vtable slot 14 (+0x38)
            return false;
    }
    Transform alignedTransform;
    alignedTransform.multiply(aligner->getTransform_o2c(), hardpointTransform);

    if (RemoteCreatureController *const remote = dynamic_cast<RemoteCreatureController *>(mover->getController()))
        remote->setServerTransform(aligner->getParentCell(), alignedTransform, 0.0f);
    mover->setParentCell(aligner->getParentCell());                                           // vtable slot 13 (+0x34)
    mover->setTransform_o2p(alignedTransform);                                                // 12 dwords + positionAndRotationChanged (slot 22)
    return false;
}
