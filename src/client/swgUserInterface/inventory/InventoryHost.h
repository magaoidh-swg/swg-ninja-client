// InventoryHost.h -- the seams between the inventory screens (SwgCuiInventory, SwgCuiInventoryContainer, its Icons / Details views, the details table model,
// SwgCuiAttachmentList) and the parts of the client other libraries own or that are not reconstructed yet.
//
//
// The two widget interfaces below are implemented by the widget classes of the 3D widget package (CuiWidget3dObjectListViewer derives from CuiIconViewer AND
// InventoryObjectViewer, found with dynamic_cast exactly like the CuiDragObjectSource seam of CuiDragInfo) and by UIVolumePage.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_INVENTORY_INVENTORYHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_INVENTORY_INVENTORYHOST_H

#include "NetworkId.h"
#include "Unicode.h"
#include "UITypes.h"

#include <string>

class Callback;
class ClientObject;
class CuiDragInfo;
class CuiMediator;
class Object;
class UIPage;
class UIWidget;

// The part of CuiWidget3dObjectListViewer the inventory views use on top of CuiIconViewer.  Original functions.
class InventoryObjectViewer
{
public:
    virtual ~InventoryObjectViewer() {}
    virtual void setDragPitchOk(bool b) = 0;
    virtual void clearObjects() = 0;                             // removes the displayed object(s)
    // fades the text at `origin` (2 = the bottom text, the object name) out or in
    virtual void setTextFadeOut(int origin, bool fadeOut) = 0;
};

// The part of UIVolumePage (a UIPage with a fixed cell size grid layout and a selection) the icons view uses.  Original functions.
class InventoryVolumePage
{
public:
    virtual ~InventoryVolumePage() {}
    virtual UIPage &volumePage() = 0;                            // the page itself (children, SetPackDirty, SetLocalTooltip ...)
    virtual void clear() = 0;                                    // UIVolumePage::Clear
    virtual UISize getCellSize() const = 0;                      // +0x12c / +0x130
    virtual void setCellSize(const UISize &size) = 0;
    virtual void setSelectionIndex(int index) = 0;
    virtual void setSelection(UIWidget *child, bool clearOthers) = 0;
    virtual UIWidget *getLastSelectedChild() const = 0;          // +0x158
    virtual bool getMultiSelection() const = 0;                  // +0x15c
    virtual bool getDoMultiSelection() const = 0;                // +0x15d
};

class InventoryHost
{
public:
    virtual ~InventoryHost() {}

    // ---- Game / ConfigClientGame -------------------------------------------------------------------------------------------------------------------------
    virtual Object *getPlayer();                                           // Game::getPlayer
    virtual Object *getPlayerCreature();                                   // Game::getPlayerCreature
    virtual bool isSinglePlayer();                                         // Game::getSinglePlayer
    virtual bool isContainerRangeCheckDisabled();                          // the ConfigFile bool "ClientGame/0fd345d9"
    virtual const Object *getFirstParentInWorld(const Object &object);     // ContainerInterface::getFirstParentInWorld
    virtual bool getRangeForMenuType(int menuType, float &range);          // RadialMenuManager::getRangeForMenuType
    virtual Unicode::String getObjectTypeLocalizedName(const ClientObject &object);   // ClientObject::getGameObjectTypeLocalizedName
    virtual Unicode::String getTypeLocalizedName(int gameObjectType);      // GameObjectTypes::getLocalizedName

    // ---- CuiPreferences ----------------------------------------------------------------------------------------------------------------------------------
    virtual float getObjectIconSize();                                     // global, default 1.0, clamped to 0.5 .. 2.0 by the setter
    virtual void setObjectIconSize(float size);                            // clamps to 0.5 .. 2.0, stores, runs the object icon callback
    virtual bool getShowIconNames();
    virtual bool getRotateInventoryObjects();
    virtual bool getAutoSortInventoryContents();
    virtual Callback *getObjectIconCallback();                             // NULL when preferences are not installed

    // ---- CuiSettings -------------------------------------------------------------------------------------------------------------------------------------
    virtual void saveBoolSetting(const std::string &owner, const char *name, bool value);       // CuiSettings::saveBoolean
    virtual bool loadBoolSetting(const std::string &owner, const char *name, bool &value);      // CuiSettings::loadBoolean: false when absent
    virtual void saveIntSetting(const std::string &owner, const std::string &name, int value);  // CuiSettings::saveInteger
    virtual bool loadIntSetting(const std::string &owner, const std::string &name, int &value); // CuiSettings::loadInteger: false when absent

    // ---- CuiDragManager ----------------------------------------------------------------------------------------------------------------------------------
    virtual bool dragManagerHandleDrop(const CuiDragInfo &info, ClientObject &destination, const std::string &slotName);
    virtual bool dragManagerIsDropOk(const CuiDragInfo &info, ClientObject &destination, const std::string &slotName);

    // ---- the sibling screens other packages own ---------------------------------------------------------------------------------------------------------
    // SwgCuiInventoryEquipment: new SwgCuiInventoryEquipment(page) and setupCharacterViewer(player)
    virtual CuiMediator *createEquipmentMediator(UIPage &page);
    virtual void equipmentSetupCharacterViewer(CuiMediator &equipment, ClientObject *player);
    // SwgCuiInventoryInfo: new SwgCuiInventoryInfo(page, 0) and setInfoObject(object, flag)
    virtual CuiMediator *createInfoMediator(UIPage &page);
    virtual void infoSetObject(CuiMediator &info, ClientObject *object, bool flag);
    // CuiMoney: new CuiMoney(page) and setObjectId
    virtual CuiMediator *createMoneyMediator(UIPage &page);
    virtual void moneySetObjectId(CuiMediator &money, const NetworkId &id);

    // the single player fake inventory (SwgCuiInventory::setupPlayerInventory)
    // Creates the character inventory object from `inventoryTemplate`, transfers it into the player's inventory slot and fills it with the objects of `objectTemplates`
    // (the first one is renamed `firstObjectName`).  Needs ObjectTemplate::createObject and the container transfer code.
    virtual void createSinglePlayerInventory(ClientObject &player, const char *inventoryTemplate, const char *const *objectTemplates, int objectTemplateCount,
                                             const char *firstObjectName);

    static void unimplemented(const char *what);        // logs "UNIMPLEMENTED: <what>" once per distinct text (stderr) and remembers it
    static void warning(const char *text);              // the original Warning(): printed once per distinct text (stderr, "WARNING: ...") and remembered
    static bool wasWarned(const char *text);
    static void setHost(InventoryHost *host);
    static InventoryHost &get();                        // the installed host, else the logging default
    static void resetUnimplementedReports();
    static bool wasReported(const char *what);
};

#endif
