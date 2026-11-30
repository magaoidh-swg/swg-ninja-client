// SwgCuiAuctionListView.h -- the table of one bazaar / vendor list tab: owns the SwgCuiAuctionPaneTableModel, keeps it in step with the AuctionManagerClient list of its pane type
// (refresh on every list-changed message, one second update of the displayed times), asks the server for a page of the list (requestUpdate) and reports double clicks, selection
// changes and context menu requests of the table to its pane.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONLISTVIEW_H
#define SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONLISTVIEW_H

#include "AuctionManagerClientData.h"
#include "NetworkId.h"
#include "Transceiver.h"
#include "UIEventCallback.h"
#include "UITypes.h"
#include "Unicode.h"

#include <utility>
#include <vector>

class SwgCuiAuctionFilter;
class SwgCuiAuctionListPane;
class SwgCuiAuctionPaneTableModel;
class UITable;

class SwgCuiAuctionListView : public UIEventCallback
{
public:
    struct Messages
    {
        struct DoubleClick { typedef SwgCuiAuctionListView Payload; };
        struct SelectionChanged { typedef SwgCuiAuctionListView Payload; };
        struct ContextRequest { typedef std::pair<const SwgCuiAuctionListView *, std::pair<NetworkId, UIPoint> > Payload; };
    };

    struct Transceivers
    {
        typedef MessageDispatch::Transceiver<const Messages::DoubleClick::Payload &, Messages::DoubleClick> DoubleClick;
        typedef MessageDispatch::Transceiver<const Messages::SelectionChanged::Payload &, Messages::SelectionChanged> SelectionChanged;
        typedef MessageDispatch::Transceiver<const Messages::ContextRequest::Payload &, Messages::ContextRequest> ContextRequest;
    };

    typedef SwgCuiAuctionPaneTableModel TableModel;
    typedef AuctionManagerClientData Data;
    typedef std::vector<Data> DataVector;
    typedef std::vector<NetworkId> NetworkIdVector;
    typedef std::pair<int, Unicode::String> ResultInfo;

    // the original reads the minimum token length of a text filter word with a function that returns the constant 3
    static const unsigned c_minTextFilterTokenLength = 3;

    SwgCuiAuctionListView(SwgCuiAuctionListPane &pane, UITable &table, SwgCuiAuctionFilter *filter, int type);
    virtual ~SwgCuiAuctionListView();

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnGenericSelectionChanged(UIWidget *context);

    void setData(const DataVector &dv);
    void requestUpdate(int startingIndex);
    int getType() const { return m_type; }
    void setActive(bool b);
    bool isActive() const { return m_active; }
    void refreshData();
    void getDataVector(DataVector &dv);

    Transceivers::DoubleClick &getTransceiverDoubleClick() { return *m_transceiverDoubleClick; }
    Transceivers::SelectionChanged &getTransceiverSelectionChanged() { return *m_transceiverSelectionChanged; }
    Transceivers::ContextRequest &getTransceiverContextRequest() { return *m_transceiverContextRequest; }

    const NetworkId &findSelectedAuction(bool warn) const;
    const NetworkIdVector &findSelectedAuctions(bool warn) const;

    void traverseAuctionToView(const bool &forward);
    void onListChanged(const unsigned char &sequence);
    void onFilterChanged(const SwgCuiAuctionFilter &filter);
    void onGenericResponse(const std::pair<NetworkId, ResultInfo> &result);           // CreateAuctionResponse, BidResponse, CancelLiveAuctionResponse, AcceptBidResponse
    void onItemRetrieve(const std::pair<NetworkId, ResultInfo> &result);
    void update(float deltaTimeSecs);

    // test / host access
    UITable *getTable() const { return m_table; }
    SwgCuiAuctionPaneTableModel *getModel() const { return m_model; }
    SwgCuiAuctionFilter *getFilter() const { return m_filter; }
    float getElapsedTime() const { return m_elapsedTime; }

private:
    SwgCuiAuctionListView();
    SwgCuiAuctionListView(const SwgCuiAuctionListView &);
    SwgCuiAuctionListView &operator=(const SwgCuiAuctionListView &);

    // asserts the member offsets of the 32 bit original (never called)
    static void checkLayout();

    UITable *m_table;                                                  // +0x04
    SwgCuiAuctionFilter *m_filter;                                     // +0x08
    int m_type;                                                        // +0x0c
    TableModel *m_model;                                               // +0x10
    Transceivers::DoubleClick *m_transceiverDoubleClick;               // +0x14
    Transceivers::SelectionChanged *m_transceiverSelectionChanged;     // +0x18
    Transceivers::ContextRequest *m_transceiverContextRequest;         // +0x1c
    bool m_active;                                                     // +0x20
    MessageDispatch::Callback *m_callback;                             // +0x24
    float m_elapsedTime;                                               // +0x28
    SwgCuiAuctionListPane *m_pane;                                     // +0x2c
};

#endif
