// SwgCuiAuctionTransactions.h -- the small pieces the buy / bid / details / sell / vendor windows of this library share.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONTRANSACTIONS_H
#define SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONTRANSACTIONS_H

#include "CuiMessageBox.h"
#include "UIString.h"

namespace SwgCuiAuctionTransactions
{
    // Cui::MenuInfoTypes::TERMINAL_AUCTION_USE: the argument of RadialMenuManager::getRangeForMenuType in every performActivate (0x2d)
    const int c_menuTypeTerminalAuctionUse = 0x2d;

    // GameObjectTypes of the items the bid and buy windows warn about (container contents cannot be viewed before the purchase):
    // 0x2005 (GOT_misc_container) and 0x2015 (GOT_misc_container_wearable), the two constants
    const int c_gotMiscContainer = 0x2005;
    const int c_gotMiscContainerWearable = 0x2015;

    inline bool isContainerItemType(int itemType) { return itemType == c_gotMiscContainer || itemType == c_gotMiscContainerWearable; }

    // CuiMessageBox::createInfoBox(text, 0, true): the box is modal; a client without the /MsgBox page gets no box (the original always has one)
    inline CuiMessageBox *infoBox(const UIString &text) { return CuiMessageBox::createInfoBox(text, nullptr, true); }
}

#endif
