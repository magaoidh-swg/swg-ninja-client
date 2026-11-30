// SwgCuiAuctionPaneTableModel.cpp -- see SwgCuiAuctionPaneTableModel.h.
#include "SwgCuiAuctionPaneTableModel.h"

#include "AuctionManager.h"
#include "AuctionManagerClient.h"
#include "CuiAuctionManager.h"
#include "CuiStringIdsAuction.h"
#include "CuiUtils.h"
#include "Fatal.h"
#include "SwgCuiAuctionHost.h"
#include "UIImageStyle.h"
#include "UIManager.h"
#include "UITable.h"
#include "UIString.h"
#include "X87Precision.h"

#include <cstdio>

namespace
{
    int s_selfRefcount = 0;
    UIImageStyle *s_premiumImageStyle = nullptr;     // "/styles.icon.misc.star"

    // the id arrays of the original
    const int c_all[7] = { 12, 2, 1, 3, 8, 9, 10 };
    const int c_mySales[7] = { 12, 2, 1, 3, 8, 9, 10 };
    const int c_myBids[7] = { 2, 1, 3, 8, 5, 7, 10 };
    const int c_available[4] = { 2, 1, 8, 10 };
    const int c_vendorSellerSelling[5] = { 2, 1, 4, 8, 10 };
    const int c_vendorSellerOffers[5] = { 2, 1, 4, 11, 10 };
    const int c_vendorSellerStockroom[4] = { 2, 1, 8, 10 };
    const int c_vendorBuyerSelling[3] = { 2, 1, 4 };
    const int c_vendorBuyerOffers[5] = { 2, 1, 4, 8, 11 };
    const int c_location[6] = { 2, 1, 10, 13, 14, 3 };

    const int *idsOfType(int type, int &count)
    {
        switch (type)
        {
        case 0: count = 7; return c_all;
        case 1: count = 7; return c_mySales;
        case 2: count = 7; return c_myBids;
        case 3: count = 4; return c_available;
        case 4: count = 5; return c_vendorSellerSelling;
        case 5: count = 5; return c_vendorSellerOffers;
        case 6: count = 4; return c_vendorSellerStockroom;
        case 7: count = 3; return c_vendorBuyerSelling;
        case 8: count = 5; return c_vendorBuyerOffers;
        case 9: count = 6; return c_location;
        default: count = 0; return nullptr;
        }
    }

    // the "Retrieving.. ." / "Withdrawing.. ." animation strings (four 0xc byte strings each)
    const char *const c_retrieving[4] = { "\\#pcontrast1 Retrieving", "\\#pcontrast1 Retrieving .", "\\#pcontrast1 Retrieving . .", "\\#pcontrast1 Retrieving . . ." };
    const char *const c_withdrawing[4] = { "\\#pcontrast1 Withdrawing", "\\#pcontrast1 Withdrawing .", "\\#pcontrast1 Withdrawing . .", "\\#pcontrast1 Withdrawing . . ." };

    // __ftol(elapsed) & 0x80000003 with the compiler's sign fix is elapsed % 4; the elapsed time is never negative (the original would read the string slot before
    // the array for a negative one, this keeps the index inside the four strings)
    int animationIndex()
    {
        int idx = SwgCuiAuctionHost::get().getElapsedSeconds() % 4;
        if (idx < 0)
            idx += 4;
        return idx;
    }

    // true (and `value` replaced) while the item is being retrieved / withdrawn
    bool waitingText(const NetworkId &id, UIString &value)
    {
        if (CuiAuctionManager::isWaitingForRetrieve(id))
        {
            value = UIUnicode::narrowToWide(c_retrieving[animationIndex()]);
            return true;
        }
        if (CuiAuctionManager::isWaitingForWithdraw(id))
        {
            value = UIUnicode::narrowToWide(c_withdrawing[animationIndex()]);
            return true;
        }
        return false;
    }
}

int SwgCuiAuctionPaneTableModel::getColumnId(int type, int col)
{
    int count = 0;
    const int *const ids = idsOfType(type, count);
    return ids ? ids[col] : 0;           // the original indexes the array without a range check; a bad column is a caller bug
}

