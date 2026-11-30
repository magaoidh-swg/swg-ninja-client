// FireTurretBinding.cpp -- see FireTurretBinding.h.
#include "FireTurretBinding.h"

#include "InstallationObject.h"
#include "Object.h"
#include "TurretObject.h"

namespace
{
    bool s_installed = false;
}

// the object part
GamePlaybackServices::TurretFireResult FireTurretBinding::fireTurret(Object &attacker, Object *defender, bool isHit, Object *&firedObject, bool &needsDefender)
{
    firedObject = 0;
    needsDefender = false;
    InstallationObject *const installation = dynamic_cast<InstallationObject *>(&attacker);
    if (!installation)
        return GamePlaybackServices::TFR_notInstallation;

    const int numberOfChildren = attacker.getNumberOfChildObjects();
    for (int i = 0; i < numberOfChildren; ++i)
    {
        TurretObject *const turret = dynamic_cast<TurretObject *>(attacker.getChildObject(i));
        if (!turret)
            continue;
        // the first turret decides: without a defender the script is aborted
        if (!defender)
        {
            needsDefender = true;
            return GamePlaybackServices::TFR_noTurret;
        }
        firedObject = const_cast<Object *>(turret->fire(defender, isHit));
        return GamePlaybackServices::TFR_fired;
    }
    return GamePlaybackServices::TFR_noTurret;
}

void FireTurretBinding::install()
{
    GamePlaybackServices::Hooks hooks = GamePlaybackServices::getHooks();
    hooks.fireTurret = &FireTurretBinding::fireTurret;
    GamePlaybackServices::setHooks(hooks);
    s_installed = true;
}

bool FireTurretBinding::isInstalled() { return s_installed; }
