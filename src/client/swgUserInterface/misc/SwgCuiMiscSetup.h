// SwgCuiMiscSetup.h -- the registrations of the small screens (News, the IME indicators) in SwgCuiMediatorFactorySetup::install.
// "News" -> "/News" (SwgCuiNews, Constructor vtable) and "WS_IMEIndicator" -> "/pda.ime" (SwgCuiIMEIndicator, a workspace window).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_MISC_SWGCUIMISCSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_MISC_SWGCUIMISCSETUP_H

namespace SwgCuiMiscSetup
{
    struct MediatorNames
    {
        static const char *const News;                 // "News"
        static const char *const IMEIndicator;         // "WS_IMEIndicator"
        static const char *const IMEIndicatorSpace;    // "WS_IMEIndicatorSpace" (the last registration)
    };

    void installMediators();                           // idempotent: a name that already has a constructor keeps it
}

#endif
