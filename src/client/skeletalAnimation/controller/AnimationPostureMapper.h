// AnimationPostureMapper.h -- maps the game's posture enumeration to an animation state name id (animation/posture_map.iff).
//
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLER_ANIMATIONPOSTUREMAPPER_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLER_ANIMATIONPOSTUREMAPPER_H

#include "AnimationStateNameId.h"

class Iff;

class AnimationPostureMapper
{
public:
    static void install(const char *postureMapperFile);
    static void remove();
    static bool isInstalled();
    static bool mapPosture(int postureEnumValue, AnimationStateNameId &postureStateId);
    static int  getPostureCount();
    static void load(Iff &iff);

private:
    static void load_0000(Iff &iff);
};

#endif
