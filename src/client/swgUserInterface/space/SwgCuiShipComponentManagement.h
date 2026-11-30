// SwgCuiShipComponentManagement.h -- the ship component window of a space terminal ("WS_ShipComponentManagement", page "/space.shipcomponents"): a tree with one branch per chassis
// slot (the installed component, the components of the player that fit the slot, the missile / countermeasure ammunition of launcher slots) and one branch for the astromech droid
// of the ship, the attributes of the selected and of the installed component, the mass / energy / hull numbers of the ship and the Load / Unload / Repair buttons.  The commands go
// to the server through the command queue: installShipComponent, uninstallShipComponent, repairShipComponentInSlot, insertItemIntoShipComponentSlot and
// associateDroidControlDeviceWithShip, each with "<ship id> ..." parameters and the terminal (or the player in god mode) as the command target.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_SWGCUISHIPCOMPONENTMANAGEMENT_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_SWGCUISHIPCOMPONENTMANAGEMENT_H

#include "ClientObject.h"
#include "CuiMediator.h"
#include "NetworkId.h"
#include "ShipChassisSlotType.h"
#include "ShipObject.h"
#include "UIEventCallback.h"
#include "Unicode.h"
#include "Watcher.h"

#include <string>
#include <vector>

class CuiWidget3dObjectListViewer;
class ShipChassisSlot;
class UIButton;
class UIDataSourceContainer;
class UIPage;
class UIText;
class UITreeView;
struct UIMessage;
namespace MessageDispatch { class Callback; }

class SwgCuiShipComponentManagement : public CuiMediator, public UIEventCallback
{
public:
    enum SetShipResult
    {
        SSR_noShip,
        SSR_notCertifiedForShip,
        SSR_newbieShip,
        SSR_nonCombatShip,
        SSR_ok
    };

    static const char *const MediatorName;                                                          // "WS_ShipComponentManagement"
    static const char *const PagePath;                                                              // "/space.shipcomponents"
    static const char *const SlotNameProperty;                                                      // "SlotName" (UILowerString) of a tree node

    explicit SwgCuiShipComponentManagement(UIPage &page);

    SetShipResult setShip(ShipObject *ship);
    void setTerminal(const NetworkId &terminal);

    virtual void update(float deltaTimeSecs);
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnGenericSelectionChanged(UIWidget *context);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnTreeRowExpansionToggled(UIWidget *context, int row);
    void onComponentsChanged(ShipObject &ship);                                                     // ShipObject::Messages::ComponentsChanged
    void onDroidPcdChanged(ShipObject &ship);                                                       // ShipObject::Messages::DroidPcdChanged
    void onObjectAddedToContainer(const ClientObject::Messages::ContainerMsg &payload);
    void onObjectRemovedFromContainer(const ClientObject::Messages::ContainerMsg &payload);

    // ---- private in the original; public for the tests --------------------------------------------------------------------------------------------------------------------
    void clearUI();
    void populateUI();
    void rebuildTree();
    void rebuildOpenTreeBranches();
    void rebuildTreeShipSlot(UIDataSourceContainer &slotBaseContainer);
    void addInventoryComponentsForSlotToTreeView(const ShipChassisSlot &slot, UIDataSourceContainer &container);
    void addInventoryComponentsForSlotToTreeViewRecursive(const ShipChassisSlot &slot, UIDataSourceContainer &container, const ClientObject &inventoryObject);
    void installSelectedComponent();
    void uninstallSlot(ShipChassisSlotType::Type slot) const;
    void updateSelectedComponent(const NetworkId &object);
    void updateInstalledComponent(ShipChassisSlotType::Type slot);
    void updateInstalledComponent(const NetworkId &objectId);
    void updateCurrentSelectedAndInstalledSlots();
    void updateBaseShipInformation();
    void repairSlot(ShipChassisSlotType::Type slotType) const;
    void addMissileAmmunitionToSlot(UIDataSourceContainer &container, ShipChassisSlotType::Type slotType);
    void addMissileAmmunitionToSlotRecursive(UIDataSourceContainer &container, const ClientObject &inventoryObject, ShipChassisSlotType::Type slotType);
    void addCountermeasurePacksToSlot(UIDataSourceContainer &container, ShipChassisSlotType::Type slotType);
    void addCountermeasurePacksToSlotRecursive(UIDataSourceContainer &container, const ClientObject &inventoryObject, ShipChassisSlotType::Type slotType);
    bool isAMissilePack(const NetworkId &objectId) const;
    bool isACountermeasurePack(const NetworkId &objectId) const;
    void loadConsumablePack(const NetworkId &objectId, ShipChassisSlotType::Type slotType) const;
    void addDroidSlot(UIDataSourceContainer &droidContainer) const;
    UIDataSourceContainer &addTreeItem(UIDataSourceContainer &parent, const std::string &internalName, const Unicode::String &displayName, const std::string &slotName) const;
    void addInstalledShipComponentToTree(UIDataSourceContainer &parent, const Unicode::String &displayName, const std::string &slotName) const;
    bool isADroidControlDevice(const NetworkId &objNid) const;
    void associateDroidWithShip(const NetworkId &droidControlDeviceId) const;
    bool canModifyShip() const;
    const NetworkId &getCommandTableTarget() const;
    bool isAnObjectWeCareAbout(const ClientObject &co) const;
    float getEnergyUsageOfShip() const;
    bool shouldCheckContainerForComponents(const ClientObject &inventoryObject) const;              // the first lines

