// ClientGameAppearanceEvents.h -- the appearance event ids the creature / container code sends to an Appearance (Appearance::onEvent, vtable slot 41).
//
#ifndef SWG_CLIENT_GAME_OBJECT_CLIENTGAMEAPPEARANCEEVENTS_H
#define SWG_CLIENT_GAME_OBJECT_CLIENTGAMEAPPEARANCEEVENTS_H

#include <cstdint>

class ClientGameAppearanceEvents
{
public:
    static void install();
    static bool isInstalled();

    static uint32_t getOnEquippedEventId();
    static uint32_t getOnUnequippedEventId();
    static uint32_t getOnEquippedEnteredCombatEventId();
    static uint32_t getOnEquippedExitedCombatEventId();
    static uint32_t getOnInitializeCopyEquippedInCombatStateEventId();   // stored, no getter in the binary
};

#endif