int SwgCuiAuctionPaneTableModel::getColumnCount(int type)
{
    int count = 0;
    idsOfType(type, count);
    return count;
}

// names (CuiStringIdsAuction::table_*) and cell types (CT_integer 5 for bid / price / myBid / myProxy, CT_image 2 for premium, CT_text 1 otherwise)
UITableTypes::CellType SwgCuiAuctionPaneTableModel::getCellTypeOfColumnId(int columnId)
{
    switch (columnId)
    {
    case I_type: case I_name: case I_highBidder: case I_time: case I_saleType: case I_location: case I_owner: case I_distanceTo: case I_entranceFee:
        return UITableTypes::CT_text;
    case I_bid: case I_price: case I_myBid: case I_myProxy:
        return UITableTypes::CT_integer;
    case I_premium:
        return UITableTypes::CT_image;
    default:
        return UITableTypes::CT_none;
    }
}

namespace
{
    const StringId &columnNameOfId(int columnId)
    {
        switch (columnId)
        {
        case SwgCuiAuctionPaneTableModel::I_type: return CuiStringIdsAuction::table_type();
        case SwgCuiAuctionPaneTableModel::I_name: return CuiStringIdsAuction::table_name();
        case SwgCuiAuctionPaneTableModel::I_bid: return CuiStringIdsAuction::table_bid();
        case SwgCuiAuctionPaneTableModel::I_price: return CuiStringIdsAuction::table_price();
        case SwgCuiAuctionPaneTableModel::I_myBid: return CuiStringIdsAuction::table_my_bid();
        case SwgCuiAuctionPaneTableModel::I_highBidder: return CuiStringIdsAuction::table_high_bidder();
        case SwgCuiAuctionPaneTableModel::I_myProxy: return CuiStringIdsAuction::table_my_proxy();
        case SwgCuiAuctionPaneTableModel::I_time: return CuiStringIdsAuction::table_time();
        case SwgCuiAuctionPaneTableModel::I_saleType: return CuiStringIdsAuction::table_sale_type();
        case SwgCuiAuctionPaneTableModel::I_location: return CuiStringIdsAuction::table_location();
        case SwgCuiAuctionPaneTableModel::I_owner: return CuiStringIdsAuction::table_owner();
        case SwgCuiAuctionPaneTableModel::I_premium: return CuiStringIdsAuction::table_premium();
        case SwgCuiAuctionPaneTableModel::I_distanceTo: return CuiStringIdsAuction::table_distance_to();
        default: return CuiStringIdsAuction::table_entrance_fee();
        }
    }
}

bool SwgCuiAuctionPaneTableModel::findPositionOnSamePlanet(const std::string &location, int &x, int &z)
{
    std::string planet;
    std::string region;
    std::string name;
    NetworkId id;
    AuctionManager::separateLocation(location, planet, region, name, id, x, z);                    // the result is not read
    return SwgCuiAuctionHost::get().getNonInstanceSceneId() == planet;
}

SwgCuiAuctionPaneTableModel::SwgCuiAuctionPaneTableModel(int type)
: UITableModel(),
  m_type(type),
  m_data(new DataVector),
  m_displayCache(new std::vector<DisplayCache>)
{
    SetName("SwgCuiAuctionPaneTableModel");

    if (!s_selfRefcount)
    {
        s_premiumImageStyle = static_cast<UIImageStyle *>(UIManager::gUIManager().GetObjectFromPath("/styles.icon.misc.star", TUIImageStyle));
        if (s_premiumImageStyle)
            s_premiumImageStyle->Attach(nullptr);
    }
    ++s_selfRefcount;
}

SwgCuiAuctionPaneTableModel::~SwgCuiAuctionPaneTableModel()
{
    delete m_data;
    m_data = nullptr;
    delete m_displayCache;
    m_displayCache = nullptr;

    --s_selfRefcount;
    if (s_selfRefcount < 1 && s_premiumImageStyle)
    {
        s_premiumImageStyle->Detach(nullptr);
        s_premiumImageStyle = nullptr;
    }
}