    ShipObject *getShip() const { return m_ship.getPointer(); }
    CuiWidget3dObjectListViewer *getShipViewer() const { return m_shipViewer; }
    UITreeView *getTree() const { return m_tree; }
    UIText *getSelectedComponentText() const { return m_selectedComponentText; }
    UIText *getInstalledComponentText() const { return m_installedComponentText; }
    UIText *getSelectedComponentName() const { return m_selectedComponentName; }
    UIText *getInstalledComponentName() const { return m_installedComponentName; }
    UIButton *getLoadButton() const { return m_loadButton; }
    UIButton *getUnloadButton() const { return m_unloadButton; }
    UIButton *getRepairButton() const { return m_repairButton; }
    UIButton *getRepairChassisButton() const { return m_repairChassisButton; }
    UIText *getMassText() const { return m_massText; }
    UIText *getPowerText() const { return m_powerText; }
    UIText *getEnergyText() const { return m_energyText; }
    UIText *getChassisText() const { return m_chassisText; }
    UIText *getNotCertifiedForShipText() const { return m_notCertifiedForShipText; }
    UIButton *getCloseButton() const { return m_closeButton; }
    UIPage *getPageNotNearTerminal() const { return m_pageNotNearTerminal; }
    float getTimer() const { return m_timer; }

    // ---- the process-wide state ---------------------------------------------------------------------------------------------------------------------------------------------
    static ShipChassisSlotType::Type getCurrentSlot();
    static bool isCurrentSlotDroid();
    static const NetworkId &getCurrentComponent();
    static const NetworkId &getTerminal();
    static bool isBadShipSet();
    static bool isRebuildingTree();
    static bool isEnergyUsageDirty();
    static const std::vector<const UIDataSourceContainer *> &getNodesToIgnore();
    static void resetStateForTests();

    static const float UpdateSeconds;                                                               // 0.25f
    static const float MaxRangeFromTerminal;                                                        // 16.0f

protected:
    virtual ~SwgCuiShipComponentManagement();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiShipComponentManagement();
    SwgCuiShipComponentManagement(const SwgCuiShipComponentManagement &);
    SwgCuiShipComponentManagement &operator=(const SwgCuiShipComponentManagement &);

    MessageDispatch::Callback *m_callback;                                                          // +0x88
    Watcher<ShipObject> m_ship;                                                                     // +0x8C (vptr), the ship at +0x90
    CuiWidget3dObjectListViewer *m_shipViewer;                                                      // +0x94 "shipviewer"
    UITreeView *m_tree;                                                                             // +0x98 "treeinventory"
    float m_timer;                                                                                  // +0x9C
    UIText *m_selectedComponentText;                                                                // +0xA0 "selectedobjecttext"
    UIText *m_installedComponentText;                                                               // +0xA4 "installedobjecttext"
    UIText *m_selectedComponentName;                                                                // +0xA8 "selectedcomponentname"
    UIText *m_installedComponentName;                                                               // +0xAC "installedcomponentname"
    UIButton *m_loadButton;                                                                         // +0xB0 "buttonload"
    UIButton *m_unloadButton;                                                                       // +0xB4 "buttonunload"
    UIButton *m_repairButton;                                                                       // +0xB8 "buttonrepair"
    UIButton *m_repairChassisButton;                                                                // +0xBC "buttonrepairchassis"
    UIText *m_massText;                                                                             // +0xC0 "masstext"
    UIText *m_powerText;                                                                            // +0xC4 "powertext"
    UIText *m_energyText;                                                                           // +0xC8 "energytext"
    UIText *m_chassisText;                                                                          // +0xCC "chassistext"
    UIText *m_notCertifiedForShipText;                                                              // +0xD0 "notcertifiedforshiptext"
    UIButton *m_closeButton;                                                                        // +0xD4 "buttonDone"
    UIPage *m_pageNotNearTerminal;                                                                  // +0xD8 "pageNotNearTerminal"
};

#endif
