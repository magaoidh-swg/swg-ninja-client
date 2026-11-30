// CombatVisualsInstall.h -- the integration of the combat visuals into the client start-up, frame and draw: the install calls of
// SetupClientGame::install, the per frame lightsaber collision update of GroundScene, the Bloom calls of CuiIoWin::draw, the lightsaber seams and the
// special move effect of the combat playback.
#ifndef SWG_CLIENT_GAME_COMBATVISUALS_COMBATVISUALSINSTALL_H
#define SWG_CLIENT_GAME_COMBATVISUALS_COMBATVISUALSINSTALL_H

class ConfigFile;
class Object;
class TreeFile;

namespace CombatVisualsInstall
{
    // the unconditional block, then the bindings: LightsaberExternals (blade = BeamAppearance once it is installed
    // hum = Audio::attachSound through the Object -> AudioObject adapter) and CuiIoWin::Services pre / post scene render = Bloom
    void installLightsabersAndBloom(const ConfigFile &config);

    // the game block step (the table is read through `files`), then CombatPlaybackExternals::hooks.queueSpecialMoveEffect = queueSpecialMoveEffect
    void installSpecialMoveVisuals(const TreeFile &files);

    // GroundScene, every Update event.  The original calls it unconditionally (the manager is always installed by then); this build skips it until
    // installLightsabersAndBloom ran, so a scene without SetupClientGame (tests) does not touch the uninstalled manager.
    void update(float elapsedTime);

    // GameScheduler::addCallback(setupSpecialMoveEffect, new context(target, effectId), 0.75 s)
    void queueSpecialMoveEffect(Object &target, int effectId);
    // the callback; `context` is the object allocated
    void setupSpecialMoveEffect(const void *context);
}

#endif
