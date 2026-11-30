// ClientObjectFactory.h -- the seam through which the Client*ObjectTemplate::createObject functions reach object classes that belong to other
// packages (creatures-buildings, ships, missions, groups, guilds, manufacture schematics, battlefield markers ...), plus the structure footprint
// part of ClientInstallationObjectTemplate::createObject.
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTOBJECTFACTORY_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTOBJECTFACTORY_H

class InstallationObject;
class Object;
class SharedObjectTemplate;

namespace ClientObjectFactory
{
    enum Kind
    {
        K_Creature,
        K_Building,
        K_BattlefieldMarker,
        K_Cell,
        K_Factory,
        K_Group,
        K_Guild,
        K_ManufactureSchematic,
        K_Mission,
        K_Player,
        K_Ship,
        K_Vehicle,
        K_Count
    };

    typedef Object *(*CreateFunction)(const SharedObjectTemplate *objectTemplate);
    typedef void (*InstallationFootprintFunction)(InstallationObject &object, const SharedObjectTemplate &objectTemplate);

    // registers (or, with NULL, removes) the create function of a kind
    void setCreateFunction(Kind kind, CreateFunction function);
    Object *create(Kind kind, const SharedObjectTemplate *objectTemplate);
    const char *getKindName(Kind kind);
    // original address of the object constructor and operator new size (documentation / tests)
    unsigned getOriginalConstructor(Kind kind);
    unsigned getOriginalObjectSize(Kind kind);

    // The second half of the installation's creation: when the template names a structure footprint the object gets the footprint notification, and when the footprint outline
    // is requested a ClientStructureFootprintObject child.  Default: the notification hook of ClientObjectExternals; the outline child object is a
    // function of another library (UNIMPLEMENTED when absent).
    void setInstallationFootprintFunction(InstallationFootprintFunction function);
    void applyInstallationStructureFootprint(InstallationObject &object, const SharedObjectTemplate &objectTemplate);

    // Called by ClientBuildingObjectTemplate::createObject after the BuildingObject constructor: the same footprint handling as the installation (notification +
    // outline child object), for any object created from a tangible template.
    void applyStructureFootprint(Object &object, const SharedObjectTemplate &objectTemplate);
    // the structure package's implementation of the above (StructureInstall::applyStructureFootprint: the lot notification and the ClientStructureFootprintObject
    // child); without one the default answers with the notification hook and logs the missing outline child as UNIMPLEMENTED
    typedef void (*StructureFootprintFunction)(Object &object, const SharedObjectTemplate &objectTemplate);
    void setStructureFootprintFunction(StructureFootprintFunction function);
}

#endif
