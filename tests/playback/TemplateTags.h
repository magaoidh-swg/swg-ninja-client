// TemplateTags.h -- TEST-ONLY: maps a loaded action template to its .pst tag, and the stand-in for the templates of the animation controller library.
#ifndef SWG_TESTS_PLAYBACK_TEMPLATETAGS_H
#define SWG_TESTS_PLAYBACK_TEMPLATETAGS_H

#include "Iff.h"
#include "PlaybackActionTemplate.h"
#include "StopActionTemplate.h"
#include "TimerPlaybackActionTemplate.h"
#include "WatcherActionTemplate.h"

#include "AlignToHardpointActionTemplate.h"
#include "ArcTargetActionTemplate.h"
#include "ChangePostureActionTemplate.h"
#include "ChangeScaleActionTemplate.h"
#include "CloneWeaponActionTemplate.h"
#include "FaceTargetActionTemplate.h"
#include "FireProjectileActionTemplate.h"
#include "FireSetupActionTemplate.h"
#include "FireTurretActionTemplate.h"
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


namespace
{
    // stand-in for the AnimationMessageActionTemplate (animation controller library): consumes the FORM
    class ForeignTemplate : public PlaybackActionTemplate
    {
    public:
        explicit ForeignTemplate(Iff &iff, const char *tag) : m_tag(tag) { iff.enterForm(TAG_STR(tag)); iff.exitForm(); }
        virtual PlaybackAction *createPlaybackAction() const { return nullptr; }
        const char *m_tag;
    };
    PlaybackActionTemplate *createAmsg(Iff &iff) { return new ForeignTemplate(iff, "AMSG"); }

    template <class T> bool is(const PlaybackActionTemplate *t) { return dynamic_cast<const T *>(t) != nullptr; }

    const char *tagOf(const PlaybackActionTemplate *t)
    {
        if (const ForeignTemplate *f = dynamic_cast<const ForeignTemplate *>(t)) return f->m_tag;
        if (is<StopActionTemplate>(t)) return "STOP";
        if (is<TimerPlaybackActionTemplate>(t)) return "TIMR";
        if (is<WatcherActionTemplate>(t)) return "WATR";
        if (is<UseLightningActionTemplate>(t)) return "ULAT";
        if (is<ThrowSwordActionTemplate>(t)) return "THSW";
        if (is<TemporaryAttachedObjectActionTemplate>(t)) return "TOAT";
        if (is<StopTrailsActionTemplate>(t)) return "TSTP";
        if (is<StartTrailsActionTemplate>(t)) return "TSTR";
        if (is<PlaySkeletalAnimationActionTemplate>(t)) return "PSKA";
        if (is<PlayParticleSystemActionTemplate>(t)) return "PPRT";
        if (is<HomingTargetActionTemplate>(t)) return "HTAT";
        if (is<HardpointTargetActionTemplate>(t)) return "HPTA";
        if (is<GrenadeLobActionTemplate>(t)) return "GRLB";
        if (is<FireTurretActionTemplate>(t)) return "FTAT";
        if (is<FireProjectileActionTemplate>(t)) return "FIPR";
        if (is<WaitForBoltActionTemplate>(t)) return "WFBO";
        if (is<FireSetupActionTemplate>(t)) return "FISU";
        if (is<FaceTargetActionTemplate>(t)) return "FACE";
        if (is<CloneWeaponActionTemplate>(t)) return "CWAT";
        if (is<ChangeScaleActionTemplate>(t)) return "SCAL";
        if (is<ChangePostureActionTemplate>(t)) return "CPSA";
        if (is<ArcTargetActionTemplate>(t)) return "ATAT";
        if (is<AlignToHardpointActionTemplate>(t)) return "ALHP";
        return "????";
    }

}

#endif
