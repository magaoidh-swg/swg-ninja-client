// RiderSpineTransformModifier.h -- the spine alignment of a rider on a mount.
//
// A skeletal animation transform modifier that keeps the rider's spine upright: an AlignmentTransformModifier (src/client/skeletalAnimation/controller, original
//   vtable: [0] deleting destructor (body: thunk -> TransformModifier vptr, the TransformModifier destructor)
//                     [1] modifyTransform (AlignmentTransformModifier)  [2] getCurrentTargetDirection_w
//   constructor: AlignmentTransformModifier::AlignmentTransformModifier(alignedTargetDirection_l), vptr
//   copies the three floats of Vector::unitY to the result.
// sizeof(RiderSpineTransformModifier) == sizeof(AlignmentTransformModifier) == 0x14.
#ifndef SWG_CLIENT_GAME_MOUNT_RIDERSPINETRANSFORMMODIFIER_H
#define SWG_CLIENT_GAME_MOUNT_RIDERSPINETRANSFORMMODIFIER_H

#include "AlignmentTransformModifier.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class RiderSpineTransformModifier : public AlignmentTransformModifier
{
public:
    explicit RiderSpineTransformModifier(const Vector &alignedTargetDirection_l);
    virtual ~RiderSpineTransformModifier();
    virtual Vector getCurrentTargetDirection_w() const;

private:
    RiderSpineTransformModifier();
    RiderSpineTransformModifier(const RiderSpineTransformModifier &);
    RiderSpineTransformModifier &operator=(const RiderSpineTransformModifier &);
};

SWG_ORIGINAL_LAYOUT(sizeof(RiderSpineTransformModifier) == 0x14, "RiderSpineTransformModifier adds no data to AlignmentTransformModifier (0x14 bytes)");

#endif
