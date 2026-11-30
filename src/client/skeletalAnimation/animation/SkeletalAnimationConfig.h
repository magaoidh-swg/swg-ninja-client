// SkeletalAnimationConfig.h -- the configuration values and the host hooks that the animation types of this package read from the rest of the client.
//
//
// SkeletalAppearanceHooks: the ActionGeneratorSkeletalAnimation reaches into the owning SkeletalAppearance2, which belongs to another library (the skeletal appearance):
//   appearance->getAppearanceTemplate->getAlwaysPlayActionGeneratorAnimations  (byte at template+0x5e, read)
//   appearance->getAnimationResolver.playAction(actionName, animationId, animationIsAdd, nullptr)  (on the resolver at appearance+0x68)
//   Graphics::getFrameNumber
// Until the client installs the hooks (CreatureController::installSkeletalAppearanceHooks), an action generator with an appearance logs UNIMPLEMENTED and plays no action; the random number draws and the
// countdown still behave like the original.
#ifndef SWG_CLIENT_SKELETALANIMATION_SKELETALANIMATIONCONFIG_H
#define SWG_CLIENT_SKELETALANIMATION_SKELETALANIMATIONCONFIG_H

#include "CrcStrings.h"

class SkeletalAppearance2;

class SkeletalAnimationConfig
{
public:
    static int  getAnimationMaxValidReferenceCount();
    static void setAnimationMaxValidReferenceCount(int value);
    static int  getSkipActionGenerationFrameCount();
    static void setSkipActionGenerationFrameCount(int value);
    static bool getLogStringSelectorAnimation();
    static void setLogStringSelectorAnimation(bool value);
    static bool getLogActionGeneratorInfo();
    static void setLogActionGeneratorInfo(bool value);
};

struct SkeletalAppearanceHooks
{
    bool (*getAlwaysPlayActionGeneratorAnimations)(SkeletalAppearance2 *appearance);
    void (*playAction)(SkeletalAppearance2 *appearance, const CrcLowerString &actionName);
    int  (*getGraphicsFrameNumber)();

    SkeletalAppearanceHooks() : getAlwaysPlayActionGeneratorAnimations(nullptr), playAction(nullptr), getGraphicsFrameNumber(nullptr) {}

    static void install(const SkeletalAppearanceHooks &hooks);
    static void remove();
    static const SkeletalAppearanceHooks &get();
};

#endif
