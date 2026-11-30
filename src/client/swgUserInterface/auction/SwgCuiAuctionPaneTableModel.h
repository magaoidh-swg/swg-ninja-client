// SwgCuiAuctionPaneTableModel.h -- the table model of every bazaar / vendor list: one row per AuctionManagerClientData, the columns depend on the pane type.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONPANETABLEMODEL_H
#define SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONPANETABLEMODEL_H

#include "AuctionManagerClientData.h"
#include "NetworkId.h"
#include "UITableModel.h"

#include <vector>

class UITable;

class SwgCuiAuctionPaneTableModel : public UITableModel
{
public:
    // the column ids of the original (the values stored in the id arrays)
    enum ColumnId
    {
        I_none, I_type, I_name, I_bid, I_price, I_myBid, I_highBidder, I_myProxy, I_time, I_saleType, I_location, I_owner, I_premium, I_distanceTo, I_entranceFee, I_count
    };

    struct DisplayCache                                 // 0x70 bytes
    {
        Unicode::String typeName;                       // +0x00
        Unicode::String ownerName;                      // +0x0c
        Unicode::String itemName;                       // +0x18
        Unicode::String highBidder;                     // +0x24
        Unicode::String timeRemaining;                  // +0x30
        Unicode::String location;                       // +0x3c
        int last_timer;                                 // +0x48
        NetworkId id;                                   // +0x50
        float position_w[3];                            // +0x58
        int entranceFee;                                // +0x64
        bool isOnSamePlanet;                            // +0x68
    };

    typedef AuctionManagerClientData Data;
    typedef std::vector<Data> DataVector;

    explicit SwgCuiAuctionPaneTableModel(int type);

    virtual bool GetValueAtText(int row, int col, UIString &value) const;
    virtual bool GetValueAtImage(int row, int col, UIImageStyle *&value) const;
    virtual bool GetValueAtInteger(int row, int col, int &value) const;
    virtual bool GetSortKeyAtString(int row, int col, UITableTypes::CellType type, UIString &value) const;
    virtual bool GetLocalizedColumnName(int col, UIString &str) const;
    virtual UIBaseObject *Clone() const;

    void setData(const DataVector &dv);
    void updateData(const DataVector &dv);
    int getType() const { return m_type; }
    NetworkId getAuctionDataItemId(int row) const;      // the original returns a pointer to the id inside the data
    const Data *findDataElement(int visualRow, const DisplayCache *&cache) const;
    int findVisualRowForAuction(const NetworkId &auctionId) const;
    void clearAll();
    void updateTableColumnSizes(UITable &table);

    // the column id of column `col` of a pane type (0 outside 0..9), and the column count of a type
    static int getColumnId(int type, int col);
    static int getColumnCount(int type);
    // the cell type of a column id (ids 3, 4, 5, 7 are integers, 12 an image, 0 none, the rest text)
    static UITableTypes::CellType getCellTypeOfColumnId(int columnId);

    static bool findPositionOnSamePlanet(const std::string &location, int &x, int &z);

protected:
    virtual UITableTypes::CellType FindColumnCellType(int col) const;
    virtual int FindColumnCount() const;
    virtual int FindRowCount() const;

public:
    virtual ~SwgCuiAuctionPaneTableModel();

private:
    SwgCuiAuctionPaneTableModel();
    SwgCuiAuctionPaneTableModel(const SwgCuiAuctionPaneTableModel &);
    SwgCuiAuctionPaneTableModel &operator=(const SwgCuiAuctionPaneTableModel &);

    Data *findDataElement(const NetworkId &auctionId) const;
    DisplayCache *findDisplayCache(const NetworkId &auctionId) const;
    void refreshDisplayCache();

    int m_type;                                         // +0x48
    DataVector *m_data;                                 // +0x4c
    std::vector<DisplayCache> *m_displayCache;          // +0x50
};

#endif
