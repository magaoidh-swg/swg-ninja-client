// SwgCuiInventory.h -- the inventory window: the container view of the player's inventory (or of an opened container), the paperdoll (equipment) view and the item
// info view next to it, the toggle buttons of the two, and the range check that closes an opened container when the player walks away.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_INVENTORY_SWGCUIINVENTORY_H
#define SWG_CLIENT_SWGUSERINTERFACE_INVENTORY_SWGCUIINVENTORY_H

#include "CuiMediator.h"
#include "NetworkId.h"
#include "UIEventCallback.h"

#include <list>
#include <string>
#include <utility>
#include <vector>

class ClientObject;
class SwgCuiContainerProviderDefault;
class SwgCuiInventoryContainer;
class UIButton;
class UIPage;
namespace MessageDispatch { class Callback; }

class SwgCuiInventory : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;       // "Inventory", the CuiMediatorFactory name
    static const char *const PagePath;           // "/Inv"
    static const char *const BaseName;           // "SwgCuiInventory", the settings owner / debug name of the window of the player's inventory
    static const char *const DuplicatePagePath;  // "/pda.inventory", the page createInto duplicates

    typedef std::vector<SwgCuiInventory *> InventoryVector;

    explicit SwgCuiInventory(UIPage &page, ClientObject *container = nullptr, const std::string &slotName = std::string(), bool usePaperDoll = true, bool dontClose = false);

    virtual void OnButtonPressed(UIWidget *context);

    virtual bool close();
    virtual void update(float deltaTimeSecs);
    virtual void saveSettings() const;
    virtual void loadSettings();

    void setContainerObject(ClientObject *containerObject, const std::string &slotName);
    ClientObject *getContainerObject() const;                                         // (inlined at the callers of the binary: the container mediator's container)

    static SwgCuiInventory *findSelectedInventoryPage();
    static SwgCuiInventory *findInventoryPageByContainer(const NetworkId &containerId, const std::string &slotName);
    static void findInventoryPagesByContainer(const NetworkId &containerId, const std::string &slotName, InventoryVector &iv);
    static SwgCuiInventory *createInto(UIPage &parent, ClientObject *container, const std::string &slotName, bool usePaperDoll, bool dontClose);

    void onSelectionChanged(const std::pair<int, ClientObject *> &payload);
    void setSendClose(bool sendClose);

    static void setupPlayerInventory(ClientObject *player);                           // the single player hack

    // the settings names
    static const char *const SettingCloseInventory;           // "closeInventory"
    static const char *const SettingShowExamineWindow;        // "ShowExamineWindow"
    static const char *const SettingShowPaperDoll;            // "ShowPaperDoll"
    static const char *const SettingSortColumn;               // "inventoryContainerSortColumn"
    static const char *const SettingSortSelection;            // "inventoryContainerSortSelection"

    // the container range of the open check: the radial menu range of ITEM_OPEN times 1.2; read at most once
    static void checkRange();
    static float getContainerRange();
    static void resetRangeForTest();

    // ---- test / diagnostics access
    SwgCuiInventoryContainer *getContainerMediator() const { return m_containerMediator; }
    CuiMediator *getEquipmentMediator() const { return m_eqMediator; }
    CuiMediator *getInfoMediator() const { return m_info; }
    UIButton *getTogglePaperdollButton() const { return m_togglePaperdollButton; }
    UIButton *getToggleExamineButton() const { return m_toggleExamineButton; }
    SwgCuiContainerProviderDefault *getContainerProvider() const { return m_containerProvider; }
    bool getDontClose() const { return m_dontClose; }
    bool getPaperdollVisible() const { return m_paperdollVisible; }
    bool getExamineVisible() const { return m_examineVisible; }
    bool getSendClose() const { return m_sendClose; }
    bool getAlreadyNotifiedUnsetContainer() const { return m_alreadyNotifiedUnsetContainer; }
    float getTimeSinceLastRangeCheck() const { return m_timeSinceLastRangeCheck; }
    static const std::list<SwgCuiInventory *> &getInventoryList();

protected:
    virtual void performActivate();
    virtual void performDeactivate();
    virtual ~SwgCuiInventory();

private:
    SwgCuiInventory();
    SwgCuiInventory(const SwgCuiInventory &);
    SwgCuiInventory &operator=(const SwgCuiInventory &);

    void applyStates() const;

    CuiMediator *m_eqMediator;                                                        // 88 SwgCuiInventoryEquipment (package)
    SwgCuiInventoryContainer *m_containerMediator;                                    // +8C
    UIButton *m_togglePaperdollButton;                                                // +90 "TogglePaperdollButton"
    UIButton *m_toggleExamineButton;                                                  // +94 "ToggleExamineButton"
    bool m_dontClose;                                                                 // +98
    SwgCuiContainerProviderDefault *m_containerProvider;                              // +9C
    bool m_paperdollVisible;                                                          // +A0
    bool m_examineVisible;                                                            // +A1
    float m_timeSinceLastRangeCheck;                                                  // +A4
    bool m_sendClose;                                                                 // +A8
    bool m_alreadyNotifiedUnsetContainer;                                             // +A9
    CuiMediator *m_info;                                                              // AC SwgCuiInventoryInfo (package)
    MessageDispatch::Callback *m_callback;                                            // +B0
};

#endif
