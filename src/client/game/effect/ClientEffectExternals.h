// ClientEffectExternals.h -- the seams between the clientGame client effect system (this package) and the neighbouring packages / UI / game state
// it reaches into.
//
#ifndef SWG_CLIENT_GAME_EFFECT_CLIENTEFFECTEXTERNALS_H
#define SWG_CLIENT_GAME_EFFECT_CLIENTEFFECTEXTERNALS_H

#include "CrcString.h"
#include "Vector.h"

#include <string>

class AppearanceTemplate;
class CellProperty;
class ForceFeedbackEffectTemplate;
class Object;
class SoundTemplate;

namespace ClientEffectExternals
{
    struct Hooks
    {
        // ---- asset lists ------------------------------------------------------------------------------------------------------------
        // AppearanceTemplateList::fetch(const char *) / release.  Default: the reconstructed AppearanceTemplateList.
        const AppearanceTemplate *(*fetchAppearanceTemplate)(const char *name);
        void (*releaseAppearanceTemplate)(const AppearanceTemplate *appearanceTemplate);
        // SoundTemplateList::fetch(name, NULL, NULL) / release.  Default: the reconstructed SoundTemplateList.
        const SoundTemplate *(*fetchSoundTemplate)(const char *name);
        void (*releaseSoundTemplate)(const SoundTemplate *soundTemplate);
        // ForceFeedbackEffectTemplateList::fetch(name, true) / release.  Default: the reconstructed list.
        const ForceFeedbackEffectTemplate *(*fetchForceFeedbackTemplate)(const std::string &name);
        void (*releaseForceFeedbackTemplate)(const ForceFeedbackEffectTemplate *forceFeedbackTemplate);
        // ForceFeedbackEffectTemplate::playEffect(iterations).  Default: the reconstructed template.
        bool (*playForceFeedbackTemplate)(const ForceFeedbackEffectTemplate *forceFeedbackTemplate, int iterations);

        // ---- game state (clientGame Game / CuiPreferences) ---------------------------------------------------------------------------
        // Game::getPlayerCreature.  Default: NULL (no player).
        Object *(*getPlayerCreature)();
        // Game::getPlayerPilotedShip.  Default: NULL.
        Object *(*getPlayerPilotedShip)();
        // Game::getCamera (the Camera as an Object; the effect code dynamic_casts it to GameCamera).  Default: NULL.
        Object *(*getCamera)();
        // CuiPreferences::getScreenShake.  Default: true (the preference default).
        bool (*getScreenShake)();

        // ---- audio (clientAudio Audio::playSound / attachSound on an Object; the Object -> AudioObject adapter is src/client/game/audio) ----
        // Audio::playSound(name, position_w, cell).  Default: UNIMPLEMENTED log.
        void (*playSound)(const char *name, const Vector &position_w, const CellProperty *cell);
        // Audio::attachSound(name, object, hardpoint-or-NULL).  Default: UNIMPLEMENTED log.
        void (*attachSound)(const char *name, Object &object, const char *hardpointName);

        // ---- ClientDataFile (clientGame; bound by CombatEffectBindings) ----------------------------------------------------------------
        // dynamic_cast<ClientDataFile*>(dynamic_cast<SharedObjectTemplate*>(object->getObjectTemplate())->getClientData())->getEffectForEvent(event)
        // fills `effectName` with the effect bound to the event, or leaves it empty; returns false when the object template has no
        // ClientDataFile.  Default: UNIMPLEMENTED log, returns false.
        bool (*getEffectForEvent)(const Object &objectWithEventBinding, const CrcString &eventType, std::string &effectName);

        // ---- terrain / floor (PlayClientEffectLocMessage / PlayClientEventLocMessage handling) ------------------------------------------
        // TerrainObject::getInstance->getHeight(position, height); false when there is no terrain.  Default: UNIMPLEMENTED log, false.
        bool (*getTerrainHeight)(const Vector &position, float &height);
        // Game::isSpace: the PlayClientEffectLocMessage handler plays a world cell effect at the message position as is in a
        // space scene (no terrain lookup).  Default: UNIMPLEMENTED log, false (a ground scene).
        bool (*isSpace)();
    };

    Hooks &hooks();             // the process wide table
    void resetHooks();          // restore the defaults
    // logs "UNIMPLEMENTED: <what>" once per distinct text (and counts the call)
    void unimplemented(const char *what);
    int  getUnimplementedCount();
    void resetUnimplementedLog();
}

#endif
