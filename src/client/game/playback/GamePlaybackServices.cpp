// GamePlaybackServices.cpp -- see GamePlaybackServices.h.
#include "GamePlaybackServices.h"

#include "Fatal.h"
#include "FireProjectileActionTemplate.h"
#include "PlaybackActionTemplate.h"
#include "UnreconstructedGameAction.h"

#include <cstdio>
#include <set>
#include <string>

namespace
{
    GamePlaybackServices::Hooks s_hooks = {};
    GamePlaybackServices::ActionFactory s_actionFactories[GamePlaybackServices::AK_count] = {};
    GamePlaybackServices::FireProjectileFactory s_fireProjectileFactory = nullptr;
    int s_unimplementedCalls = 0;
    std::set<std::string> s_reported;
}

void GamePlaybackServices::setActionFactory(ActionKind kind, ActionFactory factory) { s_actionFactories[kind] = factory; }
void GamePlaybackServices::setFireProjectileFactory(FireProjectileFactory factory) { s_fireProjectileFactory = factory; }

void GamePlaybackServices::clearActionFactories()
{
    for (int i = 0; i < AK_count; ++i)
        s_actionFactories[i] = nullptr;
    s_fireProjectileFactory = nullptr;
}

PlaybackAction *GamePlaybackServices::createGameAction(ActionKind kind, const PlaybackActionTemplate &actionTemplate, const char *className, unsigned originalConstructor)
{
    if (s_actionFactories[kind])
        return s_actionFactories[kind](actionTemplate);
    return new UnreconstructedGameAction(actionTemplate, className, originalConstructor);
}

PlaybackAction *GamePlaybackServices::createFireProjectileAction(const FireProjectileActionTemplate &actionTemplate, void *animationNotification, const char *messageName)
{
    if (s_fireProjectileFactory)
        return s_fireProjectileFactory(actionTemplate, animationNotification, messageName);
    return new UnreconstructedGameAction(actionTemplate, "FireProjectileAction", 0x5fcfc0);
}

void GamePlaybackServices::setHooks(const Hooks &hooks) { s_hooks = hooks; }
const GamePlaybackServices::Hooks &GamePlaybackServices::getHooks() { return s_hooks; }
void GamePlaybackServices::clearHooks() { s_hooks = Hooks(); }
int  GamePlaybackServices::getUnimplementedCallCount() { return s_unimplementedCalls; }

void GamePlaybackServices::reportUnimplemented(const char *what, unsigned originalAddress)
{
    ++s_unimplementedCalls;
    char text[160];
    snprintf(text, sizeof(text), "UNIMPLEMENTED %s (original 0x%x)", what, originalAddress);
    if (s_reported.insert(text).second)
        FoundationDebug::reportf(FoundationDebug::RF_log, "%s\n", text);
}

void GamePlaybackServices::stopTrails(PlaybackAction &startTrailsAction)
{
    if (s_hooks.stopTrails)
        s_hooks.stopTrails(startTrailsAction);
    else
        reportUnimplemented("GamePlaybackServices::stopTrails (StartTrailsAction::stopTrails)", 0x5a6a20);
}

bool GamePlaybackServices::setCreaturePosture(Object &object, int posture)
{
    if (s_hooks.setCreaturePosture)
        return s_hooks.setCreaturePosture(object, posture);
    reportUnimplemented("GamePlaybackServices::setCreaturePosture (CreatureObject::setPosture)", 0x4328d0);
    return false;
}

bool GamePlaybackServices::getCreatureScaleFactor(Object &object, float &scaleFactor)
{
    if (s_hooks.getCreatureScaleFactor)
        return s_hooks.getCreatureScaleFactor(object, scaleFactor);
    reportUnimplemented("GamePlaybackServices::getCreatureScaleFactor (CreatureObject::getScaleFactor)", 0x5f5030);
    return false;
}

GamePlaybackServices::TurretFireResult GamePlaybackServices::fireTurret(Object &attacker, Object *defender, bool isHit, Object *&firedObject, bool &needsDefender)
{
    if (s_hooks.fireTurret)
        return s_hooks.fireTurret(attacker, defender, isHit, firedObject, needsDefender);
    reportUnimplemented("GamePlaybackServices::fireTurret (InstallationObject / TurretObject)", 0x61d9c0);
    firedObject = nullptr;
    needsDefender = false;
    return TFR_notInstallation;
}

bool GamePlaybackServices::fireProjectile(const FireProjectileActionTemplate &actionTemplate, PlaybackScript &script, float deltaTime)
{
    if (s_hooks.fireProjectile)
        return s_hooks.fireProjectile(actionTemplate, script, deltaTime);
    reportUnimplemented("FireProjectileActionTemplate::update", 0x5fd3b0);
    return false;
}

bool GamePlaybackServices::fireSetup(const FireSetupActionTemplate &actionTemplate, PlaybackScript &script, float deltaTime)
{
    if (s_hooks.fireSetup)
        return s_hooks.fireSetup(actionTemplate, script, deltaTime);
    reportUnimplemented("FireSetupActionTemplate::update", 0x5fe580);
    return false;
}

bool GamePlaybackServices::cloneWeapon(const CloneWeaponActionTemplate &actionTemplate, PlaybackScript &script, float deltaTime)
{
    if (s_hooks.cloneWeapon)
        return s_hooks.cloneWeapon(actionTemplate, script, deltaTime);
    reportUnimplemented("CloneWeaponActionTemplate::update", 0x5ff910);
    return false;
}
