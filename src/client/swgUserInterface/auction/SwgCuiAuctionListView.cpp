// SwgCuiAuctionListView.cpp -- see SwgCuiAuctionListView.h.
#include "SwgCuiAuctionListView.h"

#include "AuctionManagerClient.h"
#include "CuiMessageBox.h"
#include "CuiStringIdsAuction.h"
#include "CuiStringVariablesManager.h"
#include "SwgCuiAuctionFilter.h"
#include "SwgCuiAuctionListPane.h"
#include "SwgCuiAuctionPaneTableModel.h"
#include "SwgCuiAuctionPaneTypes.h"
#include "UIDataSource.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UITable.h"
#include "UnicodeUtils.h"

#include <cstddef>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    // the file static UILowerString "ColumnsInitialized" (built on the first constructor call)
    const UILowerString &columnsInitializedProperty()
    {
        static const UILowerString s_property("ColumnsInitialized");
        return s_property;
    }

    const Unicode::unicode_char_t *const s_whiteSpace = u" \n\r\t";    // the characters the two getTrim calls strip
}

SwgCuiAuctionListView::SwgCuiAuctionListView(SwgCuiAuctionListPane &pane, UITable &table, SwgCuiAuctionFilter *filter, int type)
: UIEventCallback(),
  m_table(&table),
  m_filter(filter),
  m_type(type),
  m_model(new TableModel(type)),                                                // the pane is not fetched
  m_transceiverDoubleClick(new Transceivers::DoubleClick),
  m_transceiverSelectionChanged(new Transceivers::SelectionChanged),
  m_transceiverContextRequest(new Transceivers::ContextRequest),
  m_active(false),
  m_callback(new MessageDispatch::Callback),
  m_elapsedTime(0.0f),
  m_pane(&pane)
{
    m_table->Attach(nullptr);
    m_model->Attach(nullptr);
    m_table->GetParent()->AddChild(m_model);
    m_table->SetTableModel(m_model);
    if (m_filter)
        m_filter->fetch();

    if (!m_table->HasProperty(columnsInitializedProperty()))
    {
        m_model->updateTableColumnSizes(*m_table);
        m_table->SetPropertyBoolean(columnsInitializedProperty(), true);
        m_table->SetColumnSizeDataSource(new UIDataSource);
    }

    m_table->SetContextCapable(true, true);
}

SwgCuiAuctionListView::~SwgCuiAuctionListView()
{
    setActive(false);

    m_model->Detach(nullptr);
    m_model = nullptr;

    m_table->SetTableModel(nullptr);
    m_table->Detach(nullptr);
    m_table = nullptr;

    if (m_filter)
        m_filter->release();
    m_filter = nullptr;

    delete m_transceiverDoubleClick;
    m_transceiverDoubleClick = nullptr;
    delete m_transceiverSelectionChanged;
    m_transceiverSelectionChanged = nullptr;
    delete m_transceiverContextRequest;
    m_transceiverContextRequest = nullptr;
    delete m_callback;
    m_callback = nullptr;
}

void SwgCuiAuctionListView::setData(const DataVector &dv)
{
    static std::vector<long> s_selectedRows;
    static NetworkIdVector s_selectedIds;

    s_selectedRows = m_table->GetSelectedRows();
    const long lastSelectedRow = s_selectedRows.empty() ? -1 : s_selectedRows.back();

    s_selectedIds.clear();
    s_selectedIds.reserve(s_selectedRows.size());
    for (std::vector<long>::const_iterator it = s_selectedRows.begin(); it != s_selectedRows.end(); ++it)
    {
        const NetworkId itemId = m_model->getAuctionDataItemId(static_cast<int>(*it));
        if (itemId.isValid())
            s_selectedIds.push_back(itemId);
    }

    m_model->setData(dv);
    m_table->SelectRow(-1);

    bool found = false;
    for (NetworkIdVector::const_iterator it = s_selectedIds.begin(); it != s_selectedIds.end(); ++it)
    {
        const int newRow = m_model->findVisualRowForAuction(*it);
        if (newRow >= 0)
        {
            m_table->AddRowSelection(newRow);
            found = true;
        }
    }

    if (!found)
        m_table->SelectRow(lastSelectedRow);
}

