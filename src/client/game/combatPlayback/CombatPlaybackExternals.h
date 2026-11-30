// CombatPlaybackExternals.h -- the seams between the client combat playback (this package) and the game / object layer / config it reaches into.
//
#ifndef SWG_CLIENT_GAME_COMBATPLAYBACK_COMBATPLAYBACKEXTERNALS_H
#define SWG_CLIENT_GAME_COMBATPLAYBACK_COMBATPLAYBACKEXTERNALS_H

class ConfigFile;
class Appearance;
class CreatureController;
class Object;

namespace CombatPlaybackExternals
{
    // [ClientGame] keys read by ConfigClientGame::install
    struct Config
    {
        bool disableCombatSpecialMoveEffects;        // getter; key disableCombatSpecialMoveEffects, default TRUE
        int  playerAttackerCombatPriorityBoost;      // getter; key playerAttackerCombatPriorityBoost, default 50 (0x32)
        int  playerDefenderCombatPriorityBoost;      // getter; key playerDefenderCombatPriorityBoost, default 49 (0x31)
        bool logCombatPlaybackSelection;             // read by the debug dump of the single script selector; the dump itself is compiled out of the retail binary
    };

    Config &config();                                // the process wide values (install defaults)
    void resetConfig();
    void readConfig(const ConfigFile &configFile);   // the [ClientGame] keys above

    struct Hooks
    {
        // Game::getPlayer.  Default: ClientObjectExternals::hooks.getPlayer (NULL until the game package installs one).
        Object *(*getPlayer)();
        // dynamic_cast<SkeletalAppearance2 *>(appearance) != NULL.  Default: the same dynamic_cast against the reconstructed SkeletalAppearance2
        // (src/client/skeletalAnimation/appearance).
        bool (*isSkeletalAppearance)(const Appearance &appearance);
        // CreatureObject: the "timed flag" at +0x980 (set for six seconds when the creature goes down) / its setter with true: start it
        // (only when it is not already running: duration 6.0, elapsed 0).  Default: UNIMPLEMENTED log, false / nothing.
        bool (*getCreatureTimedFlag)(const Object &creature);
        void (*startCreatureTimedFlag)(Object &creature);
        // CreatureController(controller, target, true) on the controller of the first actor of a started playback script: stores the target in the
        // controller (Watcher at +0x28, flag +0x2c = true) and passes it to the owner's appearance look-at modifier.  Default: UNIMPLEMENTED log.
        void (*setCreatureControllerTarget)(CreatureController &controller, Object &target);
        // ClientCombatPlaybackManagerNamespace::queueSpecialMoveEffect: GameScheduler::addCallback(setupSpecialMoveEffect, watcher + effect id
        // 0.75 s); the callback looks the visual up (CombatSpecialMoveVisualData::lookupVisualData), creates the appearance (AppearanceTemplateList
        // createAppearance), a TimerObject (time to live from the table) with RenderWorld notifications and attaches it to the target
        // Default: UNIMPLEMENTED log (GameScheduler, CombatSpecialMoveVisualData and TimerObject are not reconstructed).
        void (*queueSpecialMoveEffect)(Object &targetObject, int effectId);
    };

    Hooks &hooks();
    void resetHooks();
    void unimplemented(const char *what);            // logs "UNIMPLEMENTED: <what>" once per distinct text
    int  getUnimplementedCount();
    void resetUnimplementedLog();

    const float cs_specialMoveEffectDelay = 0.75f;
}

#endif
