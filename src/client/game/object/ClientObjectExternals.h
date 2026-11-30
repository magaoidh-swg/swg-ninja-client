// ClientObjectExternals.h -- the seams between the clientGame object classes (this package) and the neighbouring packages that are NOT part of it.
//
#ifndef SWG_CLIENT_GAME_OBJECT_CLIENTOBJECTEXTERNALS_H
#define SWG_CLIENT_GAME_OBJECT_CLIENTOBJECTEXTERNALS_H

#include "ArrangementDescriptor.h"
#include "NetworkId.h"
#include "Unicode.h"
#include "SlotDescriptor.h"

#include <cstdint>
#include <string>

class ClientDataFile;
class Appearance;
class ClientObject;
class ClientSynchronizedUi;
class ContainedByProperty;
class Controller;
class Dynamics;
class Object;
class ObjectNotification;
class Property;
class SharedObjectTemplate;
class TangibleObject;
class Vector;

namespace ClientObjectExternals
{
    struct Hooks
    {
        // ---- clientGame world / game state ----------------------------------------------------------------------------------------
        // The four ClientWorld notification singletons (static objects constructed)
        // TangibleNotification (ClientObject / TangibleObject), TangibleNotTargetableNotification (StaticObject)
        // TangibleFloraNotification and IntangibleNotification (IntangibleObject / UniverseObject / waypoints).
        // Default: NULL (no notification is added).
        const ObjectNotification *(*getTangibleNotification)();
        const ObjectNotification *(*getTangibleNotTargetableNotification)();
        const ObjectNotification *(*getTangibleFloraNotification)();
        const ObjectNotification *(*getIntangibleNotification)();
        // ClientNoBuildNotification::getInstance / ClientClearCollidableFloraNotification::getInstance.  Default: NULL.
        const ObjectNotification *(*getNoBuildNotification)();
        const ObjectNotification *(*getClearFloraNotification)();
        // ClientStructureFootprintObjectNotification::getInstance (installation / building createObject).  Default: NULL.
        const ObjectNotification *(*getStructureFootprintNotification)();
        // ClientObjectTerrainModificationNotification::getInstance (ClientObject::setLayer: the object that gets a terrain modification layer).  Default: NULL.
        const ObjectNotification *(*getTerrainModificationNotification)();
        // the application is an editor / viewer tool (objects that are only visible in tools are created too).  Default: false.
        bool (*isToolApplication)();
        // Game::getPlayer.  Default: NULL (no player).
        Object *(*getPlayer)();
        // Game::getSinglePlayer.  Default: false.
        bool (*getSinglePlayer)();
        // "Game::getScene != NULL".  Default: false (the global is zero until a scene exists), which makes the ClientObject
        // constructor hand out fake network ids exactly like the original does before a scene exists.
        bool (*hasScene)();
        // NetworkIdManager::getObjectById.  Default: NULL result.
        Object *(*getObjectById)(const NetworkId &id);
        // requests a not yet known (server owned, positive id) object from the server before containment is applied.  Default: nothing.
        void (*requestUnknownObject)(const NetworkId &id);

        // ---- sharedObject properties / containers (shared-object containers package) -------------------------------------------------
        // ContainedByProperty pool + constructor (new ContainedByProperty(*this, NULL))
        Property *(*createContainedByProperty)(Object &owner);
        // ContainedByProperty::setContainedBy(NetworkId const &, bool local) (ClientObject::updateContainment); it ends in Object::containedByModified
        void (*containedBySetNetworkId)(ContainedByProperty *containedBy, const NetworkId &containerId, bool local);
        // SlottedContainmentProperty pool + constructor, addArrangement, getCurrentArrangement, setCurrentArrangement
        Property *(*createSlottedContainmentProperty)(Object &owner);
        void (*slottedContainmentAddArrangement)(Property *slottedContainment, const ArrangementDescriptor::SlotIdVector &arrangement);
        int (*slottedContainmentGetCurrentArrangement)(const Property *slottedContainment);
        void (*slottedContainmentSetCurrentArrangement)(Property *slottedContainment, int arrangement, bool local);
        // VolumeContainmentProperty pool + constructor, getVolume, setVolume
        Property *(*createVolumeContainmentProperty)(Object &owner, int volume);
        int (*volumeContainmentGetVolume)(const Property *volumeContainment);
        void (*volumeContainmentSetVolume)(Property *volumeContainment, int volume);
        // SlottedContainer constructor (slot list of SlotDescriptor::getSlots) / VolumeContainer constructor, recalculate
        Property *(*createSlottedContainer)(Object &owner, const SlotDescriptor::SlotIdVector &slots);
        Property *(*createVolumeContainer)(Object &owner, int volumeLimit);
        void (*volumeContainerRecalculate)(Property *volumeContainer);
        // virtual calls on the container property of the new container made by ClientObject::depersistContainedBy / handleContainerChangeWithWorld
        void (*containerRemoveItem)(Property *container, ClientObject &item);       // vtable slot 13 (+0x34) of the old container's property
        void (*containerAddItem)(Property *container, ClientObject &item);          // vtable slot 12 (+0x30)
        bool (*containerExposesItem)(Property *container, ClientObject &item);      // vtable slot 6 (+0x18)
        void (*cellAddItem)(Property *cellProperty, ClientObject &item);            // CellProperty::addObject (container property id == cellProperty)
        void (*slottedContainerAddItem)(Property *slottedContainer, ClientObject &item, int arrangement);
        void (*slottedContainerChangeArrangement)(Property *slottedContainer, ClientObject &item, int oldArrangement, int newArrangement);
        // CellProperty::setPortalTransitionsEnabled (ClientObject::endBaselines attaches the player to its cell with the transitions disabled)
        void (*cellSetPortalTransitionsEnabled)(bool enabled);
        // PortalProperty constructor + createAppearance
        Property *(*createPortalProperty)(Object &owner, const char *layoutFileName);
        void (*portalPropertyCreateAppearance)(Property *portalProperty);