void SwgCuiAuctionListView::requestUpdate(int startingIndex)
{
    int location = 3;
    int got = 0;
    int selectedObjectTemplateId = 0;
    Unicode::String textFilterAll;
    Unicode::String textFilterAny;
    int priceFilterMin = 0;
    int priceFilterMax = 0;
    bool priceFilterIncludesFee = false;

    if (m_filter)
    {
        const SwgCuiAuctionFilter::ObjectTypeVector objectTypes = m_filter->getSelectedObjectType(selectedObjectTemplateId);
        got = objectTypes.empty() ? 0 : objectTypes.front();
        location = m_filter->getSelectedLocation();
        textFilterAll = Unicode::getTrim(m_filter->getTextFilterAll(), s_whiteSpace);
        textFilterAny = Unicode::getTrim(m_filter->getTextFilterAny(), s_whiteSpace);
        priceFilterMin = m_filter->getPriceFilterMin();
        priceFilterMax = m_filter->getPriceFilterMax();
        priceFilterIncludesFee = m_filter->getPriceFilterIncludesEntranceFee();
    }

    // every word of the two text filters must have the minimum length
    const Unicode::String *const textFilter[2] = { &textFilterAll, &textFilterAny };
    for (unsigned i = 0; i < 2; ++i)
    {
        Unicode::UnicodeStringVector tokens;
        if (Unicode::tokenize(*textFilter[i], tokens, nullptr, nullptr))
        {
            for (Unicode::UnicodeStringVector::const_iterator j = tokens.begin(); j != tokens.end(); ++j)
            {
                if (j->size() < c_minTextFilterTokenLength)
                {
                    CuiStringVariablesData data;
                    data.digit_i = static_cast<int>(c_minTextFilterTokenLength);
                    Unicode::String message;
                    CuiStringVariablesManager::process(CuiStringIdsAuction::err_text_filter_token_too_small(), data, message);
                    CuiMessageBox::createInfoBox(message);
                    return;
                }
            }
        }
    }

    switch (m_type)
    {
    case SwgCuiAuctionPaneTypes::T_all:
        AuctionManagerClient::requestAuctions(location, got, selectedObjectTemplateId, textFilterAll, textFilterAny, priceFilterMin, priceFilterMax, priceFilterIncludesFee, startingIndex);
        break;
    case SwgCuiAuctionPaneTypes::T_mySales:
        AuctionManagerClient::requestSales(startingIndex);
        break;
    case SwgCuiAuctionPaneTypes::T_myBids:
        AuctionManagerClient::requestBids(startingIndex);
        break;
    case SwgCuiAuctionPaneTypes::T_available:
        AuctionManagerClient::requestAvailable(startingIndex);
        break;
    case SwgCuiAuctionPaneTypes::T_vendorSellerSelling:
        AuctionManagerClient::requestVendorSelling(true, location, got, selectedObjectTemplateId, textFilterAll, textFilterAny, priceFilterMin, priceFilterMax, priceFilterIncludesFee, startingIndex);
        break;
    case SwgCuiAuctionPaneTypes::T_vendorSellerOffers:
        AuctionManagerClient::requestVendorOffers(false, location, got, selectedObjectTemplateId, textFilterAll, textFilterAny, priceFilterMin, priceFilterMax, priceFilterIncludesFee, startingIndex);
        break;
    case SwgCuiAuctionPaneTypes::T_vendorSellerStockroom:
        AuctionManagerClient::requestVendorStockroom(location, got, selectedObjectTemplateId, textFilterAll, textFilterAny, priceFilterMin, priceFilterMax, priceFilterIncludesFee, startingIndex);
        break;
    case SwgCuiAuctionPaneTypes::T_vendorBuyerSelling:
        AuctionManagerClient::requestVendorSelling(false, location, got, selectedObjectTemplateId, textFilterAll, textFilterAny, priceFilterMin, priceFilterMax, priceFilterIncludesFee, startingIndex);
        break;
    case SwgCuiAuctionPaneTypes::T_vendorBuyerOffers:
        AuctionManagerClient::requestVendorOffers(true, location, got, selectedObjectTemplateId, textFilterAll, textFilterAny, priceFilterMin, priceFilterMax, priceFilterIncludesFee, startingIndex);
        break;
    case SwgCuiAuctionPaneTypes::T_location:
        AuctionManagerClient::requestLocations(location, got, selectedObjectTemplateId, textFilterAll, textFilterAny, priceFilterMin, priceFilterMax, priceFilterIncludesFee, startingIndex);
        break;
    default:
        break;
    }

    m_pane->updateTextListStatus();
}

