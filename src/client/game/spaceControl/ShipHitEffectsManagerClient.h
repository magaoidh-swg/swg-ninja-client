// ShipHitEffectsManagerClient.h -- the client effects and sounds played when the server reports a hit on a ship (CM_spaceShipHit 0x432).
//
//
// The hit events (second index of the effect table): 0..2 hitLight / hitMedium / hitHeavy (the damage range the new integrity is in), 3..5 hitEvent* (the hit crossed
// the 0.66 / 0.33 / 0.0 partition).  The hit types: 0 shield, 1 armor, 2 component, 3 chassis.
#ifndef SWG_CLIENT_GAME_SPACECONTROL_SHIPHITEFFECTSMANAGERCLIENT_H
#define SWG_CLIENT_GAME_SPACECONTROL_SHIPHITEFFECTSMANAGERCLIENT_H

#include "Vector.h"

#include <string>

class ClientEffectTemplate;
class MessageQueueShipHit;
class Object;
class ShipObject;
class SoundTemplate;

namespace ShipHitEffects
{
    enum HitType { HT_shield, HT_armor, HT_component, HT_chassis, HT_numTypes };
    enum HitEvent { HE_hitLight, HE_hitMedium, HE_hitHeavy, HE_hitEventLight, HE_hitEventMedium, HE_hitEventHeavy, HE_numTypes };
}

class ShipHitEffectsManagerClient
{
public:
    static void install();
    static void remove();
    static bool isInstalled();

    static void handleShipHit(ShipObject &ship, const MessageQueueShipHit &message);

    // the index of the first partition threshold (0.66, 0.33, 0.0) that f is above; -1 for f <= 0
    static int getIntegrityPartition(float f);
    // the point of the ship's appearance a shot along -up_o hits (the zero vector when nothing is hit)
    static Vector findPlayPoint_o(Object &object, const Vector &up_o);
    // the hit sound of the ship's chassis for the hit type, falling back to the group "" (NULL when there is none)
    static const SoundTemplate *findSoundTemplateForShip(const ShipObject &ship, int hitType);

    // the tables (tests)
    static const ClientEffectTemplate *getEffectTemplate(int hitType, int hitEvent);
    static const SoundTemplate *getSoundTemplate(const std::string &group, int hitType);
    static int getSoundGroupCount();

private:
    ShipHitEffectsManagerClient();
};

#endif
