// StructureInstall.h -- binds the structure classes of this package into the seams the neighbouring packages left open.
//
#ifndef SWG_CLIENT_GAME_STRUCTURE_STRUCTUREINSTALL_H
#define SWG_CLIENT_GAME_STRUCTURE_STRUCTUREINSTALL_H

#include "BattlefieldMarkerObject.h"
#include "ClientBattlefieldMarkerOutlineObject.h"
#include "ClientClearCollidableFloraNotification.h"
#include "ClientInstallationSynchronizedUi.h"
#include "ClientLotManagerNotification.h"
#include "ClientNoBuildNotification.h"
#include "ClientObjectExternals.h"
#include "ClientObjectFactory.h"
#include "ClientPathObject.h"
#include "ClientStructureFootprintObject.h"
#include "FactoryObject.h"
#include "InstallationObject.h"
#include "SharedBattlefieldMarkerObjectTemplate.h"
#include "SharedFactoryObjectTemplate.h"
#include "SharedTangibleObjectTemplate.h"
#include "StructureOutlineNotifications.h"

namespace StructureInstall
{
    inline Object *createFactory(const SharedObjectTemplate *t) { return new FactoryObject(static_cast<const SharedFactoryObjectTemplate *>(t)); }
    inline Object *createBattlefieldMarker(const SharedObjectTemplate *t)
    {
        return new BattlefieldMarkerObject(static_cast<const SharedBattlefieldMarkerObjectTemplate *>(t));
    }
    inline ClientSynchronizedUi *createInstallationSynchronizedUi(ClientObject &installation) { return new ClientInstallationSynchronizedUi(installation); }

    inline const ObjectNotification *getNoBuildNotification() { return &ClientNoBuildNotification::getInstance(); }
    inline const ObjectNotification *getClearFloraNotification() { return &ClientClearCollidableFloraNotification::getInstance(); }
    inline const ObjectNotification *getStructureFootprintNotification() { return &ClientLotManagerNotification::getInstance(); }

    // after the constructor (does the same for buildings): if the template has a structure footprint, the object gets the lot notification and
    // when the template asks for the outline, a ClientStructureFootprintObject child (addChildObject_o)
    inline void applyStructureFootprint(Object &object, const SharedObjectTemplate &objectTemplate)
    {
        const StructureFootprint *const footprint = StructureFootprints::get(&objectTemplate);   // SharedTangibleObjectTemplate +0x404
        if (!footprint)
            return;
        object.addNotification(ClientLotManagerNotification::getInstance());
        const SharedTangibleObjectTemplate *const tangible = dynamic_cast<const SharedTangibleObjectTemplate *>(&objectTemplate);
        if (tangible && tangible->getUseStructureFootprintOutline())
            object.addChildObject_o(new ClientStructureFootprintObject(footprint));
    }
    inline void applyInstallationStructureFootprint(InstallationObject &object, const SharedObjectTemplate &objectTemplate) { applyStructureFootprint(object, objectTemplate); }

    inline void installStructures()
    {
        ClientNoBuildNotification::install();
        ClientPathObjectNotification::install();
        ClientBattlefieldMarkerOutlineObjectNotification::install();
        ClientStructureFootprintObjectNotification::install();
        ClientPathObject::install();
        ClientBattlefieldMarkerOutlineObject::install();
        ClientStructureFootprintObject::install();

        ClientObjectFactory::setCreateFunction(ClientObjectFactory::K_Factory, &createFactory);
        ClientObjectFactory::setCreateFunction(ClientObjectFactory::K_BattlefieldMarker, &createBattlefieldMarker);
        ClientObjectFactory::setInstallationFootprintFunction(&applyInstallationStructureFootprint);
        ClientObjectFactory::setStructureFootprintFunction(&applyStructureFootprint);   // the buildings' footprint outline child
        ClientObjectExternals::hooks().createInstallationSynchronizedUi = &createInstallationSynchronizedUi;
        ClientObjectExternals::hooks().getNoBuildNotification = &getNoBuildNotification;
        ClientObjectExternals::hooks().getStructureFootprintNotification = &getStructureFootprintNotification;
        ClientObjectExternals::hooks().getClearFloraNotification = &getClearFloraNotification;
    }
}

#endif
