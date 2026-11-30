// FireSetupActionTemplate.cpp -- see FireSetupActionTemplate.h.
#include "FireSetupActionTemplate.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "GamePlaybackServices.h"
#include "Iff.h"
#include "PassthroughPlaybackAction.h"
#include "PlaybackScript.h"
#include "PlaybackScriptTemplate.h"

namespace
{
    const Tag TAG_FISU = TAG_STR("FISU");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0002 = TAG_STR("0002");
    bool s_installed = false;
}

void FireSetupActionTemplate::install()
{
    PlaybackScriptTemplate::registerActionTemplate(TAG_FISU, create);
    s_installed = true;
    ExitChain::add(remove, "FireSetupActionTemplate", 0, false);
}

void FireSetupActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_FISU);
}

bool FireSetupActionTemplate::isInstalled() { return s_installed; }

PlaybackActionTemplate *FireSetupActionTemplate::create(Iff &iff)
{
    return new FireSetupActionTemplate(iff);
}

FireSetupActionTemplate::FireSetupActionTemplate(Iff &iff) : m_attackerActorIndex(-1), m_defenderActorIndex(-1), m_targetMode(0), m_animationThreadIndex(-1), m_animationActionIndex(-1)
{
    iff.enterForm(TAG_FISU);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0002)
        load_0002(iff);
    else
        Fatal("FireSetupActionTemplate: unsupported version [%s].", tagToString(version).c_str());
    iff.exitForm();
}

FireSetupActionTemplate::~FireSetupActionTemplate() {}

PlaybackAction *FireSetupActionTemplate::createPlaybackAction() const
{
    return new PassthroughPlaybackAction(*this);
}

bool FireSetupActionTemplate::update(float deltaTime, PlaybackScript &script) const
{
    (void)deltaTime;
    (void)script;
    // inspects the attacker's skeletal appearance (muzzle hardpoints "muzzleN"), the weapon and the defender disposition and then
    // appends the per-shot actions (FireProjectile templates, PlaySkeletalAnimation, ...) to the running script.  It needs the
    // appearance/weapon classes of other libraries, so it is delegated to the GamePlaybackServices hook.
    return GamePlaybackServices::fireSetup(*this, script, deltaTime);
}

void FireSetupActionTemplate::load_0002(Iff &iff)
{
    iff.enterForm(TAG_0002);
    iff.enterChunk(TAG_INFO);
    m_attackerActorIndex = iff.read_int16();
    m_defenderActorIndex = iff.read_int16();
    m_targetMode = iff.read_int16();
    m_animationThreadIndex = iff.read_int16();
    m_animationActionIndex = iff.read_int16();
    iff.exitChunk();
    iff.exitForm();
}