bool SwgCuiAuctionListView::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context == m_table)
    {
        if (msg.Type == UIMessage::LeftMouseDoubleClick)
        {
            if (m_table->GetCellFromPoint(msg.MouseCoords, nullptr, nullptr))
                m_transceiverDoubleClick->emitMessage(*this);
            return false;
        }

        if (msg.Type == UIMessage::ContextRequest)
        {
            long visualRow = 0;
            if (m_table->GetCellFromPoint(msg.MouseCoords, &visualRow, nullptr) && visualRow >= 0)
            {
                const NetworkId auctionId = m_model->getAuctionDataItemId(static_cast<int>(visualRow));
                if (auctionId.isValid())
                {
                    const UIPoint world = context->GetWorldLocation();
                    const UIPoint location(world.x + msg.MouseCoords.x, world.y + msg.MouseCoords.y);
                    const Messages::ContextRequest::Payload payload(this, std::make_pair(auctionId, location));
                    m_transceiverContextRequest->emitMessage(payload);
                }
            }
        }
    }
    return true;
}

void SwgCuiAuctionListView::OnGenericSelectionChanged(UIWidget *context)
{
    if (context == m_table)
        m_transceiverSelectionChanged->emitMessage(*this);
}

// the connections are made with the anonymous (listen for any) form for the AuctionManagerClient messages and with the filter's transceiver as the source for the filter
void SwgCuiAuctionListView::setActive(bool b)
{
    if (m_active == b)
        return;
    m_active = b;

    typedef AuctionManagerClient::Messages AuctionMessages;

    if (!b)
    {
        m_table->RemoveCallback(this);

        m_callback->disconnect(*this, &SwgCuiAuctionListView::onListChanged, static_cast<AuctionMessages::ListAllChanged *>(nullptr));
        m_callback->disconnect(*this, &SwgCuiAuctionListView::onListChanged, static_cast<AuctionMessages::ListSalesChanged *>(nullptr));
        m_callback->disconnect(*this, &SwgCuiAuctionListView::onListChanged, static_cast<AuctionMessages::ListBidsChanged *>(nullptr));
        m_callback->disconnect(*this, &SwgCuiAuctionListView::onListChanged, static_cast<AuctionMessages::ListAvailableChanged *>(nullptr));
        m_callback->disconnect(*this, &SwgCuiAuctionListView::onListChanged, static_cast<AuctionMessages::ListVendorSellingChanged *>(nullptr));
        m_callback->disconnect(*this, &SwgCuiAuctionListView::onListChanged, static_cast<AuctionMessages::ListVendorOffersChanged *>(nullptr));
        m_callback->disconnect(*this, &SwgCuiAuctionListView::onListChanged, static_cast<AuctionMessages::ListVendorStockroomChanged *>(nullptr));
        m_callback->disconnect(*this, &SwgCuiAuctionListView::onListChanged, static_cast<AuctionMessages::ListAllChanged *>(nullptr));                  // the same removal a second time
        m_callback->disconnect(*this, &SwgCuiAuctionListView::onListChanged, static_cast<AuctionMessages::ListVendorLocationChanged *>(nullptr));
        m_callback->disconnect(*this, &SwgCuiAuctionListView::onGenericResponse, static_cast<AuctionMessages::CreateAuctionResponse *>(nullptr));
        m_callback->disconnect(*this, &SwgCuiAuctionListView::onGenericResponse, static_cast<AuctionMessages::BidResponse *>(nullptr));
        m_callback->disconnect(*this, &SwgCuiAuctionListView::onGenericResponse, static_cast<AuctionMessages::CancelLiveAuctionResponse *>(nullptr));
        m_callback->disconnect(*this, &SwgCuiAuctionListView::onGenericResponse, static_cast<AuctionMessages::AcceptBidResponse *>(nullptr));
        m_callback->disconnect(*this, &SwgCuiAuctionListView::onItemRetrieve, static_cast<AuctionMessages::Retrieved *>(nullptr));
        if (m_filter)
            m_callback->disconnect(m_filter->getTransceiverChanged(), *this, &SwgCuiAuctionListView::onFilterChanged);
        return;
    }

    switch (m_type)
    {
    case SwgCuiAuctionPaneTypes::T_all:
        m_callback->connect(*this, &SwgCuiAuctionListView::onListChanged, static_cast<AuctionMessages::ListAllChanged *>(nullptr));
        m_callback->connect(*this, &SwgCuiAuctionListView::onGenericResponse, static_cast<AuctionMessages::CreateAuctionResponse *>(nullptr));
        break;
    case SwgCuiAuctionPaneTypes::T_mySales:
        m_callback->connect(*this, &SwgCuiAuctionListView::onListChanged, static_cast<AuctionMessages::ListSalesChanged *>(nullptr));
        m_callback->connect(*this, &SwgCuiAuctionListView::onGenericResponse, static_cast<AuctionMessages::CreateAuctionResponse *>(nullptr));
        break;
    case SwgCuiAuctionPaneTypes::T_myBids:
        m_callback->connect(*this, &SwgCuiAuctionListView::onListChanged, static_cast<AuctionMessages::ListBidsChanged *>(nullptr));
        m_callback->connect(*this, &SwgCuiAuctionListView::onGenericResponse, static_cast<AuctionMessages::BidResponse *>(nullptr));
        break;
    case SwgCuiAuctionPaneTypes::T_available:
        m_callback->connect(*this, &SwgCuiAuctionListView::onListChanged, static_cast<AuctionMessages::ListAvailableChanged *>(nullptr));
        m_callback->connect(*this, &SwgCuiAuctionListView::onGenericResponse, static_cast<AuctionMessages::BidResponse *>(nullptr));
        m_callback->connect(*this, &SwgCuiAuctionListView::onGenericResponse, static_cast<AuctionMessages::CancelLiveAuctionResponse *>(nullptr));
        m_callback->connect(*this, &SwgCuiAuctionListView::onItemRetrieve, static_cast<AuctionMessages::Retrieved *>(nullptr));
        break;
    case SwgCuiAuctionPaneTypes::T_vendorSellerSelling:
    case SwgCuiAuctionPaneTypes::T_vendorBuyerSelling:
        m_callback->connect(*this, &SwgCuiAuctionListView::onListChanged, static_cast<AuctionMessages::ListVendorSellingChanged *>(nullptr));
        m_callback->connect(*this, &SwgCuiAuctionListView::onGenericResponse, static_cast<AuctionMessages::CreateAuctionResponse *>(nullptr));
        break;
    case SwgCuiAuctionPaneTypes::T_vendorSellerOffers:
    case SwgCuiAuctionPaneTypes::T_vendorBuyerOffers:
        m_callback->connect(*this, &SwgCuiAuctionListView::onListChanged, static_cast<AuctionMessages::ListVendorOffersChanged *>(nullptr));
        m_callback->connect(*this, &SwgCuiAuctionListView::onItemRetrieve, static_cast<AuctionMessages::Retrieved *>(nullptr));
        m_callback->connect(*this, &SwgCuiAuctionListView::onGenericResponse, static_cast<AuctionMessages::BidResponse *>(nullptr));
        break;
    case SwgCuiAuctionPaneTypes::T_vendorSellerStockroom:
        m_callback->connect(*this, &SwgCuiAuctionListView::onListChanged, static_cast<AuctionMessages::ListVendorStockroomChanged *>(nullptr));
        m_callback->connect(*this, &SwgCuiAuctionListView::onGenericResponse, static_cast<AuctionMessages::CreateAuctionResponse *>(nullptr));
        m_callback->connect(*this, &SwgCuiAuctionListView::onGenericResponse, static_cast<AuctionMessages::CancelLiveAuctionResponse *>(nullptr));
        m_callback->connect(*this, &SwgCuiAuctionListView::onItemRetrieve, static_cast<AuctionMessages::Retrieved *>(nullptr));
        m_callback->connect(*this, &SwgCuiAuctionListView::onGenericResponse, static_cast<AuctionMessages::BidResponse *>(nullptr));
        break;
    case SwgCuiAuctionPaneTypes::T_location:
        m_callback->connect(*this, &SwgCuiAuctionListView::onListChanged, static_cast<AuctionMessages::ListVendorLocationChanged *>(nullptr));
        break;
    default:
        break;
    }

    if (m_filter)
        m_callback->connect(m_filter->getTransceiverChanged(), *this, &SwgCuiAuctionListView::onFilterChanged);

    m_table->AddCallback(this);
    refreshData();
}

