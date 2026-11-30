// CuiDialogsSetup.h -- the mediator factory registrations of the generic dialogs, in the order SwgCuiMediatorFactorySetup::install makes them.
#ifndef SWG_CLIENT_CUIGAME_DIALOGS_CUIDIALOGSSETUP_H
#define SWG_CLIENT_CUIGAME_DIALOGS_CUIDIALOGSSETUP_H

namespace CuiDialogsSetup
{
    struct MediatorNames
    {
        static const char *const Backdrop;
        static const char *const ColorPicker;
        static const char *const Keypad;
        static const char *const HueObject;
        static const char *const Transfer;
        static const char *const Transition;
        static const char *const InputBox;
        static const char *const SetName;
        static const char *const Notepad;
    };

    // adds the nine constructors to the CuiMediatorFactory (it must be installed); a name that is already registered is left alone
    void installMediators();
}

#endif