        // ---- clientGame data / UI ---------------------------------------------------------------------------------------------------
        // SharedObjectTemplate::getClientData (+0x350) resolved to a ClientDataFile; the template package leaves the client data unresolved
        const ClientDataFile *(*getClientDataFile)(const SharedObjectTemplate &objectTemplate);
        // ClientDataFile::apply for endBaselines / StaticObject::endBaselines / the TangibleObject::alter damage level
        void (*clientDataFileApplyEndBaselines)(const ClientDataFile *clientData, ClientObject &object);
        void (*clientDataFileApplyStaticEndBaselines)(const ClientDataFile *clientData, ClientObject &object, bool flag);
        void (*clientDataFileApplyDamageLevel)(const ClientDataFile *clientData, ClientObject &object, bool onOff, float oldLevel, float newLevel);
        // dynamic_cast<ClientController *>(controller)->vtable slot 11 (+0x2c) at the end of ClientObject::endBaselines
        void (*controllerEndBaselines)(Controller *controller);
        // ClientCollisionProperty pool + constructor (derives from sharedCollision CollisionProperty): the StaticObject and
        // TangibleObject constructors add it to every object
        Property *(*createClientCollisionProperty)(Object &owner);
        // name decoration through a prose string id (CuiStringVariablesManager::process): StringId(table, key) with the object name as the first variable (%TU), the result
        // replaces the name.  TangibleObject::filterLocalizedName uses ("shared", "vehicle_destroyed_name_prose" / "vehicle_disabled_name_prose"), CreatureObject
        // filterLocalizedName ("obj_n", "corpse_name_prose").  bound by TangibleNameDecoration::install (the earlier hook took only the key and assumed "shared")
        void (*tangibleDecorateName)(const TangibleObject &object, const char *table, const char *key, Unicode::String &name);
        // RenderWorld::addObjectNotifications
        void (*renderWorldAddObjectNotifications)(Object &object);
        // SimpleDynamics-like rotating dynamics: a 0x24 byte object constructed with a rotation vector, installed with Object::setDynamics
        Dynamics *(*createRotatingDynamics)(Object &owner, float x, float y, float z);
        // "callback manager installed" (TangibleObject destructor)
        bool (*callbackManagerIsInstalled)();
        // CallbackReceiver registration of TangibleObject (the receiver at +0x288): manager singleton, add, remove
        // the CuiPreferences flag byte (initialised to 1, written by the preferences install) that enables the
        // "interesting object" disk of TangibleObject::updateInterestingObject
        bool (*showInterestingAppearance)();
        void (*callbackManagerAdd)(Object &receiverOwner);
        void (*callbackManagerRemove)(Object &receiverOwner);
        // customization data of tangible objects (CustomizationDataProperty id 0xde36cb96): template customization, appearance data string
        // application
        void (*tangibleInitializeCustomization)(Object &object, const SharedObjectTemplate &objectTemplate, Appearance *appearance);
        // returns whether the object has a CustomizationDataProperty (schedules the object for alter only then)
        bool (*tangibleApplyAppearanceData)(Object &object, const std::string &appearanceData);
        // InstallationSynchronizedUi constructor (600 bytes), installed by InstallationObject's constructor with ClientObject::setSynchronizedUi
        ClientSynchronizedUi *(*createInstallationSynchronizedUi)(ClientObject &installation);
        // ClientCommandQueue::enqueueCommand (commandCrc, targetId, params unicode string); InstallationObject / TangibleObject send commands to the server
        void (*enqueueCommand)(uint32_t commandCrc, const NetworkId &target, const Unicode::String &params);
        // ResourceContainerObject icon: ResourceTypeManager lookup + Appearance::setTexture 0x52455030
        void (*resourceContainerApplyIcon)(ClientObject &container, const NetworkId &resourceType);
        // ClientController constructor (ClientObject::createDefaultController creates it and installs it with Object::setController)
        Controller *(*createClientController)(Object &owner);
        // CuiObjectTextManager::getCurrentObjectHeadPoint_o (the smoothed head point, object space), read by the TangibleObject::alter tail that keeps the
        // interesting object disk above the head.  false = not bound: the disk is not moved
        bool (*getCurrentObjectHeadPoint_o)(const Object &object, Vector &headPoint_o);
    };

    Hooks &hooks();
    void resetHooks();
    // log "UNIMPLEMENTED: <what>" once per distinct text (never silently succeeds)
    void unimplemented(const char *what);
    bool wasUnimplementedLogged(const char *what);
}

#endif
