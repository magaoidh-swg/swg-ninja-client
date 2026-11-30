// CombatFlowBindings.h -- the links of the combat flow (the combat playback, the command queue's messages, the posture changes), bound to the real classes.
//
#ifndef SWG_CLIENT_CUIGAME_COMBAT_COMBATFLOWBINDINGS_H
#define SWG_CLIENT_CUIGAME_COMBAT_COMBATFLOWBINDINGS_H

#include "StringId.h"
#include "Unicode.h"

class ConfigFile;

namespace CombatFlowBindings
{
    // binds everything above (idempotent); `config` may be NULL (the [ClientGame] keys of the playback stay on the install defaults)
    void install(const ConfigFile *config);
    // restores what install() replaced (CuiRuntime::shutdown calls it after CuiManager::remove)
    void remove();
    bool isInstalled();

    // the StringId of a locomotion / state number (an empty StringId outside the tables)
    StringId getLocomotionStringId(int locomotion);
    StringId getStateStringId(int state);
}

#endif
