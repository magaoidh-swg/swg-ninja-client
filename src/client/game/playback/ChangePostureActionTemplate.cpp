// ChangePostureActionTemplate.cpp -- see ChangePostureActionTemplate.h.
#include "ChangePostureActionTemplate.h"

#include "ExitChain.h"
#include "GamePlaybackServices.h"
#include "Iff.h"
#include "Object.h"
#include "PassthroughPlaybackAction.h"
#include "PlaybackScript.h"
#include "PlaybackScriptTemplate.h"

namespace
{
    const Tag TAG_CPSA = TAG_STR("CPSA");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    bool s_installed = false;
}

void ChangePostureActionTemplate::install()
{
    PlaybackScriptTemplate::registerActionTemplate(TAG_CPSA, create);
    s_installed = true;
    ExitChain::add(remove, "ChangePostureActionTemplate", 0, false);
}

void ChangePostureActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_CPSA);
}

bool ChangePostureActionTemplate::isInstalled() { return s_installed; }

PlaybackActionTemplate *ChangePostureActionTemplate::create(Iff &iff)
{
    return new ChangePostureActionTemplate(iff);
}

ChangePostureActionTemplate::ChangePostureActionTemplate(Iff &iff) : m_actorIndex(0), m_destinationPostureVariable(TAG_NONE)
{
    iff.enterForm(TAG_CPSA);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    iff.exitForm();
}

ChangePostureActionTemplate::~ChangePostureActionTemplate() {}

PlaybackAction *ChangePostureActionTemplate::createPlaybackAction() const
{
    return new PassthroughPlaybackAction(*this);
}

bool ChangePostureActionTemplate::update(float deltaTime, PlaybackScript &script) const
{
    (void)deltaTime;
    (void)script;
    // dynamic_cast<CreatureObject*>(script.getActor(actorIndex)); if it is a creature and the posture variable is >= 0 the
    // creature's posture is set.  Always "finished".
    Object *actor = script.getActor(getActorIndex());
    if (actor)
    {
        const int posture = getDestinationPosture(script);
        if (posture >= 0)
            GamePlaybackServices::setCreaturePosture(*actor, posture);   // after the CreatureObject check
    }
    return false;
}

int ChangePostureActionTemplate::getDestinationPosture(const PlaybackScript &script) const
{
    int posture = 0;
    script.getIntVariable(m_destinationPostureVariable, posture);
    return posture;
}

void ChangePostureActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_actorIndex = iff.read_int16();
    m_destinationPostureVariable = iff.read_uint32();
    iff.exitChunk();
    iff.exitForm();
}
