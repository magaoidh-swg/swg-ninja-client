// ClientGameAppearanceEvents.cpp -- see ClientGameAppearanceEvents.h.
#include "ClientGameAppearanceEvents.h"

namespace
{
    bool s_installed = false;
    uint32_t s_onEquipped = 0;
    uint32_t s_onUnequipped = 0;
    uint32_t s_onEquippedEnteredCombat = 0;
    uint32_t s_onEquippedExitedCombat = 0;
    uint32_t s_onInitializeCopy = 0;
}

// the immediate operands of the five stores
void ClientGameAppearanceEvents::install()
{
    s_onEquipped = 0x6a99519fu;
    s_onUnequipped = 0x4ce8be8fu;
    s_onEquippedEnteredCombat = 0xbaf0c56au;
    s_onEquippedExitedCombat = 0xea2a5691u;
    s_onInitializeCopy = 0x3f1d01cbu;
    s_installed = true;
}

bool ClientGameAppearanceEvents::isInstalled() { return s_installed; }
uint32_t ClientGameAppearanceEvents::getOnEquippedEventId() { return s_onEquipped; }
uint32_t ClientGameAppearanceEvents::getOnUnequippedEventId() { return s_onUnequipped; }
uint32_t ClientGameAppearanceEvents::getOnEquippedEnteredCombatEventId() { return s_onEquippedEnteredCombat; }
uint32_t ClientGameAppearanceEvents::getOnEquippedExitedCombatEventId() { return s_onEquippedExitedCombat; }
uint32_t ClientGameAppearanceEvents::getOnInitializeCopyEquippedInCombatStateEventId() { return s_onInitializeCopy; }
