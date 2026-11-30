// ControllerMessageBindings.h -- the consumers of three controller messages that ClientController::handleMessage handles itself and that no consumer was bound
// to: 0x140 weapon ranges, 0x22b object menu dirty, 0x22c object attributes dirty.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CORE_CONTROLLERMESSAGEBINDINGS_H
#define SWG_CLIENT_SWGUSERINTERFACE_CORE_CONTROLLERMESSAGEBINDINGS_H

class WeaponRangesData;

namespace ControllerMessageBindings
{
    // Idempotent; GroundHudBindings::install calls it.
    void install();
    void remove();
    bool isInstalled();
    // tests: forget the chain state after CreatureBuildingExternals::resetHooks() replaced the hooks (the handler is no longer linked)
    void resetForTests();

    // The case bodies (the tests drive them directly).
    // case 0x140: stores the ranges into the WeaponObject the message names; false when the id is invalid, unknown or not a weapon.
    bool applyWeaponRanges(const WeaponRangesData &ranges);
}

#endif
