// SwgCuiImageDesignerSetup.h -- the CuiMediatorFactory registrations of the screens of this package.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_IMAGEDESIGNER_SWGCUIIMAGEDESIGNERSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_IMAGEDESIGNER_SWGCUIIMAGEDESIGNERSETUP_H

namespace SwgCuiImageDesignerSetup
{
    struct MediatorNames
    {
        static const char *const Designer;     // "WS_ImageDesignerDesigner"
        static const char *const Recipient;    // "WS_ImageDesignerRecipient"
    };

    void installMediators();     // idempotent: a name that is already registered is left alone
}

#endif
