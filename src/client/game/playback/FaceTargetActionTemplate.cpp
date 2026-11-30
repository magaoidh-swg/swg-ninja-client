// FaceTargetActionTemplate.cpp -- see FaceTargetActionTemplate.h.
#include "FaceTargetActionTemplate.h"

#include "ExitChain.h"
#include "Iff.h"
#include "PlaybackScriptTemplate.h"
#include "GamePlaybackServices.h"

namespace
{
    const Tag TAG_FACE = TAG_STR("FACE");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");
    bool s_installed = false;
}

void FaceTargetActionTemplate::install()
{
    PlaybackScriptTemplate::registerActionTemplate(TAG_FACE, create);
    s_installed = true;
    ExitChain::add(remove, "FaceTargetActionTemplate", 0, false);
}

void FaceTargetActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_FACE);
}

bool FaceTargetActionTemplate::isInstalled() { return s_installed; }

PlaybackActionTemplate *FaceTargetActionTemplate::create(Iff &iff)
{
    return new FaceTargetActionTemplate(iff);
}

FaceTargetActionTemplate::FaceTargetActionTemplate(Iff &iff) : m_rotationActorIndex(-1), m_targetActorIndex(-1), m_maxRotationalSpeedVariable(TAG_NONE), m_onTargetThresholdAngleVariable(TAG_NONE), m_maxTimeToLiveVariable(TAG_NONE), m_ignoreDeadReckoningDurationVariable(TAG_STR("IDRD"))
{
    iff.enterForm(TAG_FACE);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    else if (version == TAG_0001)
        load_0001(iff);
    iff.exitForm();
}

FaceTargetActionTemplate::~FaceTargetActionTemplate() {}

PlaybackAction *FaceTargetActionTemplate::createPlaybackAction() const
{
    return GamePlaybackServices::createGameAction(GamePlaybackServices::AK_faceTarget, *this, "FaceTargetAction", 0x6fb3e0);   // original: new FaceTargetAction; here the factory creates the runtime class
}

void FaceTargetActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_rotationActorIndex = iff.read_int16();
    m_targetActorIndex = iff.read_int16();
    m_maxRotationalSpeedVariable = iff.read_uint32();
    m_onTargetThresholdAngleVariable = iff.read_uint32();
    m_maxTimeToLiveVariable = iff.read_uint32();
    iff.exitChunk();
    iff.exitForm();
}

void FaceTargetActionTemplate::load_0001(Iff &iff)
{
    iff.enterForm(TAG_0001);
    iff.enterChunk(TAG_INFO);
    m_rotationActorIndex = iff.read_int16();
    m_targetActorIndex = iff.read_int16();
    m_maxRotationalSpeedVariable = iff.read_uint32();
    m_onTargetThresholdAngleVariable = iff.read_uint32();
    m_maxTimeToLiveVariable = iff.read_uint32();
    m_ignoreDeadReckoningDurationVariable = iff.read_uint32();
    iff.exitChunk();
    iff.exitForm();
}
