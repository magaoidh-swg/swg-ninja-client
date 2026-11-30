// CraftingHost.h -- the seams between the crafting pages of this library (SwgCuiCraftDraft, SwgCuiCraftAssembly, SwgCuiCraftAssemblyDialogOption, SwgCuiContainerProviderDraft) and the
// parts of the client that live in other libraries.
//
//
// The CuiCraftManager state the pages read (the original keeps it in file statics: tool, station hopper, manufacture schematic, prototype, slot
// vector, schematic vector, transfer status vector, current draft crc) is reached through the accessors below; the messages it emits are in
// CraftMessages.h.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CRAFTING_CRAFTINGHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_CRAFTING_CRAFTINGHOST_H

#include "CraftMessages.h"
#include "CuiContainerSelectionChanged.h"
#include "DraftSchematicInfo.h"
#include "NetworkId.h"
#include "UITypes.h"
#include "Unicode.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

class ClientObject;
class CuiMediator;
class ManufactureSchematicObject;
class Object;
class UIDataSourceContainer;
class UIPage;
class UIWidget;

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------
// The part of CuiWidget3dObjectListViewer the crafting pages call on top of CuiIconViewer / InventoryObjectViewer.  The 3D widget class implements it
// found with dynamic_cast from the widget, like the other viewer faces.  Original functions
class CraftObjectViewer
{
public:
    virtual ~CraftObjectViewer() {}
    virtual void setObject(Object *object) = 0;                         // clearObjects, then addObject when the object is not null
    virtual void removeObject(Object &object) = 0;
    virtual void recomputeZoom() = 0;
    virtual void setUseOverrideShader(const std::string &name, bool use) = 0;
    virtual void setCameraZoomInWhileTurn(bool b) = 0;
};

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------
// The part of UITreeView (type 0x25) the draft page uses; the data it shows (UIDataSourceContainer) is implemented in src/client/uiData.
class CraftTreeView
{
public:
    virtual ~CraftTreeView() {}
    virtual UIDataSourceContainer *getDataSourceContainer() = 0;                       // +0x120
    virtual void setDataSourceContainer(UIDataSourceContainer *container, bool rebuild) = 0;   // the original always passes true
    virtual void setAllRowsExpanded(bool expanded) = 0;
    virtual bool findDataNodeByDataSource(const UIDataSourceContainer &dsc, int &row) = 0;
    virtual void selectRow(int row) = 0;
    virtual int getLastSelectedRow() = 0;
    virtual void scrollToRow(int row) = 0;
    virtual const UIDataSourceContainer *getDataSourceContainerAtRow(int row) = 0;
    // GetRowFromPoint(point, row, &node): true when a row was hit and it has a data node; `selectable` is the node's flag (+0x28)
    virtual bool getRowFromPoint(const UIPoint &point, int &row, bool &selectable) = 0;
};

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------
class CraftingHost
{
public:
    typedef std::vector<int> IntVector;

    virtual ~CraftingHost() {}

    // ---- Game ---------------------------------------------------------------------------------------------------------------------------------------------
    virtual bool isSinglePlayer();                                         // Game::getSinglePlayer

    // ---- CuiCraftManager: the session state -----------------------------------------------------------------------------------------------------------------
    // the player creature's crafting stage, CreatureObject: 0 none, 1 draft, 2 assembly, 3 experiment, 4 customize, 5 finish
    virtual int findCurrentStage();
    bool isCrafting() { return findCurrentStage() != 0; }
    virtual ClientObject *getCraftingTool();
    virtual ClientObject *getCraftingStationHopperInput();                 // the "ingredient_hopper" slot object of the station
    virtual ManufactureSchematicObject *getManufactureSchematic();         // CachedNetworkId, dynamic_cast
    virtual ClientObject *getSchematicPrototype();
    virtual const std::vector<DraftSlot> &getSlots();
    virtual const std::pair<uint32_t, uint32_t> &getCurrentDraftSchematicCrc();
    virtual const std::vector<CraftDraftEntry> &getSchematics();
    virtual int getSlotTransferStatus(int slot);                           // 0 loading, <0 unloading, 0 idle

    const DraftSlot *getSlot(int index);                                   // null for an index outside the vector

    // ---- CuiCraftManager: requests -----------------------------------------------------------------------------------------------------------------------
    virtual void startCrafting(const NetworkId &tool);
    virtual void stopCrafting(bool confirmed, bool emitEndedMessage);
    virtual void requestDraftSlots(int draftIndex);
    virtual void transferToSlot(const NetworkId &id, int slot, int option);
    virtual void removeFromSlot(int slot, const NetworkId &targetContainer);
    virtual void assemble(bool confirmed);

    // ---- message boxes (CuiMessageBox) ---------------------------------------------------------------------------------------------------------------------------
    // the info boxes are CuiMessageBox::createInfoBox, implemented in src/client/userInterface
    virtual void createMessageBox(const Unicode::String &text);            // text, 0, true, false

    // ---- SwgCuiInventoryInfo -----------------------------------------------------------------------------------------------------------------------------
    virtual CuiMediator *createInfoMediator(UIPage &page, bool alterObjects);   // new SwgCuiInventoryInfo(page, alterObjects)
    virtual void infoSetObject(CuiMediator &info, ClientObject *object, bool requestUpdate);
    virtual void infoConnectSelection(CuiMediator &info, CuiContainerSelectionChanged::TransceiverType &transceiver);
    virtual void infoDisconnectSelection(CuiMediator &info, CuiContainerSelectionChanged::TransceiverType &transceiver);

    // ---- DraftSchematicInfo / DraftSchematicManager text and rating builders ----------------------------------------------------------------------------------------
    virtual float calculateResourceMatch(const DraftSchematicInfo &info, const NetworkId &resourceType);
    // DraftSchematicManager::formatDescriptionIfNewer(draftObject, header, desc, attribs, false, frame, resource): false when nothing changed
    virtual bool formatDraftDescription(const ClientObject &draftObject, Unicode::String &header, Unicode::String &desc, Unicode::String &attribs,
                                        ClientObject *resourceObject);
    // ResourceTypeManager::findTypeByName: the id of the resource type with that name (NetworkId::cms_invalid when unknown)
    virtual NetworkId findResourceTypeByName(const Unicode::String &name);
    // DraftSchematicInfo::createSlotDescription(slot, manufactureSchematic, one, two, three)
    virtual void createSlotDescription(const DraftSlot &slot, const ManufactureSchematicObject &manufactureSchematic, Unicode::String &one, Unicode::String &two,
                                       Unicode::String &three);
    // DraftSchematicInfo::createOptionDescription(slot, manufactureSchematic, optionIndex, desc, true, true): true when a description was produced
    virtual bool createOptionDescription(const DraftSlot &slot, const ManufactureSchematicObject *manufactureSchematic, int optionIndex, Unicode::String &desc);

    // GameObjectTypes::getLocalizedName(type): the localized name of a game object type
    virtual Unicode::String getGameObjectTypeLocalizedName(int gameObjectType);

    // ---- objects ---------------------------------------------------------------------------------------------------------------------------------------------
    virtual Object *createObject(const char *templateName);                // ObjectTemplate::createObject

    static void unimplemented(const char *what);        // logs "UNIMPLEMENTED: <what>" once per distinct text (stderr) and remembers it
    static void setHost(CraftingHost *host);            // nullptr restores the logging default
    static CraftingHost &get();                         // the installed host, else the logging default
    static void resetUnimplementedReports();
    static bool wasReported(const char *what);
};

#endif
