// SwgCuiClusterSelection.h -- the galaxy (cluster) list: name, status, population and time zone columns, "Next" connects to the chosen cluster's connection server,
// "Prev" goes back to the avatar list.  Reached from the avatar list's Create button.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 Receiver | +0x94 buttonNext | +0x98 buttonPrev | +0x9c connecting box | +0xa0 launcher cluster
//   selected | +0xa4 table | +0xa8 table model | +0xac sampleBar | +0xb0 vector of the recommendation bars | +0xb4 connection ready | +0xb8 Callback * | +0xbc
//   connection pending | +0xbd drop connection | +0xc0 requested cluster id | +0xc4 elapsed seconds | +0xc8 refreshing.
//
// The table is the UITable widget (type 0x55), which is not reconstructed yet: everything the screen asks of the widget itself goes through
// SwgCuiLoginHost::Services::table*; the table MODEL (UITableModelDefault) is the real class.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUICLUSTERSELECTION_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUICLUSTERSELECTION_H

#include "CuiMediator.h"
#include "Receiver.h"
#include "Transceiver.h"
#include "UIEventCallback.h"

#include <memory>
#include <vector>

class UIButton;
class UIData;
class UIPage;
class UITableModelDefault;

class SwgCuiClusterSelection : public CuiMediator, public UIEventCallback
{
public:
    // the table columns (the model's data sources, in the order of the page's DataSourceContainer)
    enum Column { COL_NAME = 0, COL_STATUS = 1, COL_POPULATION = 2, COL_TIME_ZONE = 3 };

    explicit SwgCuiClusterSelection(UIPage &page);

    virtual void update(float deltaTimeSecs);
    virtual void OnButtonPressed(UIWidget *context);
    virtual bool OnMessage(UIWidget *context, const UIMessage &message);   // a double click on a row presses Next

    void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);
    void onClusterConnection(bool canLogin);
    void onClusterStatusChanged(bool);                                 // updateTable
    void updateTable();                                                // rebuilds the table from CuiLoginManager's cluster list
    void updateTableRows();                                            // refreshes the status / population / time zone texts, sorts, recommends

    // marks (or unmarks) a row's name cell as recommended
    static void markRecommended(UIData &data, bool recommended);
    // local time zone - cluster time zone| in hours (the shorter way round the clock)
    static int timeZoneHours(int clusterTimeZone);

    // views for the tests / host
    UITableModelDefault *getModel() const { return m_model; }
    UIWidget *getTable() const { return m_table; }
    UIButton *getButtonNext() const { return m_buttonNext; }
    UIButton *getButtonPrev() const { return m_buttonPrev; }
    void *getBox() const { return m_box; }
    bool isConnectionPending() const { return m_connectionPending; }
    bool isConnectionReady() const { return m_connectionReady; }
    bool isDropConnection() const { return m_dropConnection; }
    uint32_t getRequestedClusterId() const { return m_requestedClusterId; }
    MessageDispatch::Receiver &getReceiver() { return m_receiver; }

protected:
    virtual ~SwgCuiClusterSelection();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiClusterSelection();
    SwgCuiClusterSelection(const SwgCuiClusterSelection &);
    SwgCuiClusterSelection &operator=(const SwgCuiClusterSelection &);

    void clearBars();

    MessageDispatch::MemberFunctionReceiver<SwgCuiClusterSelection> m_receiver;      // +0x88
    UIButton *m_buttonNext;                                            // +0x94  "buttonNext"
    UIButton *m_buttonPrev;                                            // +0x98  "buttonPrev"
    void *m_box;                                                       // +0x9c
    bool m_launcherClusterSelected;                                    // +0xa0
    UIWidget *m_table;                                                 // +0xa4  "table" (UITable)
    UITableModelDefault *m_model;                                      // +0xa8  the table's model (referenced)
    UIPage *m_sampleBar;                                               // +0xac  "sampleBar"
    std::vector<UIBaseObject *> m_bars;                                // +0xb0
    bool m_connectionReady;                                            // +0xb4
    std::unique_ptr<MessageDispatch::Callback> m_callback;             // +0xb8
    bool m_connectionPending;                                          // +0xbc
    bool m_dropConnection;                                             // +0xbd
    uint32_t m_requestedClusterId;                                     // +0xc0
    float m_elapsed;                                                   // +0xc4
    bool m_refreshing;                                                 // +0xc8
};

#endif