UIBaseObject *SwgCuiAuctionPaneTableModel::Clone() const { return nullptr; }

const SwgCuiAuctionPaneTableModel::Data *SwgCuiAuctionPaneTableModel::findDataElement(int visualRow, const DisplayCache *&cache) const
{
    if (visualRow < 0)
        return nullptr;
    const int row = GetLogicalDataRowIndex(visualRow);
    cache = &(*m_displayCache)[static_cast<size_t>(row)];
    return &(*m_data)[static_cast<size_t>(row)];
}

bool SwgCuiAuctionPaneTableModel::GetValueAtText(int row, int col, UIString &value) const
{
    const DisplayCache *cache = nullptr;
    const Data *const elem = findDataElement(row, cache);
    if (!elem || !cache)
        return false;

    switch (getColumnId(m_type, col))
    {
    case I_type: value = cache->typeName; return true;
    case I_name: value = cache->itemName; return true;
    case I_highBidder: value = cache->highBidder; return true;
    case I_owner: value = cache->ownerName; return true;
    case I_time:
        if (!waitingText(cache->id, value))
            value = cache->timeRemaining;
        return true;
    case I_saleType:
        if (!waitingText(cache->id, value))
            value = (elem->header.byte20 != 0) ? CuiStringIdsAuction::sale_type_instant().localize() : CuiStringIdsAuction::sale_type_auction().localize();   // Data + 0x28
        return true;
    case I_location:
        if (!waitingText(cache->id, value))
            value = cache->location;
        return true;
    case I_distanceTo:
    {
        if (waitingText(cache->id, value))
            return true;
        if (!cache->isOnSamePlanet)
        {
            value.clear();
            return true;
        }
        double distance = 0.0;
        float px = 0.0f, py = 0.0f, pz = 0.0f;
        if (SwgCuiAuctionHost::get().getPlayerPosition(px, py, pz))
        {
            // Vector::magnitudeSquaredBetween, then fsqrt: every operation is an x87 register value rounded to the precision control
            const X87::Rounder q;
            const double dx = q(static_cast<double>(px) - static_cast<double>(cache->position_w[0]));
            const double dy = q(static_cast<double>(py) - static_cast<double>(cache->position_w[1]));
            const double dz = q(static_cast<double>(pz) - static_cast<double>(cache->position_w[2]));
            const double sum = q(q(q(dz * dz) + q(dy * dy)) + q(dx * dx));
            distance = q.pc24() ? X87::sqrt24(sum) : std::sqrt(sum);
        }
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "%8.0f", distance);
        value = UIUnicode::narrowToWide(buffer);
        return true;
    }
    case I_entranceFee:
    {
        if (waitingText(cache->id, value))
            return true;
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "%8d", cache->entranceFee);
        value = UIUnicode::narrowToWide(buffer);
        return true;
    }
    default:
        return false;
    }
}

bool SwgCuiAuctionPaneTableModel::GetValueAtImage(int row, int col, UIImageStyle *&value) const
{
    const DisplayCache *cache = nullptr;
    const Data *const elem = findDataElement(row, cache);
    if (!elem)
        return false;
    if (getColumnId(m_type, col) != I_premium)
        return false;
    value = (AuctionHeader::flags(elem->header) & AuctionHeader::FLAG_PREMIUM_AUCTION) ? s_premiumImageStyle : nullptr;       // Data + 0x70, bit 10
    return true;
}

bool SwgCuiAuctionPaneTableModel::GetSortKeyAtString(int row, int col, UITableTypes::CellType type, UIString &value) const
{
    const DisplayCache *cache = nullptr;
    findDataElement(row, cache);
    if (getColumnId(m_type, col) != I_time)
        return UITableModel::GetSortKeyAtString(row, col, type, value);
    char buf[128];
    std::snprintf(buf, sizeof(buf), "%012d", cache->last_timer);
    value = UIUnicode::narrowToWide(buf);
    return true;
}

