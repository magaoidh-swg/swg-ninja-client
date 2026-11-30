// ClientObjectExternals.cpp -- default implementations of the clientGame object seams (see ClientObjectExternals.h).  Every default that stands for
// behaviour logs "UNIMPLEMENTED: ..." once and returns the most conservative result.
#include "ClientObjectExternals.h"
#include "TangibleCustomization.h"

#include "ObjectExternals.h"
#include "SharedObjectTemplate.h"

namespace
{
    using ObjectExternals::unimplemented;

    const ObjectNotification *defaultNotification()
    {
        unimplemented("ClientObject notification singleton (ClientWorld::getTangibleNotification / ClientNoBuildNotification / "
                      "ClientClearCollidableFloraNotification / ClientStructureFootprintObjectNotification): not added to the object");
        return 0;
    }
    bool defaultIsToolApplication() { return false; }        // the original flag is zero-initialised
    Object *defaultGetPlayer() { return 0; }                 // Game::getPlayer: no player until the game package installs one
    bool defaultGetSinglePlayer() { return false; }          // the original flag is zero-initialised
    bool defaultHasScene() { return false; }                 // the original flag is zero-initialised
    Object *defaultGetObjectById(const NetworkId &)
    {
        unimplemented("NetworkIdManager::getObjectById: objects are not found by network id");
        return 0;
    }
    void defaultRequestUnknownObject(const NetworkId &) {}
    Property *defaultCreateContainedBy(Object &)
    {
        unimplemented("ContainedByProperty: the object gets no ContainedByProperty");
        return 0;
    }
    void defaultContainedBySetNetworkId(ContainedByProperty *, const NetworkId &, bool)
    {
        unimplemented("ContainedByProperty::setContainedBy: containment is not applied");
    }
    Property *defaultCreateSlottedContainment(Object &)
    {
        unimplemented("SlottedContainmentProperty: the object gets no SlottedContainmentProperty");
        return 0;
    }
    void defaultSlottedAddArrangement(Property *, const ArrangementDescriptor::SlotIdVector &)
    {
        unimplemented("SlottedContainmentProperty::addArrangement");
    }
    int defaultSlottedGetCurrentArrangement(const Property *) { return -1; }
    void defaultSlottedSetCurrentArrangement(Property *, int, bool)
    {
        unimplemented("SlottedContainmentProperty::setCurrentArrangement");
    }
    Property *defaultCreateVolumeContainment(Object &, int)
    {
        unimplemented("VolumeContainmentProperty: the object gets no VolumeContainmentProperty");
        return 0;
    }
    int defaultVolumeContainmentGetVolume(const Property *) { return 0; }
    void defaultVolumeContainmentSetVolume(Property *, int)
    {
        unimplemented("VolumeContainmentProperty::setVolume");
    }
    Property *defaultCreateSlottedContainer(Object &, const SlotDescriptor::SlotIdVector &)
    {
        unimplemented("SlottedContainer: the object gets no slotted container");
        return 0;
    }
    Property *defaultCreateVolumeContainer(Object &, int)
    {
        unimplemented("VolumeContainer: the object gets no volume container");
        return 0;
    }
    void defaultVolumeContainerRecalculate(Property *)
    {
        unimplemented("VolumeContainer::recalculateVolume");
    }
    void defaultContainerRemoveItem(Property *, ClientObject &)
    {
        unimplemented("container property slot 13 (+0x34): item removal from the old container (ClientObject::depersistContainedBy)");
    }
    void defaultContainerAddItem(Property *, ClientObject &)
    {
        unimplemented("container property slot 12 (+0x30): item added to the new container (ClientObject::depersistContainedBy)");
    }
    bool defaultContainerExposesItem(Property *, ClientObject &)
    {
        unimplemented("container property slot 6 (+0x18): visibility of the item (ClientObject::handleContainerChangeWithWorld)");
        return false;
    }
    void defaultCellAddItem(Property *, ClientObject &)
    {
        unimplemented("CellProperty::addObject");
    }
    void defaultSlottedContainerAddItem(Property *, ClientObject &, int)
    {
        unimplemented("SlottedContainer item added");
    }
    void defaultSlottedContainerChangeArrangement(Property *, ClientObject &, int, int)
    {
        unimplemented("SlottedContainer arrangement changed");
    }
    void defaultCellSetPortalTransitionsEnabled(bool)
    {
        unimplemented("CellProperty::setPortalTransitionsEnabled");
    }
    void defaultControllerEndBaselines(Controller *controller)
    {
        if (controller)
            unimplemented("ClientController endBaselines (vtable slot 11): ClientController is not part of this package");
    }
    Property *defaultCreatePortalProperty(Object &, const char *)
    {
        unimplemented("PortalProperty: the object gets no portal property");
        return 0;
    }
    void defaultPortalCreateAppearance(Property *)
    {
        unimplemented("PortalProperty::createAppearance");
    }
    const ClientDataFile *defaultGetClientDataFile(const SharedObjectTemplate &objectTemplate)
    {
        if (!objectTemplate.getClientDataFile().empty())
            unimplemented("SharedObjectTemplate client data file (SharedObjectTemplate::postLoad / ClientDataFile): the client data of the template is not loaded");
        return 0;
    }
    void defaultClientDataFileApplyEndBaselines(const ClientDataFile *, ClientObject &)
    {
        unimplemented("ClientDataFile::apply: the client data file is not applied");
    }
    void defaultClientDataFileApplyStaticEndBaselines(const ClientDataFile *, ClientObject &, bool)
    {
        unimplemented("ClientDataFile::apply: the static object client data is not applied");
    }
    void defaultClientDataFileApplyDamageLevel(const ClientDataFile *, ClientObject &, bool, float, float)
    {
        unimplemented("ClientDataFile::applyDamageLevel");
    }
    Property *defaultCreateClientCollisionProperty(Object &)
    {
        unimplemented("ClientCollisionProperty (over sharedCollision CollisionProperty): the object gets no collision property");
        return 0;
    }
    void defaultTangibleDecorateName(const TangibleObject &, const char *, const char *, Unicode::String &)
    {
        unimplemented("TangibleObject name decoration (prose string formatter): vehicle destroyed / disabled and corpse names are not decorated");
    }
    void defaultRenderWorldAddObjectNotifications(Object &)
    {
        unimplemented("RenderWorld::addObjectNotifications: the object is not rendered");
    }
    Dynamics *defaultCreateRotatingDynamics(Object &, float, float, float)
    {
        unimplemented("rotating dynamics: the interesting object disk does not rotate");
        return 0;
    }
    bool defaultCallbackManagerIsInstalled() { return false; }
    bool defaultShowInterestingAppearance()
    {
        unimplemented("CuiPreferences interesting-object appearance flag (default true in the original): the preferences are not installed, "
                      "TangibleObject::updateInterestingObject creates no info disk");
        return false;
    }
    void defaultCallbackManagerAdd(Object &) { unimplemented("callback manager add: TangibleObject callbacks are not registered"); }
    void defaultCallbackManagerRemove(Object &) {}
    // the customization data of tangible objects is implemented in TangibleCustomization.cpp; the hooks stay replaceable
    void defaultTangibleInitializeCustomization(Object &object, const SharedObjectTemplate &objectTemplate, Appearance *appearance)
    {
        TangibleCustomization::initializeFromTemplate(object, objectTemplate, appearance);   // template slot 17 / slot rules
    }
    bool defaultTangibleApplyAppearanceData(Object &object, const std::string &appearanceData)
    {
        return TangibleCustomization::applyAppearanceData(object, appearanceData);
    }
    ClientSynchronizedUi *defaultCreateInstallationSynchronizedUi(ClientObject &)
    {
        unimplemented("InstallationSynchronizedUi: the installation has no synchronized ui");
        return 0;
    }
    void defaultEnqueueCommand(uint32_t, const NetworkId &, const Unicode::String &)
    {
        unimplemented("ClientCommandQueue::enqueueCommand: the command is not sent");
    }
    void defaultResourceContainerApplyIcon(ClientObject &, const NetworkId &)
    {
        unimplemented("ResourceContainerObject icon texture (ResourceTypeManager / Appearance::setTexture)");
    }
    Controller *defaultCreateClientController(Object &)
    {
        unimplemented("ClientController: the object keeps no controller");
        return 0;
    }
    bool defaultGetCurrentObjectHeadPoint(const Object &, Vector &)
    {
        unimplemented("CuiObjectTextManager::getCurrentObjectHeadPoint_o: the interesting object disk does not follow the head point (TangibleObject::alter)");
        return false;
    }

