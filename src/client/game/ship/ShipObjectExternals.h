// ShipObjectExternals.h -- the seams between the ship object classes (ShipObject, ShipObjectAttachments, ShipObjectEffects, ShipObjectDestruction,
// DynamicDebrisObject) and the neighbouring packages that are NOT part of this package (ship controllers and cameras, space managers, the
// user interface, ClientDataFile, the particle / mesh splitting layer, the audio and command queue facades).
#ifndef SWG_CLIENT_GAME_SHIP_SHIPOBJECTEXTERNALS_H
#define SWG_CLIENT_GAME_SHIP_SHIPOBJECTEXTERNALS_H

#include "NetworkId.h"
#include "Plane.h"
#include "Transform.h"
#include "Unicode.h"
#include "Vector.h"

#include <cstdint>
#include <string>
#include <vector>

class ClientObject;
class CellProperty;
class Controller;
class CreatureObject;
class CustomizationData;
class Object;
class ShipObject;
class TangibleObject;

namespace ShipObjectExternals
{
    // Every pointer is ALWAYS non-null: ShipObjectExternals.cpp installs a default that logs "UNIMPLEMENTED: <what>" once and returns the most
    // conservative result (false / 0 / -1 / no controller).  The owning package replaces it with the real function; tests install instrumented fakes.
    struct Hooks
    {
        // ship controllers (ShipController / RemoteShipController / PlayerShipController)
        Controller *(*createRemoteShipController)(ShipObject &ship);                            // RemoteShipController ctor (operator new 0x84)
        Controller *(*createPlayerShipController)(ShipObject &ship);                            // PlayerShipController ctor (operator new 0xe0)
        Controller *(*createPlayerShipTurretController)(Object &turret);                        // PlayerShipTurretController ctor (operator new 0x1c)
        float (*controllerGetCurrentSpeed)(const Controller &controller);                       // ShipController vtable +0x30
        bool (*controllerGetVelocity_p)(const Controller &controller, Vector &velocity);
        bool (*controllerGetServerPredictedTransform_o2w)(const Controller &controller, Transform &transform);
        bool (*controllerGetServerTransform_p)(const Controller &controller, Transform &transform);              // RemoteShipController server transform
        void (*controllerSetLookAtTarget)(Controller &controller, const NetworkId &target);
        void (*controllerSetLookAtTargetSlot)(Controller &controller, int slot);
        void (*controllerEnterByHyperspace)(Controller &controller);
        void (*controllerLeaveByHyperspace)(Controller &controller);
        void (*controllerSetAuthoritative)(Controller &controller, bool authoritative);         // Controller vtable +0x1c
        bool (*controllerIsRemoteShipController)(const Controller &controller);                 // dynamic_cast<RemoteShipController *>
        bool (*controllerIsShipController)(const Controller &controller);                       // dynamic_cast<ShipController *>
        bool (*controllerIsPlayerShipController)(const Controller &controller);                 // dynamic_cast<PlayerShipController *>
        bool (*playerShipControllerIsInputStateLocked)(const Controller &controller);           // PlayerShipController input lock
        void (*controllerSetShipDynamicsModelTransform)(Controller &controller, const Transform &transform);   // snaps the dynamics model

        // ---- game / player ----------------------------------------------------------------------------------------------------------------------------
        void (*setPlayerCollision)(Object &ship, bool isPlayer);                                // CollisionProperty::setPlayer (+0x7a)
        void (*updateWeaponGroups)();                                                           // ShipWeaponGroupManager::updateWeaponGroups
        int (*getCurrentWeaponGroup)(int groupType);
        int (*getWeaponIndexFromCurrentGroup)(int groupType);
        int (*getMissileTypeIdFromCurrentGroup)();
        void (*resetWeaponGroupDefaultsForShip)(const NetworkId &shipId);
        void (*setCurrentCamera)(int cameraId);                                                 // GroundScene::setCurrentCamera
        void (*flyByCameraSetShip)(const ShipObject &ship);

