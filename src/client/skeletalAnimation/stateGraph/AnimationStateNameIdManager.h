// AnimationStateNameIdManager.h -- assigns AnimationStateNameId integers to state names.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_ANIMATIONSTATENAMEIDMANAGER_H
#define SWG_CLIENT_SKELETALANIMATION_STATEGRAPH_ANIMATIONSTATENAMEIDMANAGER_H

#include "AnimationStateNameId.h"
#include "CrcStrings.h"

class AnimationStateNameIdManager
{
public:
    static void install();
    static bool isInstalled();

    static AnimationStateNameId        createId(const CrcLowerString &stateName);
    static const AnimationStateNameId &getRootId();
    static const CrcLowerString       &getNameString(const AnimationStateNameId &id);

private:
    static void remove();
};

#endif
