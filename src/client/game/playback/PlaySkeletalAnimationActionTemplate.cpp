// PlaySkeletalAnimationActionTemplate.cpp -- see PlaySkeletalAnimationActionTemplate.h.
#include "PlaySkeletalAnimationActionTemplate.h"

#include "ExitChain.h"
#include "Iff.h"
#include "PlaybackScriptTemplate.h"
#include "GamePlaybackServices.h"
#include "UnreconstructedGameAction.h"

namespace
{
    const Tag TAG_PSKA = TAG_STR("PSKA");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");
    const Tag TAG_0002 = TAG_STR("0002");
    const Tag TAG_FTRK = TAG_STR("FTRK");
    const Tag TAG_PSTR = TAG_STR("PSTR");
    bool s_installed = false;
}

void PlaySkeletalAnimationActionTemplate::install()
{
    PlaybackScriptTemplate::registerActionTemplate(TAG_PSKA, create);
    s_installed = true;
    ExitChain::add(remove, "PlaySkeletalAnimationActionTemplate", 0, false);
}

void PlaySkeletalAnimationActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_PSKA);
}

bool PlaySkeletalAnimationActionTemplate::isInstalled() { return s_installed; }

PlaybackActionTemplate *PlaySkeletalAnimationActionTemplate::create(Iff &iff)
{
    return new PlaySkeletalAnimationActionTemplate(iff);
}

PlaySkeletalAnimationActionTemplate::PlaySkeletalAnimationActionTemplate(Iff &iff) : m_actorIndex(0), m_animationNameVariable(TAG_STR("AANM")), m_postureChangeEnabled(false), m_newServerPostureVariable(TAG_NONE), m_faceTrackingEnabled(false), m_faceTrackTargetActorIndex(-1), m_stopAnimationOnAbort(false)
{
    iff.enterForm(TAG_PSKA);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else if (version == TAG_0001)
        load_0001(iff);
    else if (version == TAG_0002)
        load_0002(iff);
    else
        iff.exitForm();   // RETAIL QUIRK: the unsupported-version path closes a form here AND again below, which also closes the enclosing
                          // THRD form; the caller then meets the next THRD as an "action" and Fatals "unknown action template type [THRD]"
    iff.exitForm();
}

PlaySkeletalAnimationActionTemplate::~PlaySkeletalAnimationActionTemplate() {}

// the remaining fields keep their constructor defaults (face tracking off, no target, stop-on-abort off)
PlaySkeletalAnimationActionTemplate::PlaySkeletalAnimationActionTemplate(int actorIndex, Tag animationNameVariable, bool postureChangeEnabled, Tag newServerPostureVariable)
    : m_actorIndex(actorIndex), m_animationNameVariable(animationNameVariable), m_postureChangeEnabled(postureChangeEnabled),
      m_newServerPostureVariable(newServerPostureVariable), m_faceTrackingEnabled(false), m_faceTrackTargetActorIndex(-1), m_stopAnimationOnAbort(false)
{
}

PlaybackAction *PlaySkeletalAnimationActionTemplate::createPlaybackAction() const
{
    return GamePlaybackServices::createGameAction(GamePlaybackServices::AK_playSkeletalAnimation, *this, "PlaySkeletalAnimationAction", 0x5f9910);   // original: new PlaySkeletalAnimationAction
}

void PlaySkeletalAnimationActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_actorIndex = iff.read_int16();
    m_animationNameVariable = iff.read_uint32();
    (void)iff.read_int16();
    iff.exitChunk();
    if (iff.enterChunk(TAG_PSTR))
    {
        m_postureChangeEnabled = true;
        m_newServerPostureVariable = iff.read_uint32();
        iff.exitChunk();
    }
    iff.exitForm();
}

void PlaySkeletalAnimationActionTemplate::load_0001(Iff &iff)
{
    iff.enterForm(TAG_0001);
    iff.enterChunk(TAG_INFO);
    m_actorIndex = iff.read_int16();
    m_animationNameVariable = iff.read_uint32();
    (void)iff.read_int16();
    iff.exitChunk();
    if (iff.enterChunk(TAG_PSTR))
    {
        m_postureChangeEnabled = true;
        m_newServerPostureVariable = iff.read_uint32();
        iff.exitChunk();
    }
    if (iff.enterChunk(TAG_FTRK))
    {
        m_faceTrackingEnabled = true;
        m_faceTrackTargetActorIndex = iff.read_int16();
        iff.exitChunk();
    }
    iff.exitForm();
}

void PlaySkeletalAnimationActionTemplate::load_0002(Iff &iff)
{
    iff.enterForm(TAG_0002);
    iff.enterChunk(TAG_INFO);
    m_actorIndex = iff.read_int16();
    m_animationNameVariable = iff.read_uint32();
    m_stopAnimationOnAbort = iff.read_int8() != 0;
    iff.exitChunk();
    if (iff.enterChunk(TAG_PSTR))
    {
        m_postureChangeEnabled = true;
        m_newServerPostureVariable = iff.read_uint32();
        iff.exitChunk();
    }
    if (iff.enterChunk(TAG_FTRK))
    {
        m_faceTrackingEnabled = true;
        m_faceTrackTargetActorIndex = iff.read_int16();
        iff.exitChunk();
    }
    iff.exitForm();
}
