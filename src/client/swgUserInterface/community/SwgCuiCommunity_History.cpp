// SwgCuiCommunity_History.cpp -- see SwgCuiCommunity_History.h.
#include "SwgCuiCommunity_History.h"

#include "CuiUtils.h"
#include "MatchMakingResult.h"
#include "Transceiver.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIPage.h"
#include "UITable.h"
#include "UITableModelDefault.h"
#include "UnicodeUtils.h"
#include "X87Precision.h"

#include <cstdio>

SwgCuiCommunity::History::History(UIPage &page, const SwgCuiCommunity &communityMediator)
: CuiMediator("SwgCuiCommunity_History", page),                                                 // name
  UIEventCallback(),
  m_communityMediator(communityMediator),
  m_callBack(new MessageDispatch::Callback),
  m_historyTable(nullptr)
{
    m_callBack->connect(*this, &SwgCuiCommunity::History::onMatchFound, static_cast<MatchMakingManager::Messages::MatchFoundResult *>(nullptr));

    getCodeDataObject(TUITable, m_historyTable, "TableHistory", false);
    registerMediatorObject(*m_historyTable, true);

    // clear out any data from the UI builder
    if (UITableModelDefault *const tableModel = dynamic_cast<UITableModelDefault *>(m_historyTable->GetTableModel()))
        tableModel->ClearTable();
}

SwgCuiCommunity::History::~History()
{
    // the original walks the receivers of the callback and deletes the one that belongs to onMatchFound (Callback::disconnect inlined)
    m_callBack->disconnect(*this, &SwgCuiCommunity::History::onMatchFound, static_cast<MatchMakingManager::Messages::MatchFoundResult *>(nullptr));
    delete m_callBack;
    m_callBack = nullptr;
    m_historyTable = nullptr;
}

void SwgCuiCommunity::History::performActivate()
{
}

void SwgCuiCommunity::History::performDeactivate()
{
}

void SwgCuiCommunity::History::onMatchFound(const MatchMakingResult &matchMakingResult)
{
    UITableModelDefault *const tableModel = dynamic_cast<UITableModelDefault *>(m_historyTable->GetTableModel());
    if (!tableModel)
        return;

    const int rowCount = tableModel->GetRowCount();
    for (int column = 0; column < static_cast<int>(C_count); ++column)
    {
        UIDataSource *const dataSource = tableModel->GetColumnDataSource(column);
        if (!dataSource)
            continue;

        // too many history items: the oldest goes
        if (rowCount > s_historyCountMax)
        {
            UIData *const data = tableModel->GetCellDataLogical(0, column);
            dataSource->RemoveChild(data);                                                       // vtable +0x44
        }

        switch (column)
        {
        case C_name:
            tableModel->AppendCell(column, nullptr, matchMakingResult.getPlayerName());
            break;
        case C_matchToThem:
        case C_matchToYou:
        {
            // fld dword [percent]; fmul dword (100.0f); call __ftol; sprintf "%d%%"
            const X87::Rounder q;
            const float percent = column == C_matchToThem ? matchMakingResult.getPreferenceToProfileMatchPercent() : matchMakingResult.getProfileMatchPercent();
            char text[256];
            std::sprintf(text, "%d%%", static_cast<int>(q(static_cast<double>(percent) * 100.0)));
            tableModel->AppendCell(column, nullptr, Unicode::narrowToWide(text));
            break;
        }
        case C_time:
        {
            Unicode::String timeStamp;
            CuiUtils::FormatDate(timeStamp, static_cast<time_t>(matchMakingResult.getSystemTime()));
            tableModel->AppendCell(column, nullptr, timeStamp);
            break;
        }
        default:
            break;
        }
    }
    tableModel->fireColumnsChanged();
}
