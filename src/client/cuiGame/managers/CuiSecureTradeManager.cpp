// CuiSecureTradeManager.cpp -- see CuiSecureTradeManager.h.
#include "CuiSecureTradeManager.h"

#include "ClientObject.h"
#include "ClientSecureTradeManager.h"
#include "CuiManagersHost.h"
#include "CuiStringVariablesManager.h"
#include "CuiSystemMessageManager.h"
#include "NetworkId.h"
#include "StringId.h"

void CuiSecureTradeManager::initiateTrade(const NetworkId &player, const NetworkId &item)
{
    if (!ClientSecureTradeManager::initiateTrade(player, item, false))
        return;

    ClientObject *const object = CuiManagersHost::get().findClientObject(player);   // CachedNetworkId(player).getObject
    if (!object)
        return;

    static const StringId requestSent("ui_trade", "request_sent_prose");
    Unicode::String text;
    CuiStringVariablesManager::process(requestSent, object->getLocalizedName(), Unicode::String(), Unicode::String(), text);
    CuiSystemMessageManager::sendFakeSystemMessage(text, false);
}
