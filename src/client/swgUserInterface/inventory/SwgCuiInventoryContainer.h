// SwgCuiInventoryContainer.h -- one opened container of the inventory window: the label and the capacity bar, the icons and the details (list) view, the "up" and
// "view" buttons, the selection and the drag and drop of the objects it lists.  A SwgCuiContainerProvider (inventory, datapad, ...) feeds it.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_INVENTORY_SWGCUIINVENTORYCONTAINER_H
#define SWG_CLIENT_SWGUSERINTERFACE_INVENTORY_SWGCUIINVENTORYCONTAINER_H

#include "CachedNetworkId.h"
#include "CuiContainerSelectionChanged.h"
#include "CuiMediator.h"
#include "SwgCuiContainerProvider.h"
#include "Transceiver.h"
#include "UIEventCallback.h"
#include "UITableModel.h"
#include "Unicode.h"
#include "Watcher.h"

#include <map>
#include <string>
#include <vector>

class ClientObject;
class CuiDragInfo;
class CuiIconViewer;
class InventoryObjectViewer;
class InventoryVolumePage;
class SwgCuiInventoryContainerDetails;
class SwgCuiInventoryContainerFilter;
class SwgCuiInventoryContainerIcons;
class UIButton;
class UICursor;
class UIPage;
class UIText;
namespace MessageDispatch { class Callback; }

class SwgCuiInventoryContainer : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;   // "SwgCuiInventoryContainer"

    enum Type
    {
        T_inventorySelf,
        T_datapadSelf,
        T_craftIngredients,
        T_draftSchematics,
        T_waypointsSelf,
        T_poi
    };

    struct Messages
    {
        struct ListReset
        {
            typedef bool Payload;   // RTTI "SwgCuiInventoryContainer::Messages::ListReset"
        };
    };

    struct Transceivers
    {
        typedef MessageDispatch::Transceiver<const Messages::ListReset::Payload &, Messages::ListReset> ListReset;
    };

    enum ViewType
    {
        VT_icon,
        VT_detail
    };

    typedef Watcher<ClientObject> ObjectWatcher;
    typedef std::vector<ObjectWatcher> ObjectWatcherVector;
    typedef std::vector<int> IntVector;
    typedef std::map<CachedNetworkId, CuiIconViewer *> ViewerMap;

    explicit SwgCuiInventoryContainer(UIPage &page, Type type = T_inventorySelf);

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnButtonPressed(UIWidget *context);

    virtual void update(float deltaTimeSecs);

    void setContainerObject(ClientObject *containerObject, const std::string &slotName);
    void updateContents();

    const ClientObject *getContainerObject() const;
    ClientObject *getContainerObject();
    const std::string &getContainerSlotName() const;
    const Unicode::String &getContainerLocalizedName() const { return m_containerLocalizedName; }   // +C4

    void setFilter(const SwgCuiInventoryContainerFilter *filter);
    void setContainerProvider(SwgCuiContainerProvider *provider);

    InventoryVolumePage *getVolumePage();

    const ObjectWatcherVector &getObjects();                                          // refreshes a dirty provider first
    void setSelection(const ObjectWatcherVector &selection);
    const ObjectWatcherVector &getSelection() const { return *m_selection; }
    const ClientObject *getLastSelection() const;
    ClientObject *getLastSelection();

    void setObjectSorting(const IntVector &iv);

    const ViewerMap &getViewers() const { return *m_viewers; }
    Transceivers::ListReset &getTransceiverListReset() { return *m_transceiverListReset; }
    CuiContainerSelectionChanged::TransceiverType &getTransceiverSelection() { return *m_transceiverSelection; }

    ClientObject *getObjectAtPosition(int index);
    CuiIconViewer *getWidgetAtPosition(int index);
    CuiIconViewer *getViewerForObject(ClientObject &obj, bool create = true);

    bool handleDoubleClick(CuiIconViewer &viewer) const;
    bool handleRadialMenu(CuiIconViewer &viewer, const UIPoint &pt) const;
    void handleDrop(const CuiDragInfo &cdinfo, ClientObject &destination, const std::string &slotName);

    bool preHandleDragOver(const CuiDragInfo &cdinfo, bool &ok);
    bool preHandleDrop(const CuiDragInfo &cdinfo);
    bool preHandleDragStart(const CuiDragInfo &cdinfo);

    ViewType getViewType() const { return m_viewType; }
    void setViewType(ViewType vt);

    Type getType() const { return m_type; }
    void setType(Type type);

    // FC (an inline store in the original: stores 1 for the poi and the draft schematics viewer of the datapad).  The objects of such a container belong to the UI (they
    // are in no world and no container the player alters), so getViewerForObject makes the viewer of every icon alter its object (CuiWidget3dObjectListViewer::setAlterObjects).
    void setOwnedByUI(bool ownedByUI) { m_ownedByUI = ownedByUI; }

    void setCurrentSortOnColumnState(int column, UITableModel::SortDirection direction);
    void getCurrentSortOnColumnState(int &column, UITableModel::SortDirection &direction);
    int getDefaultSortColumn() const;

    void clearViewers();
    void removeViewer(const CachedNetworkId &id, CuiIconViewer *viewer);

    // ---- test / diagnostics access to members the original keeps private
    UIText *getLabel() const { return m_label; }
    UIButton *getButtonUp() const { return m_buttonUp; }
    UIButton *getButtonView() const { return m_buttonView; }
    SwgCuiInventoryContainerDetails *getDetails() const { return m_details; }
    SwgCuiInventoryContainerIcons *getIcons() const { return m_icons; }
    SwgCuiContainerProvider *getContainerProvider() const { return m_containerProvider; }
    const std::string &getObjectDragType() const { return m_objectDragType; }
    bool getDisableRadial() const { return m_disableRadial; }
    bool getDisabledRadialAllowsOpen() const { return m_disabledRadialAllowsOpen; }
    UIPage *getCapacityBar() const { return m_capacityBar; }
    UIPage *getCapacityContainedLimitBar() const { return m_capacityContainedLimitBar; }
    UIText *getCapacityText() const { return m_capacityText; }
    CuiMediator *getMoney() const { return m_money; }
    bool isOwnedByUI() const { return m_ownedByUI; }
    ClientObject *findParentContainer() const;                                        // private in the original

    // the 0.1 step of the Ctrl + wheel icon size change
    static float getIconSizeWheelStep() { return 0.1f; }

