// AlignmentTransformModifier.cpp -- see AlignmentTransformModifier.h.
#include "AlignmentTransformModifier.h"
#include "AnimationControllerHooks.h"
#include "Object.h"
#include "Quaternion.h"
#include <cmath>

namespace
{
    // PI times (1/180), stored as float by the static initialiser
    const float kToleranceRadians = static_cast<float>(3.1415927410125732 * static_cast<double>(0.0055555556900799274f));
}

AlignmentTransformModifier::AlignmentTransformModifier(const Vector &alignedTargetDirection_l)
    : TransformModifier(), m_alignedTargetDirection_l(alignedTargetDirection_l), m_cosAlignmentTolerance(static_cast<float>(std::cos(static_cast<double>(kToleranceRadians))))
{
}

AlignmentTransformModifier::~AlignmentTransformModifier() {}

Vector AlignmentTransformModifier::getAlignedTargetDirection_l() const { return m_alignedTargetDirection_l; }

void AlignmentTransformModifier::setAlignedTargetDirection_l(const Vector &alignedTargetDirection_l) { m_alignedTargetDirection_l = alignedTargetDirection_l; }

bool AlignmentTransformModifier::modifyTransform(float, const Skeleton &skeleton, const CrcString &, const Transform &transform_p2o, const Transform &transform_l2p,
                                                 Transform &transform_l2o)
{
    SkeletalAppearance2 *const appearance = AnimationControllerHooks::getSkeletonAppearance(skeleton);
    Object *const owner = appearance ? AnimationControllerHooks::getAppearanceOwner(*appearance) : nullptr;
    if (!owner)
        return false;

    // the current target direction (world space) in the frame of the owner: rotate_p2l by the object-to-world transform
    const Vector target_w = getCurrentTargetDirection_w();
    const float (*o2w)[4] = owner->getTransform_o2w().matrix;
    // each component is summed as (z * m[2][c] + y * m[1][c]) + x * m[0][c] (the x87 order of the original)
    Vector target_o;
    target_o.z = static_cast<float>((static_cast<double>(target_w.z) * o2w[2][2] + static_cast<double>(target_w.y) * o2w[1][2]) + static_cast<double>(target_w.x) * o2w[0][2]);
    target_o.y = static_cast<float>((static_cast<double>(target_w.z) * o2w[2][1] + static_cast<double>(target_w.y) * o2w[1][1]) + static_cast<double>(target_w.x) * o2w[0][1]);
    target_o.x = static_cast<float>((static_cast<double>(target_w.z) * o2w[2][0] + static_cast<double>(target_w.y) * o2w[1][0]) + static_cast<double>(target_w.x) * o2w[0][0]);

    // the joint transform before the correction
    transform_l2o.multiply(transform_p2o, transform_l2p);

    // the same direction in the frame of the joint
    const float (*l2o)[4] = transform_l2o.matrix;
    // machine code order
    Vector target_j;
    target_j.z = static_cast<float>((static_cast<double>(target_o.x) * l2o[0][2] + static_cast<double>(target_o.y) * l2o[1][2]) + static_cast<double>(target_o.z) * l2o[2][2]);
    target_j.y = static_cast<float>((static_cast<double>(target_o.x) * l2o[0][1] + static_cast<double>(target_o.y) * l2o[1][1]) + static_cast<double>(target_o.z) * l2o[2][1]);
    target_j.x = static_cast<float>((static_cast<double>(target_o.y) * l2o[1][0] + static_cast<double>(target_o.z) * l2o[2][0]) + static_cast<double>(target_o.x) * l2o[0][0]);

    // (y * a.y + z * a.z) + x * a.x; `fst` keeps the float copy that acos receives, `fcomp` tests the UNROUNDED sum against the
    // tolerance (C0 set -- below or unordered -- goes on to the correction)
    const Vector &aligned = m_alignedTargetDirection_l;
    const double dotUnrounded = (static_cast<double>(target_j.y) * aligned.y + static_cast<double>(target_j.z) * aligned.z) + static_cast<double>(target_j.x) * aligned.x;
    const float dot = static_cast<float>(dotUnrounded);
    if (dotUnrounded >= static_cast<double>(m_cosAlignmentTolerance))
        return false;

    // axis = aligned x current (the components of the original are the negated cross product of current x aligned)
    Vector axis;
    axis.z = target_j.y * aligned.x - target_j.x * aligned.y;
    axis.y = target_j.x * aligned.z - target_j.z * aligned.x;
    axis.x = target_j.z * aligned.y - target_j.y * aligned.z;
    const float angle = static_cast<float>(std::acos(static_cast<double>(dot)));
    const Quaternion rotation(angle, axis);
    Transform rotationTransform(Transform::IF_none);
    rotation.getTransformPreserveTranslation(&rotationTransform);
    Transform result(Transform::IF_none);
    result.multiply(transform_l2o, rotationTransform);
    transform_l2o = result;
    return true;
}
