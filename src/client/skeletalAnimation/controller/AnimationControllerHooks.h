// AnimationControllerHooks.h -- the seam between the animation controllers of the animation controller library and the classes of the skeletal appearance /
// object layer (SkeletalAppearance2, Skeleton, the resolver's owner ...) that other packages reconstruct.
//
//
//   getSkeletonAppearance(skeleton)  Skeleton -> its SkeletalAppearance2 (`*skeleton + 4`)
//   getAppearanceOwner(appearance)  appearance+0xc, the Object that owns the SkeletalAppearance2
//   getAppearanceTargetObject(appearance)  appearance+0xd8: the object the appearance looks at
//   getAppearanceTargetPosition_w(appearance, &p)  appearance+0xdc flag / +0xe0..0xe8 world position of a target that is not an object
//   getAppearanceAnimationResolver(appearance)  appearance+0x68, pointer to its TransformAnimationResolver
//   getAppearanceDesiredVelocity(appearance)  *(appearance+0xcc), pointer to the desired velocity Vector, used by the resolver without controllers
//   getObjectSkeletalAppearance(object)  dynamic_cast<SkeletalAppearance2 *>(object->getAppearance) (RTTI cast; the actions)
//   findAttachmentIndexByHardpoint(app, name)  SkeletalAppearance2::findAttachmentIndexByHardpoint (-1 when none)
//   hideAttachment(app, index, hide)  SkeletalAppearance2::hideAttachment (byte at attachment+0x24)
//   getAppearanceHardpointName / hasHeldItem ... are not needed by this package.
#ifndef SWG_CLIENT_SKELETALANIMATION_CONTROLLER_ANIMATIONCONTROLLERHOOKS_H
#define SWG_CLIENT_SKELETALANIMATION_CONTROLLER_ANIMATIONCONTROLLERHOOKS_H

#include "CrcStrings.h"
#include "Vector.h"

class Object;
class Skeleton;
class SkeletalAppearance2;
class TransformAnimationResolver;

namespace AnimationControllerHooks
{
    struct Hooks
    {
        SkeletalAppearance2        *(*getSkeletonAppearance)(const Skeleton &skeleton);
        Object                     *(*getAppearanceOwner)(const SkeletalAppearance2 &appearance);
        Object                     *(*getAppearanceTargetObject)(const SkeletalAppearance2 &appearance);
        bool                        (*getAppearanceTargetPosition_w)(const SkeletalAppearance2 &appearance, Vector &position_w);
        TransformAnimationResolver *(*getAppearanceAnimationResolver)(const SkeletalAppearance2 &appearance);
        const Vector               *(*getAppearanceDesiredVelocity)(const SkeletalAppearance2 &appearance);
        SkeletalAppearance2        *(*getObjectSkeletalAppearance)(Object &object);
        int                         (*findAttachmentIndexByHardpoint)(SkeletalAppearance2 &appearance, const CrcString &hardpointName);
        void                        (*hideAttachment)(SkeletalAppearance2 &appearance, int attachmentIndex, bool hide);

        Hooks()
            : getSkeletonAppearance(nullptr), getAppearanceOwner(nullptr), getAppearanceTargetObject(nullptr), getAppearanceTargetPosition_w(nullptr),
              getAppearanceAnimationResolver(nullptr), getAppearanceDesiredVelocity(nullptr), getObjectSkeletalAppearance(nullptr), findAttachmentIndexByHardpoint(nullptr),
              hideAttachment(nullptr)
        {
        }
    };

    void  setHooks(const Hooks &hooks);          // copies the table; a null member keeps the UNIMPLEMENTED fallback
    void  clearHooks();
    int   getUnimplementedCallCount();           // number of calls that fell back (test support)
    void  reportUnimplemented(const char *what, unsigned originalAddress);   // logs once per distinct text and counts the call

    // wrappers used by the controller code (fallbacks: null / false / -1)
    SkeletalAppearance2        *getSkeletonAppearance(const Skeleton &skeleton);
    Object                     *getAppearanceOwner(const SkeletalAppearance2 &appearance);
    Object                     *getAppearanceTargetObject(const SkeletalAppearance2 &appearance);
    bool                        getAppearanceTargetPosition_w(const SkeletalAppearance2 &appearance, Vector &position_w);
    TransformAnimationResolver *getAppearanceAnimationResolver(const SkeletalAppearance2 &appearance);
    const Vector               *getAppearanceDesiredVelocity(const SkeletalAppearance2 &appearance);
    SkeletalAppearance2        *getObjectSkeletalAppearance(Object &object);
    int                         findAttachmentIndexByHardpoint(SkeletalAppearance2 &appearance, const CrcString &hardpointName);
    void                        hideAttachment(SkeletalAppearance2 &appearance, int attachmentIndex, bool hide);
}

#endif
