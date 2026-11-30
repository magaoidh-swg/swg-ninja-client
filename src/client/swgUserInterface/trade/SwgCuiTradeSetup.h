// SwgCuiTradeSetup.h -- the CuiMediatorFactory registrations of the screens of this package.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_TRADE_SWGCUITRADESETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_TRADE_SWGCUITRADESETUP_H

namespace SwgCuiTradeSetup
{
    struct MediatorNames
    {
        static const char *const Trade;               // "WS_Trade"
        static const char *const ResourceSplitter;    // "ResourceSplitter"
    };

    void installMediators();     // idempotent: a name that is already registered is left alone
}

#endif
