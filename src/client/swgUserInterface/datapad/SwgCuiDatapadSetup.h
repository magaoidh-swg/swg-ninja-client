// SwgCuiDatapadSetup.h -- the mediator registrations of the datapad screens, in the order SwgCuiMediatorFactorySetup::install makes them.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIDATAPADSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIDATAPADSETUP_H

namespace SwgCuiDatapadSetup
{
    void registerMediators();    // idempotent: a name that is already registered is left alone
}

#endif
