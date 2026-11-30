// CuiDamageManager.h -- the damage numbers that float up from a creature (red: health, green: action, blue: mind) a moment after the damage of a frame.
#ifndef SWG_CLIENT_CUIGAME_OVERLAYS_CUIDAMAGEMANAGER_H
#define SWG_CLIENT_CUIGAME_OVERLAYS_CUIDAMAGEMANAGER_H

#include "CuiOverlayHost.h"
#include "Transceiver.h"

#include <cstdint>

struct ShipDamageMessage;
class VectorArgb;

class CuiDamageManager
{
public:
    struct Messages
    {
        struct ShipDamage
        {
            typedef ShipDamageMessage Payload;
        };
    };
    typedef MessageDispatch::Transceiver<const ShipDamageMessage &, Messages::ShipDamage> ShipDamageTransceiver;

    static void install();
    static void remove();
    static bool isInstalled();
    static void update(float deltaTime);
    static void handleShipDamage(const ShipDamageMessage &message);
    static ShipDamageTransceiver &getShipDamageTransceiver();

    // the colour of a damage number: the attribute with the most damage decides (health >= action >= mind on ties), the others blend in by their ratio
    static void findHamColor(float argb[4], int health, int action, int mind);
    // "-<damage>" floating over the object for 3 seconds
    static void displayDamage(CuiOverlay::ObjectHandle object, int damage, const float argb[4]);

    // the two listeners, public for the tests; install connects them to the DamageTaken transceivers of CreatureObject / TangibleObject
    static void onCreatureDamageTaken(CuiOverlay::ObjectHandle creature, const int damageOfFrame[3]);
    static void onTangibleDamageTaken(CuiOverlay::ObjectHandle tangible, int damage);

    static size_t getDeferredCount();                           // the DeferredDamage list
};

#endif
