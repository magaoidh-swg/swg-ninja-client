// FireTurretActionTemplate.cpp -- see FireTurretActionTemplate.h.
#include "FireTurretActionTemplate.h"

#include "ExitChain.h"
#include "GamePlaybackServices.h"
#include "Iff.h"
#include "Object.h"
#include "PassthroughPlaybackAction.h"
#include "PlaybackScript.h"
#include "PlaybackScriptTemplate.h"
#include "WatcherAction.h"

namespace
{
    const Tag TAG_FTAT = TAG_STR("FTAT");
    const Tag TAG_NONE = TAG_STR("NONE");
    const Tag TAG_INFO = TAG_STR("INFO");
    const Tag TAG_0000 = TAG_STR("0000");
    bool s_installed = false;
}

void FireTurretActionTemplate::install()
{
    PlaybackScriptTemplate::registerActionTemplate(TAG_FTAT, create);
    s_installed = true;
    ExitChain::add(remove, "FireTurretActionTemplate", 0, false);
}

void FireTurretActionTemplate::remove()
{
    s_installed = false;
    PlaybackScriptTemplate::deregisterActionTemplate(TAG_FTAT);
}

bool FireTurretActionTemplate::isInstalled() { return s_installed; }

PlaybackActionTemplate *FireTurretActionTemplate::create(Iff &iff)
{
    return new FireTurretActionTemplate(iff);
}

FireTurretActionTemplate::FireTurretActionTemplate(Iff &iff) : m_attackerActorIndex(-1), m_defenderActorIndex(-1), m_watcherThreadIndex(-1), m_watcherActionIndex(-1), m_isHitVariable(TAG_NONE)
{
    iff.enterForm(TAG_FTAT);
    const Tag version = iff.getCurrentName();
    if (version == TAG_0000)
        load_0000(iff);
    iff.exitForm();
}

FireTurretActionTemplate::~FireTurretActionTemplate() {}

PlaybackAction *FireTurretActionTemplate::createPlaybackAction() const
{
    return new PassthroughPlaybackAction(*this);
}

bool FireTurretActionTemplate::update(float deltaTime, PlaybackScript &script) const
{
    (void)deltaTime;
    (void)script;
    // the attacker actor must be an InstallationObject that owns a TurretObject child; the turret is fired at the defender
    // and the object it returns is handed to the WatcherAction at (watcherThreadIndex, watcherActionIndex).  A missing installation, turret or
    // defender aborts the whole script.  Always "finished".
    Object *attacker = script.getActor(m_attackerActorIndex);
    GamePlaybackServices::TurretFireResult result = GamePlaybackServices::TFR_notInstallation;
    Object *firedObject = nullptr;
    bool needsDefender = false;
    if (attacker)
    {
        Object *defender = script.getActor(m_defenderActorIndex);
        int isHitValue = 0;
        const bool hasIsHit = script.getIntVariable(m_isHitVariable, isHitValue);
        const bool isHit = hasIsHit && isHitValue > 0;
        result = GamePlaybackServices::fireTurret(*attacker, defender, isHit, firedObject, needsDefender);   // child scan
    }
    if (result == GamePlaybackServices::TFR_fired)
    {
        if (m_watcherThreadIndex >= 0 && m_watcherActionIndex >= 0)
        {
            PlaybackAction *watcher = script.getAction(m_watcherThreadIndex, m_watcherActionIndex);
            if (watcher)
                static_cast<WatcherAction *>(watcher)->setWatcherObject(firedObject);
        }
        return false;
    }
    script.abortPlayback();           // byte +100 := 1
    return false;
}

void FireTurretActionTemplate::load_0000(Iff &iff)
{
    iff.enterForm(TAG_0000);
    iff.enterChunk(TAG_INFO);
    m_attackerActorIndex = iff.read_int16();
    m_defenderActorIndex = iff.read_int16();
    m_watcherThreadIndex = iff.read_int16();
    m_watcherActionIndex = iff.read_int16();
    m_isHitVariable = iff.read_uint32();
    iff.exitChunk();
    iff.exitForm();
}
