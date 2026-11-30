// AnimationHeldItemMapper.h -- maps the appearance template name of the item an actor holds to an animation state name id (animation/held_item_map.iff).
//
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLER_ANIMATIONHELDITEMMAPPER_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLER_ANIMATIONHELDITEMMAPPER_H

#include "AnimationStateNameId.h"
#include <string>

class Iff;

class AnimationHeldItemMapper
{
public:
    // heldItemMapperFileName may be null (empty table).  The file is read through the installed SkelIff file reader; a missing file is not an error.
    static void install(const char *heldItemMapperFileName);
    static void remove();
    static bool isInstalled();
    static bool mapHeldItem(const std::string &heldItemAppearanceTemplateName, AnimationStateNameId &heldItemStateId);
    static int  getEntryCount();
    static void load(Iff &iff);

private:
    static void load_0000(Iff &iff);
};

#endif
