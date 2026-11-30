// SwgCuiDataStorage.h -- the datapad window: tabs over four container viewers (waypoints / group waypoints, data items, points of interest, draft schematics) that list the
// objects of the player's datapad through container providers with a filter each, a capacity bar, a "new waypoint" button and the waypoint options.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 container window | +0x8c viewer waypoints (type 4) | +0x90 viewer data (type 1) | +0x94 viewer poi (type 5)
//   | +0x98 viewer draft (type 3) | +0x9c UIPage * "capacityBar" | +0xa0 UIText * "capacityLabel" | +0xa4 UIPage * "capacityBarwp" | +0xa8 UIText * "capacityLabelwp" | +0xac UIButton *
//   "buttonNewWaypoint" | +0xb0 UITabbedPane * "tabs" | +0xb4 UICheckbox * "checkWaypointCurrentPlanetOnly" | +0xb8 "checkWaypointSingleWaypointMode" | +0xbc
//   "checkWaypointShowWaypointIndicators" | +0xc0 Callback * | +0xc4 bool | +0xc8 FilterWps * | +0xcc FilterData * | +0xd0 FilterPoi * | +0xd4 CachedNetworkId * | +0xd8 provider
//   waypoints | +0xdc provider data | +0xe0 provider poi | +0xe4 provider draft | +0xe8 CallbackReceiverShowGroupWaypoints *   (sizeof 0xec)
#ifndef SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIDATASTORAGE_H
#define SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIDATASTORAGE_H

#include "CuiMediator.h"
#include "SwgCuiContainerProvider.h"
#include "SwgCuiContainerProviderFilter.h"
#include "SwgCuiDatapadHost.h"
#include "UIEventCallback.h"

#include <utility>

namespace MessageDispatch { class Callback; }
class CachedNetworkId;
class ClientObject;
class SwgCuiContainerProviderDefault;
class SwgCuiContainerProviderPoi;
class UICheckbox;
class UIPage;
class UITabbedPane;
class UIText;
class UIWidget;

class SwgCuiDataStorage : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;       // "WS_DataStorage"
    static const char *const PagePath;           // "/pda.datapad"

    // the waypoints of the planet (and, with groupWaypoints, the group waypoints) listed by the first viewer
    class FilterWps : public SwgCuiContainerProviderFilter
    {
    public:
        FilterWps();
        virtual bool showObject(const ClientObject &obj) const;
        virtual ~FilterWps() {}
        bool m_currentPlanetOnly;                                      // +8
        bool m_groupWaypoints;                                         // +9 (tab 1)
        bool m_singleWaypointMode;                                     // +10 (starts true; only written)
        int m_unknown4;                                                // +4 (5)
    };
    // everything that is not a waypoint
    class FilterData : public SwgCuiContainerProviderFilter
    {
    public:
        FilterData();
        virtual bool showObject(const ClientObject &obj) const;
        virtual ~FilterData() {}
        int m_unknown4;                                                // +4 (5)
    };
    // the waypoints of the current planet
    class FilterPoi : public SwgCuiContainerProviderFilter
    {
    public:
        FilterPoi();
        virtual bool showObject(const ClientObject &obj) const;
        virtual ~FilterPoi() {}
        int m_unknown4;                                                // +4 (5)
    };
    // told when the "show group waypoints" preference changes (the preferences callback)
    class CallbackReceiverShowGroupWaypoints : public SwgCuiDatapadHost::PreferencesReceiver
    {
    public:
        explicit CallbackReceiverShowGroupWaypoints(SwgCuiDataStorage &owner) : m_owner(&owner) {}
        virtual void receive();                                        // updateGroupWaypointsTab
    private:
        SwgCuiDataStorage *m_owner;                                    // +4
    };

    explicit SwgCuiDataStorage(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);                   // slot 11: a waypoint is made under the player
    virtual void OnCheckboxSet(UIWidget *context);
    virtual void OnCheckboxUnset(UIWidget *context);
    virtual void OnTabbedPaneChanged(UIWidget *context);               // slot 22: the viewer of the tab is shown, the others hidden
    virtual void saveSettings() const;
    virtual void loadSettings();

    void setContainer(ClientObject *container);                        // the datapad object the four providers list
    void updateCapacity();
    void updateGroupWaypointsTab();
    void onContainerChanged(const std::pair<ClientObject *, ClientObject *> &msg);

    static int activeTabOrInvalid(const UITabbedPane &tabs);           // the active tab, or 5 when it is not 0 .. 4

    FilterWps *getFilterWps() const { return m_filterWps; }
    FilterData *getFilterData() const { return m_filterData; }
    FilterPoi *getFilterPoi() const { return m_filterPoi; }
    SwgCuiContainerProviderDefault *getProviderWaypoints() const { return m_providerWaypoints; }
    SwgCuiContainerProviderDefault *getProviderData() const { return m_providerData; }
    SwgCuiContainerProviderPoi *getProviderPoi() const { return m_providerPoi; }
    SwgCuiContainerProvider *getProviderDraft() const { return m_providerDraft; }
    SwgCuiDatapadViewer *getViewer(int index) const { return m_viewers[index]; }
    UITabbedPane *getTabs() const { return m_tabs; }
    UIPage *getCapacityBar() const { return m_capacityBar; }
    UIText *getCapacityLabel() const { return m_capacityLabel; }
    UIPage *getCapacityBarWaypoints() const { return m_capacityBarWp; }
    UIText *getCapacityLabelWaypoints() const { return m_capacityLabelWp; }

protected:
    virtual ~SwgCuiDataStorage();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiDataStorage();
    SwgCuiDataStorage(const SwgCuiDataStorage &);
    SwgCuiDataStorage &operator=(const SwgCuiDataStorage &);

    void handleCheckbox(UIWidget *context);
    void loadViewerSettings(SwgCuiDatapadViewer *viewer, const char *columnKey, const char *selectionKey);
    void saveViewerSettings(SwgCuiDatapadViewer *viewer, const char *columnKey, const char *selectionKey) const;

    CuiMediator *m_window;                                             // +0x88
    SwgCuiDatapadViewer *m_viewers[4];                                 // +0x8c .. +0x98
    UIPage *m_capacityBar;                                             // +0x9c
    UIText *m_capacityLabel;                                           // +0xa0
    UIPage *m_capacityBarWp;                                           // +0xa4
    UIText *m_capacityLabelWp;                                         // +0xa8
    UIWidget *m_buttonNewWaypoint;                                     // +0xac
    UITabbedPane *m_tabs;                                              // +0xb0
    UICheckbox *m_checkCurrentPlanetOnly;                              // +0xb4
    UICheckbox *m_checkSingleWaypointMode;                             // +0xb8
    UICheckbox *m_checkShowWaypointIndicators;                         // +0xbc
    MessageDispatch::Callback *m_callback;                             // +0xc0
    bool m_unused;                                                     // +0xc4
    FilterWps *m_filterWps;                                            // +0xc8
    FilterData *m_filterData;                                          // +0xcc
    FilterPoi *m_filterPoi;                                            // +0xd0
    CachedNetworkId *m_container;                                      // +0xd4
    SwgCuiContainerProviderDefault *m_providerWaypoints;               // +0xd8
    SwgCuiContainerProviderDefault *m_providerData;                    // +0xdc
    SwgCuiContainerProviderPoi *m_providerPoi;                         // +0xe0
    SwgCuiContainerProvider *m_providerDraft;                          // +0xe4
    CallbackReceiverShowGroupWaypoints *m_showGroupReceiver;           // +0xe8
};

#endif
