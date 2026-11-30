// CombatPlaybackExternals.cpp -- default implementations of the combat playback seams (see CombatPlaybackExternals.h).
#include "CombatPlaybackExternals.h"

#include "ClientObjectExternals.h"
#include "ConfigFile.h"
#include "Fatal.h"
#include "SkeletalAppearance2.h"

#include <set>
#include <string>

namespace
{
    CombatPlaybackExternals::Config makeDefaultConfig()
    {
        CombatPlaybackExternals::Config c;
        c.disableCombatSpecialMoveEffects = true;     // getKeyBool(.., 1)
        c.playerAttackerCombatPriorityBoost = 0x32;
        c.playerDefenderCombatPriorityBoost = 0x31;
        c.logCombatPlaybackSelection = false;
        return c;
    }

    CombatPlaybackExternals::Config s_config = makeDefaultConfig();
    std::set<std::string> s_reported;
    int s_unimplementedCount = 0;

    Object *defaultGetPlayer() { return ClientObjectExternals::hooks().getPlayer ? ClientObjectExternals::hooks().getPlayer() : nullptr; }
    // dynamic_cast<SkeletalAppearance2 const *>(appearance) != NULL, against SkeletalAppearance2
    bool defaultIsSkeletalAppearance(const Appearance &appearance) { return dynamic_cast<const SkeletalAppearance2 *>(&appearance) != nullptr; }

    bool defaultGetCreatureTimedFlag(const Object &)
    {
        CombatPlaybackExternals::unimplemented("CreatureObject timed flag getter (+0x980): CreatureObject exposes no accessor; the flag reads as clear");
        return false;
    }
    void defaultStartCreatureTimedFlag(Object &)
    {
        CombatPlaybackExternals::unimplemented("CreatureObject timed flag start (+0x980 = 1, +0x984 = 6.0): not applied");
    }
    void defaultSetCreatureControllerTarget(CreatureController &, Object &)
    {
        CombatPlaybackExternals::unimplemented("CreatureController target: the controller does not learn the attack target (original)");
    }
    void defaultQueueSpecialMoveEffect(Object &, int)
    {
        CombatPlaybackExternals::unimplemented("queueSpecialMoveEffect: GameScheduler, CombatSpecialMoveVisualData and TimerObject are not reconstructed; no special move effect (original)");
    }

    CombatPlaybackExternals::Hooks makeDefaultHooks()
    {
        CombatPlaybackExternals::Hooks h = {};
        h.getPlayer = &defaultGetPlayer;
        h.isSkeletalAppearance = &defaultIsSkeletalAppearance;
        h.getCreatureTimedFlag = &defaultGetCreatureTimedFlag;
        h.startCreatureTimedFlag = &defaultStartCreatureTimedFlag;
        h.setCreatureControllerTarget = &defaultSetCreatureControllerTarget;
        h.queueSpecialMoveEffect = &defaultQueueSpecialMoveEffect;
        return h;
    }

    CombatPlaybackExternals::Hooks s_hooks = makeDefaultHooks();
}

CombatPlaybackExternals::Config &CombatPlaybackExternals::config() { return s_config; }
void CombatPlaybackExternals::resetConfig() { s_config = makeDefaultConfig(); }

void CombatPlaybackExternals::readConfig(const ConfigFile &configFile)
{
    const Config defaults = makeDefaultConfig();
    s_config.logCombatPlaybackSelection = configFile.getKeyBool("ClientGame", "logCombatPlaybackSelection", 0, defaults.logCombatPlaybackSelection);
    s_config.disableCombatSpecialMoveEffects = configFile.getKeyBool("ClientGame", "disableCombatSpecialMoveEffects", 0, defaults.disableCombatSpecialMoveEffects);
    s_config.playerAttackerCombatPriorityBoost = configFile.getKeyInt("ClientGame", "playerAttackerCombatPriorityBoost", 0, defaults.playerAttackerCombatPriorityBoost);
    s_config.playerDefenderCombatPriorityBoost = configFile.getKeyInt("ClientGame", "playerDefenderCombatPriorityBoost", 0, defaults.playerDefenderCombatPriorityBoost);
}

CombatPlaybackExternals::Hooks &CombatPlaybackExternals::hooks() { return s_hooks; }
void CombatPlaybackExternals::resetHooks() { s_hooks = makeDefaultHooks(); }

void CombatPlaybackExternals::unimplemented(const char *what)
{
    ++s_unimplementedCount;
    if (s_reported.insert(what).second)
        FoundationDebug::reportf(FoundationDebug::RF_log, "UNIMPLEMENTED: %s\n", what);
}

int CombatPlaybackExternals::getUnimplementedCount() { return s_unimplementedCount; }

void CombatPlaybackExternals::resetUnimplementedLog()
{
    s_reported.clear();
    s_unimplementedCount = 0;
}
