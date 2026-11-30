// SwgCuiMissionBrowser.h -- the mission terminal window: a tabbed table of the missions the terminal offers (one tab per mission type), buttons to refresh the list,
// accept, delete (abort) and view the details of the selected mission, and the details window (SwgCuiMissionDetails).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_MISSION_SWGCUIMISSIONBROWSER_H
#define SWG_CLIENT_SWGUSERINTERFACE_MISSION_SWGCUIMISSIONBROWSER_H

#include "CuiMediator.h"
#include "NetworkId.h"
#include "UIEventCallback.h"

class ClientMissionObject;
class PopulateMissionBrowserMessage;
class MessageQueueMissionDetailsResponse;
class MessageQueueMissionGenericResponse;
class SwgCuiMissionDetails;
class UIButton;
class UIPage;
class UITabbedPane;
class UITable;
struct UIMessage;
namespace MessageDispatch { class Callback; }

class SwgCuiMissionBrowser : public CuiMediator, public UIEventCallback
{
public:
    class TableModel;

    static const char *const MediatorName;       // "MissionBrowser"  (CuiMediatorTypes)
    static const char *const PagePath;           // "/Mission.Browser"

    explicit SwgCuiMissionBrowser(UIPage &page);

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnTabbedPaneChanged(UIWidget *context);

    void onReceiveList(const PopulateMissionBrowserMessage &);
    void onReceiveDetails(const MessageQueueMissionDetailsResponse &);
    void onMissionAccept(const MessageQueueMissionGenericResponse &);
    void refreshList();

    // read-only views for the tests and the executable
    UITable *getTable() const { return m_table; }
    UITabbedPane *getTabbedPane() const { return m_tabbedPane; }
    UIButton *getButtonAccept() const { return m_buttonAccept; }
    UIButton *getButtonDelete() const { return m_buttonDelete; }
    UIButton *getButtonRefresh() const { return m_buttonRefresh; }
    UIButton *getButtonDetails() const { return m_buttonDetails; }
    UIButton *getButtonExit() const { return m_buttonExit; }
    TableModel *getTableModel() const { return m_tableModel; }
    SwgCuiMissionDetails *getDetails() const { return m_details; }
    long getCurrentTab() const { return m_currentTab; }

    // MessageDispatch::Transceiver handlers (the OwnedTransceiver targets ..): public so the tests can drive them without the transceivers
    void onClientMissionObjectReadyForDisplay(const ClientMissionObject &mission);
    void onClientMissionObjectRemovedFromBrowser(const ClientMissionObject &mission);

protected:
    virtual ~SwgCuiMissionBrowser();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiMissionBrowser();
    SwgCuiMissionBrowser(const SwgCuiMissionBrowser &);
    SwgCuiMissionBrowser &operator=(const SwgCuiMissionBrowser &);

    void acceptMission() const;
    void deleteMission() const;
    void viewMission();
    void displayNoSelection() const;
    void refreshTable();                                                           // updateTableColumnSizes + fireColumnsChanged (inlined at every call site)

    UITable *m_table;                                                              // +0x88
    UIButton *m_buttonExit;                                                        // +0x8c
    UIButton *m_buttonRefresh;                                                     // +0x90
    UIButton *m_buttonAccept;                                                      // +0x94
    UIButton *m_buttonDelete;                                                      // +0x98
    UIButton *m_buttonDetails;                                                     // +0x9c
    UITabbedPane *m_tabbedPane;                                                    // +0xa0
    MessageDispatch::Callback *m_callback;                                         // +0xa4
    TableModel *m_tableModel;                                                      // +0xa8
    int m_requestListType;                                                         // +0xac
    long m_currentTab;                                                             // +0xb0
    SwgCuiMissionDetails *m_details;                                               // +0xb4
    NetworkId m_terminal;                                                          // +0xc0
};

#endif
