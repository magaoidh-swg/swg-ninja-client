// SkeletalAnimationDebugging.h -- the "focus object" of the animation debugging switches (object level debugging of the controllers).
//
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLER_SKELETALANIMATIONDEBUGGING_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLER_SKELETALANIMATIONDEBUGGING_H

class Object;

class SkeletalAnimationDebugging
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static void setFocusObject(Object *object);
    static Object *getFocusObject();
};

#endif