        // ---- audio / user interface ---------------------------------------------------------------------------------------------------------------
        void (*playSound)(const char *soundPath);                                               // Audio::playSound
        void (*sendSystemMessage)(const Unicode::String &text);                                 // CuiSystemMessageManager::sendFakeSystemMessage
        void (*playNegativeUiSound)();                                                          // CuiSoundManager::play(CuiSounds::negative)
        void (*playDisableEffect)(ShipObject &ship, int chassisSlot);                           // ShipComponentPowerEffectsManagerClient
        void (*playEnableEffect)(ShipObject &ship, int chassisSlot);
        void (*nebulaPlayerEnter)(int nebulaId);                                                // NebulaManagerClient::handlePlayerEnter
        void (*nebulaPlayerExit)(int nebulaId);
        void (*attachZoneMapObject)(ShipObject &ship, CellProperty &cell, const Transform &hardpoint_o, float direction);   // ZoneMapObject

        // ---- client data file (ClientDataFile: appearance data, damage / on-off / destruction effects) ------------------------------------------------
        bool (*hasClientDataFile)(const ClientObject &object);                                  // ClientObject::getClientData != NULL
        void (*clientDataFileApply)(TangibleObject &object);
        void (*clientDataFileApplyDamage)(TangibleObject &object, bool onOff, float oldDamageLevel, float newDamageLevel);
        void (*clientDataFileApplyOnOff)(TangibleObject &object, bool onOff);
        void (*clientDataFileApplyGlows)(TangibleObject &object, bool fadeIn);
        bool (*clientDataFileProcessBreakpoints)(const ClientObject &object, float severity, std::vector<Plane> &planes);
        void (*clientDataFilePlayDestructionEffect)(ClientObject &object);
        bool (*clientDataFileHasDestructionSequence)(const ClientObject &object);

        // ---- the rest of the ship world (stations, interior layout, render world) --------------------------------------------------------------------
        void (*shipStationRemove)(ShipObject &ship);
        void (*shipStationRegister)(ShipObject &ship);
        void (*applyInteriorLayout)(ShipObject &ship);                                          // ClientShipObjectTemplate::applyInteriorLayout
        void (*addRenderWorldNotifications)(Object &object);                                    // RenderWorld::addObjectNotifications
        void (*shipWeaponBarrelFired)(Object &weaponObject);                                    // ShipWeaponBarrelDynamics recoil over the object tree

        // ---- missiles (MissileManager) ------------------------------------------------------------------------------------------------------------
        float (*missileGetAcquisitionTime)(int missileTypeId);
        float (*missileGetAcquisitionAngleDegrees)(int missileTypeId);
        float (*missileGetTimeToLive)(int missileTypeId);
        float (*missileGetRange)(int missileTypeId);
        float (*missileGetSpeed)(int missileTypeId);

        // ---- projectiles / destruction --------------------------------------------------------------------------------------------------------------
        void (*createClientProjectile)(ShipObject &ship, int weaponIndex, int projectileIndex, float speed, float timeToLive);
        float (*getShipDebrisLifespan)();                                                       // CuiPreferences ship debris lifespan seconds
        int (*getShipDestroyDetailBias)();                                                      // CuiPreferences detail bias
        int (*getCapshipDestroyDetailBias)();                                                   // CuiPreferences::getCapshipDestroyDetailBias (read by
                                                                                                // ShipObjectDestruction's cut; default 1, the preference's default)
        // Creates a ShipObjectDestruction (0xf0 bytes) with the ship and the severity: the timed destruction sequence of a ship with a
        // destruction sequence in its client data file.  Returns true when a sequence was started (it cuts the ship itself).
        bool (*startDestructionSequence)(ShipObject &ship, float severity);
        // DynamicMeshAppearance splitting of one object along the planes into DynamicDebrisObject pieces; true when split
        bool (*splitObjectIntoDebris)(const ShipObject &ship, Object &object, const std::vector<Plane> &planes, std::vector<Object *> *debris);
    };

    Hooks &hooks();
    void resetHooks();

    // logs "UNIMPLEMENTED: <what>" once per distinct text
    void unimplemented(const char *what);
}

#endif
