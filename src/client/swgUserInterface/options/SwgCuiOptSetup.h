// SwgCuiOptSetup.h -- the mediator factory registration of the options window.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_OPTIONS_SWGCUIOPTSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_OPTIONS_SWGCUIOPTSETUP_H

namespace SwgCuiOptSetup
{
    extern const char *const MediatorName;       // "WS_Opt"
    extern const char *const PagePath;           // "/Opt.OptMain"

    // adds the constructor to the CuiMediatorFactory (it must be installed); a name that is already registered is left alone
    void installMediators();
}

#endif
