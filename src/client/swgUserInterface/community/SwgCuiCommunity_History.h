// SwgCuiCommunity_History.h -- the "History" page of the community window: a table of the matches the match making manager announced (player, the two match
// percentages and when the match was found).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_SWGCUICOMMUNITY_HISTORY_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_SWGCUICOMMUNITY_HISTORY_H

#include "MatchMakingManager.h"
#include "SwgCuiCommunity.h"

class MatchMakingResult;
class UITable;
namespace MessageDispatch { class Callback; }

class SwgCuiCommunity::History : public CuiMediator, public UIEventCallback
{
public:
    enum Column
    {
        C_name = 0,
        C_matchToThem = 1,    // MatchMakingResult::getPreferenceToProfileMatchPercent
        C_matchToYou = 2,     // MatchMakingResult::getProfileMatchPercent
        C_time = 3,           // CuiUtils::FormatDate of MatchMakingResult::getSystemTime
        C_count = 4
    };

    static const int s_historyCountMax = 100;                                            // the immediate

    History(UIPage &page, const SwgCuiCommunity &communityMediator);

    void onMatchFound(const MatchMakingResult &matchMakingResult);

    UITable *getHistoryTable() const { return m_historyTable; }

protected:
    virtual ~History();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    History(const History &);
    History &operator=(const History &);

    const SwgCuiCommunity &m_communityMediator;                                           // +0x88
    MessageDispatch::Callback *m_callBack;                                                // +0x8c
    UITable *m_historyTable;                                                              // +0x90 "TableHistory"
};

#endif