protected:
    virtual void performActivate();
    virtual void performDeactivate();
    virtual ~SwgCuiInventoryContainer();

private:
    SwgCuiInventoryContainer();
    SwgCuiInventoryContainer(const SwgCuiInventoryContainer &);
    SwgCuiInventoryContainer &operator=(const SwgCuiInventoryContainer &);

    void updateContainerInfo();
    ClientObject *findDropDestination(UIWidget &context);
    void clearObjectsAndViewers();

    UIText *m_label;                                      // +88 "label" (optional)
    UICursor *m_equipCursor;                              // +8C "/styles.cursors.equip"
    bool m_contentsDirty;                                 // +90
    bool m_forceUpdate;                                   // +91
    UIButton *m_buttonUp;                                 // +94 "buttonUp"
    InventoryObjectViewer *m_viewerExt;                   // +98 the "Icon" viewer, its InventoryObjectViewer face
    CuiIconViewer *m_viewer;                              // +98 the "Icon" viewer, its CuiIconViewer face
    MessageDispatch::Callback *m_callback;                // +9C
    const SwgCuiInventoryContainerFilter *m_filter;       // +A0
    SwgCuiInventoryContainerDetails *m_details;           // +A4
    SwgCuiInventoryContainerIcons *m_icons;               // +A8
    ObjectWatcherVector *m_objects;                       // +AC
    ObjectWatcherVector *m_selection;                     // +B0
    ViewerMap *m_viewers;                                 // +B4
    Transceivers::ListReset *m_transceiverListReset;      // +B8
    CuiContainerSelectionChanged::TransceiverType *m_transceiverSelection;   // +BC
    UIButton *m_buttonView;                               // +C0 "buttonView"
    Unicode::String m_containerLocalizedName;             // +C4
    ViewType m_viewType;                                  // +D0
    SwgCuiContainerProvider *m_containerProvider;         // +D4
    std::string m_objectDragType;                         // +D8 "GameObject" until the page's objectDragType property
    bool m_disableRadial;                                 // +E4
    bool m_disabledRadialAllowsOpen;                      // +E5
    Type m_type;                                          // +E8
    CuiMediator *m_money;                                 // +EC the CuiMoney of the "money" page
    UIPage *m_capacityBar;                                // +F0
    UIPage *m_capacityContainedLimitBar;                  // +F4
    UIText *m_capacityText;                               // +F8
    bool m_ownedByUI;                                     // +FC
};

#endif
