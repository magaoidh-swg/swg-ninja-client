// CloneWeaponActionTemplate.cpp -- see CloneWeaponActionTemplate.h.
#include "CloneWeaponActionTemplate.h"

#include "ExitChain.h"
#include "GamePlaybackServices.h"
#include "Iff.h"
#include "PassthroughPlaybackAction.h"
#include "PlaybackScript.h"
#include "PlaybackScriptTemplate.h"

namespace
{
    const Tag TAG_CWAT = TAG_STR("CWAT");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    bool s_installed = false;
}

void CloneWeaponActionTemplate::install()
{
    PlaybackScriptTemplate::registerActionTemplate(TAG_CWAT, create);
    s_installed = true;
    ExitChain::add(remove, "CloneWeaponActionTemplate", 0, false);
}

void CloneWeaponActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_CWAT);
}

bool CloneWeaponActionTemplate::isInstalled() { return s_installed; }

PlaybackActionTemplate *CloneWeaponActionTemplate::create(Iff &iff)
{
    return new CloneWeaponActionTemplate(iff);
}

CloneWeaponActionTemplate::CloneWeaponActionTemplate(Iff &iff) : m_actorIndex(-1), m_fallbackObjectTemplateNameVariable(TAG_NONE), m_hardpointNameVariable(TAG_NONE)
{
    iff.enterForm(TAG_CWAT);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    iff.exitForm();
}

CloneWeaponActionTemplate::~CloneWeaponActionTemplate() {}

PlaybackAction *CloneWeaponActionTemplate::createPlaybackAction() const
{
    return new PassthroughPlaybackAction(*this);
}

bool CloneWeaponActionTemplate::update(float deltaTime, PlaybackScript &script) const
{
    (void)deltaTime;
    (void)script;
    // clones the actor's weapon (object variable "CWAT" or the fallback object template) and attaches the clone to a hardpoint of the
    // actor; it needs the object/appearance classes of other libraries, so it is delegated to the GamePlaybackServices hook.
    return GamePlaybackServices::cloneWeapon(*this, script, deltaTime);
}

void CloneWeaponActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_actorIndex = iff.read_int16();
    m_fallbackObjectTemplateNameVariable = iff.read_uint32();
    m_hardpointNameVariable = iff.read_uint32();
    iff.exitChunk();
    iff.exitForm();
}