void SwgCuiAuctionListView::getDataVector(DataVector &dv)
{
    const int listType = SwgCuiAuctionPaneTypes::getAuctionListType(m_type);                        // the switch of the original: 0->0 1->1 2->2 3->3 4,7->4 5,8->5 6->6 9->7
    if (listType != AuctionManagerClient::T_numTypes)
        AuctionManagerClient::getAuctions(static_cast<AuctionManagerClient::AuctionListType>(listType), dv);
}

void SwgCuiAuctionListView::refreshData()
{
    DataVector dv;
    getDataVector(dv);
    setData(dv);
}

const NetworkId &SwgCuiAuctionListView::findSelectedAuction(bool warn) const
{
    const long visualRow = m_table->GetLastSelectedRow();
    if (visualRow < 0)
    {
        if (warn)
            CuiMessageBox::createInfoBox(CuiStringIdsAuction::err_no_item_selected().localize());
        return NetworkId::cms_invalid;
    }

    static NetworkId s_auctionId;                                                                   // the original returns a pointer into the model's data
    s_auctionId = m_model->getAuctionDataItemId(static_cast<int>(visualRow));
    if (s_auctionId.isValid())
        return s_auctionId;

    if (warn)
        CuiMessageBox::createInfoBox(CuiStringIdsAuction::err_selected_item_invalid().localize());
    return NetworkId::cms_invalid;
}

