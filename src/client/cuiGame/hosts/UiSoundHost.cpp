// UiSoundHost.cpp -- the CuiSoundManager::play seams of the libraries that cannot link the CUI layer.
//
#include "ScreenHostsInternal.h"

#include "CuiSoundManager.h"
#include "CuiSounds.h"
#include "ShipObjectExternals.h"

namespace
{
    bool s_installed = false;
    void (*s_previousNegative)() = nullptr;

    void playNegativeUiSound() { CuiSoundManager::play(CuiSounds::negative()); }       // "negative": the ShipObject unit's copy of the name, initialised
}

void ScreenHostsInternal::installUiSoundHost()
{
    if (s_installed)
        return;
    ShipObjectExternals::Hooks &ship = ShipObjectExternals::hooks();
    s_previousNegative = ship.playNegativeUiSound;
    ship.playNegativeUiSound = &playNegativeUiSound;
    s_installed = true;
}

void ScreenHostsInternal::removeUiSoundHost()
{
    if (!s_installed)
        return;
    ShipObjectExternals::Hooks &ship = ShipObjectExternals::hooks();
    if (ship.playNegativeUiSound == &playNegativeUiSound)
        ship.playNegativeUiSound = s_previousNegative;
    s_previousNegative = nullptr;
    s_installed = false;
}

bool ScreenHostsInternal::isUiSoundHostInstalled() { return s_installed; }
