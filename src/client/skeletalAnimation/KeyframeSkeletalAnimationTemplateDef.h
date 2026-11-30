// KeyframeSkeletalAnimationTemplateDef.h -- channel component flags of the .ans transform records.
#ifndef SWG_CLIENT_SKELETALANIMATION_KEYFRAMETEMPLATEDEF_H
#define SWG_CLIENT_SKELETALANIMATION_KEYFRAMETEMPLATEDEF_H

enum // channel component flags
{
    SATCCF_xRotation       = 0x01,
    SATCCF_yRotation       = 0x02,
    SATCCF_zRotation       = 0x04,
    SATCCF_rotationMask    = 0x07,

    SATCCF_xTranslation    = 0x08,
    SATCCF_yTranslation    = 0x10,
    SATCCF_zTranslation    = 0x20,
    SATCCF_translationMask = 0x38
};

#endif
