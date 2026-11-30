// ClientObjectFactory.cpp -- see ClientObjectFactory.h.
#include "ClientObjectFactory.h"

#include "ClientObjectExternals.h"
#include "InstallationObject.h"
#include "ObjectExternals.h"
#include "SharedInstallationObjectTemplate.h"
#include "SharedObjectTemplate.h"
#include "SharedTangibleObjectTemplate.h"

#include <cstdio>
#include <string>

namespace
{
    struct KindInfo
    {
        const char *name;
        unsigned objectSize;   // operator new size in the template's createObject
        unsigned constructor;  // object constructor address
        ClientObjectFactory::CreateFunction create;
    };

    // createObject virtuals: Creature, Building, BattlefieldMarker, Cell, Factory, Group
    // Guild, ManufactureSchematic, Mission, Player, Ship, Vehicle
    KindInfo s_kinds[ClientObjectFactory::K_Count] = {
        {"CreatureObject", 0x9b8, 0x42ecf0, 0},
        {"BuildingObject", 0x3c8, 0x70dbb0, 0},
        {"BattlefieldMarkerObject", 0x3c8, 0x70e140, 0},
        {"CellObject", 0x2b0, 0x6e58a0, 0},
        {"FactoryObject", 0x3c8, 0x70d940, 0},
        {"GroupObject", 0x390, 0x67afc0, 0},
        {"GuildObject", 0x2c0, 0x70b5f0, 0},
        {"ManufactureSchematicObject", 0x3c0, 0x701500, 0},
        {"MissionObject", 0x520, 0x6c34b0, 0},
        {"PlayerObject", 0x6c0, 0x65b800, 0},
        {"ShipObject", 0xdb8, 0x536670, 0},
        {"VehicleObject", 0x3c8, 0x709ee0, 0},
    };

    ClientObjectFactory::InstallationFootprintFunction s_footprintFunction = 0;
    ClientObjectFactory::StructureFootprintFunction s_structureFootprintFunction = 0;
}

void ClientObjectFactory::setCreateFunction(Kind kind, CreateFunction function)
{
    if (kind >= 0 && kind < K_Count)
        s_kinds[kind].create = function;
}

Object *ClientObjectFactory::create(Kind kind, const SharedObjectTemplate *objectTemplate)
{
    if (kind < 0 || kind >= K_Count)
        return 0;
    if (s_kinds[kind].create)
        return s_kinds[kind].create(objectTemplate);
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "%x", s_kinds[kind].constructor);
    std::string text = "createObject of ";
    text += s_kinds[kind].name;
    text += " (ctor 0x";
    text += buffer;
    text += "): the object class belongs to another part of the client, no create function registered";
    ObjectExternals::unimplemented(text.c_str());
    return 0;
}

const char *ClientObjectFactory::getKindName(Kind kind) { return (kind >= 0 && kind < K_Count) ? s_kinds[kind].name : "?"; }
unsigned ClientObjectFactory::getOriginalConstructor(Kind kind) { return (kind >= 0 && kind < K_Count) ? s_kinds[kind].constructor : 0; }
unsigned ClientObjectFactory::getOriginalObjectSize(Kind kind) { return (kind >= 0 && kind < K_Count) ? s_kinds[kind].objectSize : 0; }

void ClientObjectFactory::setInstallationFootprintFunction(InstallationFootprintFunction function) { s_footprintFunction = function; }
void ClientObjectFactory::setStructureFootprintFunction(StructureFootprintFunction function) { s_structureFootprintFunction = function; }

// after the constructor: if the template has a structure footprint { addNotification(ClientStructureFootprintObjectNotification::getInstance)
// if (template->getUseStructureFootprintOutline()) addChildObject_o(new ClientStructureFootprintObject(footprint)); }
void ClientObjectFactory::applyInstallationStructureFootprint(InstallationObject &object, const SharedObjectTemplate &objectTemplate)
{
    if (s_footprintFunction)
    {
        s_footprintFunction(object, objectTemplate);
        return;
    }
    const SharedTangibleObjectTemplate *const tangible = dynamic_cast<const SharedTangibleObjectTemplate *>(&objectTemplate);
    if (!tangible || tangible->getStructureFootprintFileName().empty())
        return;
    // the footprint is present: the notification and the outline child object come from other packages
    const ObjectNotification *const notification = ClientObjectExternals::hooks().getStructureFootprintNotification();
    if (notification)
        object.addNotification(*notification);
    if (tangible->getUseStructureFootprintOutline())
        ObjectExternals::unimplemented("ClientStructureFootprintObject: the footprint outline child object is not created");
}

// after the BuildingObject constructor: if (getStructureFootprint) { addNotification(ClientStructureFootprintObjectNotification::getInstance)
// if (getUseStructureFootprintOutline()) addChildObject_o(new ClientStructureFootprintObject(*footprint)); }
void ClientObjectFactory::applyStructureFootprint(Object &object, const SharedObjectTemplate &objectTemplate)
{
    if (s_structureFootprintFunction)
    {
        s_structureFootprintFunction(object, objectTemplate);
        return;
    }
    const SharedTangibleObjectTemplate *const tangible = dynamic_cast<const SharedTangibleObjectTemplate *>(&objectTemplate);
    if (!tangible || tangible->getStructureFootprintFileName().empty())
        return;
    const ObjectNotification *const notification = ClientObjectExternals::hooks().getStructureFootprintNotification();
    if (notification)
        object.addNotification(*notification);
    if (tangible->getUseStructureFootprintOutline())
        ObjectExternals::unimplemented("ClientStructureFootprintObject: the footprint outline child object is not created");
}