const SwgCuiAuctionListView::NetworkIdVector &SwgCuiAuctionListView::findSelectedAuctions(bool warn) const
{
    static NetworkIdVector s_result;
    s_result.clear();

    const std::vector<long> &selectedRows = m_table->GetSelectedRows();
    if (selectedRows.empty())
    {
        if (warn)
            CuiMessageBox::createInfoBox(CuiStringIdsAuction::err_no_item_selected().localize());
        return s_result;
    }

    int badIdCount = 0;
    s_result.reserve(selectedRows.size());
    for (std::vector<long>::const_iterator it = selectedRows.begin(); it != selectedRows.end(); ++it)
    {
        const NetworkId id = m_model->getAuctionDataItemId(static_cast<int>(*it));
        if (!id.isValid())
            ++badIdCount;
        else
            s_result.push_back(id);
    }

    if (badIdCount && warn)
        CuiMessageBox::createInfoBox(CuiStringIdsAuction::err_selected_item_invalid().localize());

    return s_result;
}

void SwgCuiAuctionListView::traverseAuctionToView(const bool &forward)
{
    int row = m_model->findVisualRowForAuction(AuctionManagerClient::getAuctionToView());
    if (row >= 0)
    {
        row += forward ? 1 : -1;
        const int rowCount = m_model->GetRowCount();
        if (row < 0)
        {
            m_table->SelectRow(rowCount - 1);
            return;
        }
        if (row < rowCount)
        {
            m_table->SelectRow(row);
            return;
        }
    }
    m_table->SelectRow(0);
}

