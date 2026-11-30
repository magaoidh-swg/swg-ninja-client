// AnimationPriorityMap.h -- named animation priority groups (the "priority group" names used by proxy / masked animations map to integer priorities).
//
#ifndef SWG_CLIENT_SKELETALANIMATION_ANIMATIONPRIORITYMAP_H
#define SWG_CLIENT_SKELETALANIMATION_ANIMATIONPRIORITYMAP_H

#include "AnimationVariantsCommon.h"

class AnimationPriorityMap
{
public:
    static const int cms_defaultPriority = 0;

    static void install(const char *priorityMapFileName);                         // the file is read through the installed SkelIff file reader
    static void installFromIff(Iff &iff);                                          // the body of install after the file was opened: FORM APRM
    static void remove();                                                          // ExitChain
    static bool isInstalled();

    static int  getPriorityValue(const CrcString &priorityGroupName);
    static int  getPriorityGroupCount();
    static const CrcString &getPriorityGroupName(int index);
    static int  getPriorityGroupPriority(int index);

private:
    static void load_0000(Iff &iff);
};

#endif
