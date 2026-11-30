// SetupClientGamePlayback.cpp -- see SetupClientGamePlayback.h.
#include "SetupClientGamePlayback.h"

#include "AlignToHardpointActionTemplate.h"
#include "ArcTargetActionTemplate.h"
#include "ChangePostureActionTemplate.h"
#include "ChangeScaleActionTemplate.h"
#include "CloneWeaponActionTemplate.h"
#include "FaceTargetActionTemplate.h"
#include "FireProjectileActionTemplate.h"
#include "FireSetupActionTemplate.h"
#include "FireTurretActionTemplate.h"
#include "GamePlaybackScript.h"
#include "GrenadeLobActionTemplate.h"
#include "HardpointTargetActionTemplate.h"
#include "HomingTargetActionTemplate.h"
#include "PlayParticleSystemActionTemplate.h"
#include "PlaySkeletalAnimationActionTemplate.h"
#include "StartTrailsActionTemplate.h"
#include "StopTrailsActionTemplate.h"
#include "TemporaryAttachedObjectActionTemplate.h"
#include "ThrowSwordActionTemplate.h"
#include "UseLightningActionTemplate.h"
#include "WaitForBoltActionTemplate.h"

void SetupClientGamePlayback::install(bool installGamePlaybackScript)
{
    AlignToHardpointActionTemplate::install();
    ArcTargetActionTemplate::install();
    ChangePostureActionTemplate::install();
    ChangeScaleActionTemplate::install();
    CloneWeaponActionTemplate::install();
    FaceTargetActionTemplate::install();
    FireSetupActionTemplate::install();
    WaitForBoltActionTemplate::install();
    FireProjectileActionTemplate::install();
    FireTurretActionTemplate::install();
    GrenadeLobActionTemplate::install();
    HardpointTargetActionTemplate::install();
    HomingTargetActionTemplate::install();
    PlayParticleSystemActionTemplate::install();
    PlaySkeletalAnimationActionTemplate::install();
    StartTrailsActionTemplate::install();
    StopTrailsActionTemplate::install();
    TemporaryAttachedObjectActionTemplate::install();
    ThrowSwordActionTemplate::install();
    UseLightningActionTemplate::install();
    if (installGamePlaybackScript)
        GamePlaybackScript::install();
}