void SwgCuiAuctionListView::onListChanged(const unsigned char &)
{
    refreshData();
    m_pane->updateTextListStatus();
}

void SwgCuiAuctionListView::onFilterChanged(const SwgCuiAuctionFilter &filter)
{
    if (&filter == m_filter)
        requestUpdate(0);
}

void SwgCuiAuctionListView::onGenericResponse(const std::pair<NetworkId, ResultInfo> &result)
{
    if (result.second.first == AuctionManagerClient::ar_OK)
        requestUpdate(-1);
}

void SwgCuiAuctionListView::onItemRetrieve(const std::pair<NetworkId, ResultInfo> &result)
{
    const int code = result.second.first;
    if (code == AuctionManagerClient::ar_OK || code == AuctionManagerClient::ar_ITEM_NOLONGER_EXISTS || code == AuctionManagerClient::ar_INVALID_ITEM_REIMBURSAL)
        requestUpdate(-1);
}

// the timer is never reset by the original
void SwgCuiAuctionListView::update(float deltaTimeSecs)
{
    m_elapsedTime += deltaTimeSecs;
    if (m_elapsedTime >= 1.0f)
    {
        DataVector dv;
        getDataVector(dv);
        m_model->updateData(dv);
    }
}

void SwgCuiAuctionListView::checkLayout()
{
    SWG_ORIGINAL_LAYOUT(offsetof(SwgCuiAuctionListView, m_table) == 0x04, "m_table");
    SWG_ORIGINAL_LAYOUT(offsetof(SwgCuiAuctionListView, m_filter) == 0x08, "m_filter");
    SWG_ORIGINAL_LAYOUT(offsetof(SwgCuiAuctionListView, m_type) == 0x0c, "m_type");
    SWG_ORIGINAL_LAYOUT(offsetof(SwgCuiAuctionListView, m_model) == 0x10, "m_model");
    SWG_ORIGINAL_LAYOUT(offsetof(SwgCuiAuctionListView, m_transceiverDoubleClick) == 0x14, "m_transceiverDoubleClick");
    SWG_ORIGINAL_LAYOUT(offsetof(SwgCuiAuctionListView, m_transceiverSelectionChanged) == 0x18, "m_transceiverSelectionChanged");
    SWG_ORIGINAL_LAYOUT(offsetof(SwgCuiAuctionListView, m_transceiverContextRequest) == 0x1c, "m_transceiverContextRequest");
    SWG_ORIGINAL_LAYOUT(offsetof(SwgCuiAuctionListView, m_active) == 0x20, "m_active");
    SWG_ORIGINAL_LAYOUT(offsetof(SwgCuiAuctionListView, m_callback) == 0x24, "m_callback");
    SWG_ORIGINAL_LAYOUT(offsetof(SwgCuiAuctionListView, m_elapsedTime) == 0x28, "m_elapsedTime");
    SWG_ORIGINAL_LAYOUT(offsetof(SwgCuiAuctionListView, m_pane) == 0x2c, "m_pane");
    SWG_ORIGINAL_LAYOUT(sizeof(SwgCuiAuctionListView) == 0x30, "sizeof(SwgCuiAuctionListView)");
}