    ClientObjectExternals::Hooks makeDefaults()
    {
        ClientObjectExternals::Hooks h;
        h.getTangibleNotification = &defaultNotification;
        h.getTangibleNotTargetableNotification = &defaultNotification;
        h.getTangibleFloraNotification = &defaultNotification;
        h.getIntangibleNotification = &defaultNotification;
        h.getNoBuildNotification = &defaultNotification;
        h.getClearFloraNotification = &defaultNotification;
        h.getStructureFootprintNotification = &defaultNotification;
        h.getTerrainModificationNotification = &defaultNotification;
        h.getPlayer = &defaultGetPlayer;
        h.getSinglePlayer = &defaultGetSinglePlayer;
        h.hasScene = &defaultHasScene;
        h.getObjectById = &defaultGetObjectById;
        h.requestUnknownObject = &defaultRequestUnknownObject;
        h.createContainedByProperty = &defaultCreateContainedBy;
        h.containedBySetNetworkId = &defaultContainedBySetNetworkId;
        h.createSlottedContainmentProperty = &defaultCreateSlottedContainment;
        h.slottedContainmentAddArrangement = &defaultSlottedAddArrangement;
        h.slottedContainmentGetCurrentArrangement = &defaultSlottedGetCurrentArrangement;
        h.slottedContainmentSetCurrentArrangement = &defaultSlottedSetCurrentArrangement;
        h.createVolumeContainmentProperty = &defaultCreateVolumeContainment;
        h.volumeContainmentGetVolume = &defaultVolumeContainmentGetVolume;
        h.volumeContainmentSetVolume = &defaultVolumeContainmentSetVolume;
        h.createSlottedContainer = &defaultCreateSlottedContainer;
        h.createVolumeContainer = &defaultCreateVolumeContainer;
        h.volumeContainerRecalculate = &defaultVolumeContainerRecalculate;
        h.containerRemoveItem = &defaultContainerRemoveItem;
        h.containerAddItem = &defaultContainerAddItem;
        h.containerExposesItem = &defaultContainerExposesItem;
        h.cellAddItem = &defaultCellAddItem;
        h.slottedContainerAddItem = &defaultSlottedContainerAddItem;
        h.slottedContainerChangeArrangement = &defaultSlottedContainerChangeArrangement;
        h.cellSetPortalTransitionsEnabled = &defaultCellSetPortalTransitionsEnabled;
        h.controllerEndBaselines = &defaultControllerEndBaselines;
        h.createPortalProperty = &defaultCreatePortalProperty;
        h.portalPropertyCreateAppearance = &defaultPortalCreateAppearance;
        h.getClientDataFile = &defaultGetClientDataFile;
        h.clientDataFileApplyEndBaselines = &defaultClientDataFileApplyEndBaselines;
        h.clientDataFileApplyStaticEndBaselines = &defaultClientDataFileApplyStaticEndBaselines;
        h.clientDataFileApplyDamageLevel = &defaultClientDataFileApplyDamageLevel;
        h.isToolApplication = &defaultIsToolApplication;
        h.createClientCollisionProperty = &defaultCreateClientCollisionProperty;
        h.tangibleDecorateName = &defaultTangibleDecorateName;
        h.renderWorldAddObjectNotifications = &defaultRenderWorldAddObjectNotifications;
        h.createRotatingDynamics = &defaultCreateRotatingDynamics;
        h.callbackManagerIsInstalled = &defaultCallbackManagerIsInstalled;
        h.showInterestingAppearance = &defaultShowInterestingAppearance;
        h.callbackManagerAdd = &defaultCallbackManagerAdd;
        h.callbackManagerRemove = &defaultCallbackManagerRemove;
        h.tangibleInitializeCustomization = &defaultTangibleInitializeCustomization;
        h.tangibleApplyAppearanceData = &defaultTangibleApplyAppearanceData;
        h.createInstallationSynchronizedUi = &defaultCreateInstallationSynchronizedUi;
        h.enqueueCommand = &defaultEnqueueCommand;
        h.resourceContainerApplyIcon = &defaultResourceContainerApplyIcon;
        h.createClientController = &defaultCreateClientController;
        h.getCurrentObjectHeadPoint_o = &defaultGetCurrentObjectHeadPoint;
        return h;
    }

    ClientObjectExternals::Hooks s_hooks = makeDefaults();
}

ClientObjectExternals::Hooks &ClientObjectExternals::hooks() { return s_hooks; }

void ClientObjectExternals::resetHooks() { s_hooks = makeDefaults(); }

void ClientObjectExternals::unimplemented(const char *what) { ObjectExternals::unimplemented(what); }

bool ClientObjectExternals::wasUnimplementedLogged(const char *what) { return ObjectExternals::wasUnimplementedLogged(what); }