bool SwgCuiAuctionPaneTableModel::GetValueAtInteger(int row, int col, int &value) const
{
    const DisplayCache *cache = nullptr;
    const Data *const elem = findDataElement(row, cache);
    if (!elem)
        return false;
    switch (getColumnId(m_type, col))
    {
    case I_bid:
    case I_price: value = elem->header.highBid; return true;         // Data + 0x20
    case I_myBid: value = elem->header.myBid; return true;           // Data + 0x68
    case I_myProxy: value = elem->header.maxProxyBid; return true;   // Data + 0x64
    default: return false;
    }
}

bool SwgCuiAuctionPaneTableModel::GetLocalizedColumnName(int col, UIString &str) const
{
    if (col < 0 || col >= GetColumnCount())
        return false;
    if (m_type < 0 || m_type > 9)
        return false;
    str = columnNameOfId(getColumnId(m_type, col)).localize();
    return true;
}

UITableTypes::CellType SwgCuiAuctionPaneTableModel::FindColumnCellType(int col) const
{
    if (col < 0 || col >= FindColumnCount() || m_type < 0 || m_type > 9)       // (virtual slot 52; the cached GetColumnCount is still empty while the cache is being built)
        return UITableTypes::CT_none;
    return getCellTypeOfColumnId(getColumnId(m_type, col));
}

int SwgCuiAuctionPaneTableModel::FindColumnCount() const { return getColumnCount(m_type); }

int SwgCuiAuctionPaneTableModel::FindRowCount() const { return static_cast<int>(m_data->size()); }

void SwgCuiAuctionPaneTableModel::refreshDisplayCache()
{
    std::vector<DisplayCache> &dcv = *m_displayCache;
    dcv.clear();
    dcv.reserve(m_data->size());

    for (DataVector::const_iterator it = m_data->begin(); it != m_data->end(); ++it)
    {
        const Data &data = *it;
        DisplayCache dc;
        dc.last_timer = 0;
        dc.id = AuctionHeader::itemId(data.header);                                            // Data + 8
        dc.position_w[0] = dc.position_w[1] = dc.position_w[2] = 0.0f;
        dc.entranceFee = 0;
        dc.isOnSamePlanet = false;

        dc.typeName = SwgCuiAuctionHost::get().getGameObjectTypeLocalizedName(data.header.itemType);
        data.constructLocalizedName(dc.itemName);
        dc.ownerName = UIUnicode::narrowToWide(data.header.ownerName);
        dc.highBidder = UIUnicode::narrowToWide(data.header.highBidderName);                   // Data + 0x58
        dc.last_timer = data.header.timer;                                                     // Data + 0x24
        CuiUtils::FormatTimeDuration(dc.timeRemaining, static_cast<time_t>(data.header.timer), true, true, true, false, true);

        if (!AuctionManagerClient::localizeLocation(data.header.location, dc.location, true, false))
            dc.location = UIUnicode::narrowToWide(data.header.location);

        int x = 0;
        int z = 0;
        const bool onSamePlanet = findPositionOnSamePlanet(data.header.location, x, z);
        dc.position_w[0] = static_cast<float>(x);
        dc.position_w[1] = 0.0f;
        dc.position_w[2] = static_cast<float>(z);
        dc.entranceFee = data.header.flags;                                                    // Data + 0x74 (the entrance charge; named `flags` in the message class)
        dc.isOnSamePlanet = onSamePlanet;

        dcv.push_back(dc);
    }
}

SwgCuiAuctionPaneTableModel::Data *SwgCuiAuctionPaneTableModel::findDataElement(const NetworkId &auctionId) const
{
    for (DataVector::iterator it = m_data->begin(); it != m_data->end(); ++it)
        if (AuctionHeader::itemId(it->header) == auctionId)
            return &*it;
    return nullptr;
}

SwgCuiAuctionPaneTableModel::DisplayCache *SwgCuiAuctionPaneTableModel::findDisplayCache(const NetworkId &auctionId) const
{
    const int row = findVisualRowForAuction(auctionId);
    const DisplayCache *cache = nullptr;
    if (findDataElement(row, cache))
        return const_cast<DisplayCache *>(cache);
    return nullptr;
}

