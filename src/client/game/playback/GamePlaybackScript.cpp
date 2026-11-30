// GamePlaybackScript.cpp -- see GamePlaybackScript.h.
#include "GamePlaybackScript.h"

#include "Appearance.h"
#include "CrcStrings.h"
#include "ExitChain.h"
#include "GamePlaybackServices.h"
#include "Object.h"
#include "PlaybackScript.h"
#include "PlaybackScriptTemplate.h"
#include "PlaybackScriptTemplateList.h"
#include "PriorityPlaybackScriptManager.h"
#include "Vector.h"

#include <vector>

namespace
{
    const int cs_sitScriptPriority = 100;      // 0x64, the constant passed to createPlaybackScript

    bool s_installed = false;
    const PlaybackScriptTemplate *s_sitInChairScriptTemplate = nullptr;
    const PlaybackScriptTemplate *s_standFromChairScriptTemplate = nullptr;
    std::vector<Object *> s_actors;
}

void GamePlaybackScript::install()
{
    {
        ConstCharCrcLowerString name("playback/change_posture_align.pst");
        s_sitInChairScriptTemplate = PlaybackScriptTemplateList::fetch(name);
    }
    {
        ConstCharCrcLowerString name("playback/restore_scale.pst");
        s_standFromChairScriptTemplate = PlaybackScriptTemplateList::fetch(name);
    }
    s_installed = true;
    ExitChain::add(remove, "GamePlaybackScript", 0, false);
}

void GamePlaybackScript::remove()
{
    if (s_standFromChairScriptTemplate)
        s_standFromChairScriptTemplate->release();
    s_standFromChairScriptTemplate = nullptr;
    if (s_sitInChairScriptTemplate)
        s_sitInChairScriptTemplate->release();
    s_sitInChairScriptTemplate = nullptr;
    s_installed = false;
}

bool GamePlaybackScript::isInstalled() { return s_installed; }

// actors {creature, chair}; the creature is moved and aligned to the chair by playback/change_posture_align.pst
void GamePlaybackScript::sitCreatureOnChair(Object &creatureObject, Object &chairObject, int)
{
    if (!s_sitInChairScriptTemplate)
        return;
    s_actors.resize(2, nullptr);
    s_actors[0] = &creatureObject;
    s_actors[1] = &chairObject;
    PlaybackScript *script = s_sitInChairScriptTemplate->createPlaybackScript(cs_sitScriptPriority, s_actors);
    PriorityPlaybackScriptManager::submitPlaybackScript(script, false);
}

void GamePlaybackScript::standFromChair(Object &creatureObject)
{
    if (!s_standFromChairScriptTemplate)
        return;
    s_actors.resize(1, nullptr);
    s_actors[0] = &creatureObject;
    PlaybackScript *script = s_standFromChairScriptTemplate->createPlaybackScript(cs_sitScriptPriority, s_actors);
    PriorityPlaybackScriptManager::submitPlaybackScript(script, false);
}

// snap the rider's appearance scale to 1
void GamePlaybackScript::sitOnSaddle(Object &riderObject, Object &, const CrcString &)
{
    Appearance *appearance = riderObject.getAppearance();
    if (appearance)
        appearance->setScale(Vector::xyz111);
}

// the rider's appearance scale goes back to the CreatureObject's scale factor (uniform)
void GamePlaybackScript::standFromSaddle(Object &riderObject)
{
    Appearance *appearance = riderObject.getAppearance();
    if (!appearance)
        return;
    float scale = 0.0f;
    if (GamePlaybackServices::getCreatureScaleFactor(riderObject, scale))
        appearance->setScale(Vector(scale, scale, scale));
}