void SwgCuiAuctionPaneTableModel::updateData(const DataVector &dv)
{
    for (DataVector::const_iterator it = dv.begin(); it != dv.end(); ++it)
    {
        const Data &data = *it;
        const NetworkId id = AuctionHeader::itemId(data.header);
        Data *const mine = findDataElement(id);
        if (!mine)
        {
            Warning("SwgCuiAuctionPaneTableModel no such data element for [%s]", id.getValueString().c_str());
            continue;
        }

        mine->header.timer = data.header.timer;

        DisplayCache *const displayCache = findDisplayCache(id);
        if (!displayCache)
        {
            Warning("SwgCuiAuctionPaneTableModel display cache no element for [%s]", id.getValueString().c_str());
            refreshDisplayCache();
            return;
        }

        const int secsRemaining = data.header.timer;
        if (displayCache->last_timer / 60 != secsRemaining / 60)
        {
            displayCache->timeRemaining.clear();
            CuiUtils::FormatTimeDuration(displayCache->timeRemaining, static_cast<time_t>(secsRemaining), true, true, true, false, true);
        }
    }
}

void SwgCuiAuctionPaneTableModel::setData(const DataVector &dv)
{
    if (&dv != m_data)
        *m_data = dv;
    refreshDisplayCache();
    fireColumnsChanged();
    fireDataChanged();
}

NetworkId SwgCuiAuctionPaneTableModel::getAuctionDataItemId(int row) const
{
    if (row < 0 || row >= GetRowCount())
        return NetworkId::cms_invalid;
    const DisplayCache *cache = nullptr;
    const Data *const elem = findDataElement(row, cache);
    return elem ? AuctionHeader::itemId(elem->header) : NetworkId::cms_invalid;
}

int SwgCuiAuctionPaneTableModel::findVisualRowForAuction(const NetworkId &auctionId) const
{
    const int rowCount = GetRowCount();
    for (int i = 0; i < rowCount; ++i)
        if (AuctionHeader::itemId((*m_data)[static_cast<size_t>(i)].header) == auctionId)
            return GetVisualDataRowIndex(i);
    return -1;
}

void SwgCuiAuctionPaneTableModel::clearAll()
{
    m_data->clear();                                                                           // the display cache is left as it is, like the original
    fireColumnsChanged();
    fireDataChanged();
}

void SwgCuiAuctionPaneTableModel::updateTableColumnSizes(UITable &table)
{
    UITable::ColumnSizeInfoVector csiv = table.GetColumnSizeInfo();
    const int columnCount = FindColumnCount();
    csiv.resize(static_cast<size_t>(columnCount));

    int numToDivide = columnCount;
    int nameColumn = -1;
    int premiumColumn = -1;

    for (int i = 0; i < columnCount; ++i)
    {
        UITable::ColumnSizeInfo &csi = csiv[static_cast<size_t>(i)];
        switch (getColumnId(m_type, i))
        {
        case I_type:
        case I_highBidder:
        case I_time:
        case I_owner:
            csi.constant = true;
            csi.width = 0x60;
            --numToDivide;
            break;
        case I_name:
            nameColumn = i;
            break;
        case I_premium:
            premiumColumn = i;
            // fall through: the same fixed width as the numeric columns
        case I_bid:
        case I_price:
        case I_myBid:
        case I_myProxy:
        case I_saleType:
            csi.constant = true;
            csi.width = 0x40;
            --numToDivide;
            break;
        default:
            break;
        }

        if (numToDivide)
        {
            const float prop = 1.0f / static_cast<float>(numToDivide);
            for (UITable::ColumnSizeInfoVector::iterator it = csiv.begin(); it != csiv.end(); ++it)
                it->proportion = prop;
        }
    }

    fireDataChanged();
    table.SetColumnSizeInfo(csiv);

    if (nameColumn >= 0)
        sortOnColumn(nameColumn, SD_up);
    if (premiumColumn >= 0)
        sortOnColumn(premiumColumn, SD_down);
}
