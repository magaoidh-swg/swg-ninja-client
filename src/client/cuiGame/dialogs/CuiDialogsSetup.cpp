// CuiDialogsSetup.cpp -- see CuiDialogsSetup.h.
#include "CuiDialogsSetup.h"

#include "CuiBackdrop.h"
#include "CuiColorPicker.h"
#include "CuiHueObject.h"
#include "CuiInputBox.h"
#include "CuiKeypad.h"
#include "CuiMediatorFactory.h"
#include "CuiNotepad.h"
#include "CuiTransfer.h"
#include "CuiTransition.h"

const char *const CuiDialogsSetup::MediatorNames::Backdrop = "Backdrop";
const char *const CuiDialogsSetup::MediatorNames::ColorPicker = "ColorPicker";
const char *const CuiDialogsSetup::MediatorNames::Keypad = "Keypad";
const char *const CuiDialogsSetup::MediatorNames::HueObject = "HueObject";
const char *const CuiDialogsSetup::MediatorNames::Transfer = "Transfer";
const char *const CuiDialogsSetup::MediatorNames::Transition = "Transition";
const char *const CuiDialogsSetup::MediatorNames::InputBox = "InputBox";
const char *const CuiDialogsSetup::MediatorNames::SetName = "SetName";
const char *const CuiDialogsSetup::MediatorNames::Notepad = "Notepad";

namespace
{
    const char *const cs_unused = "DO NOT USE";

    template <typename T> void add(const char *name, const char *path, bool duplicateOnly = false)
    {
        if (CuiMediatorFactory::findConstructor(name))
            return;
        CuiMediatorFactory::addConstructor(name, new CuiMediatorFactory::Constructor<T>(path, duplicateOnly));
    }
}

void CuiDialogsSetup::installMediators()
{
    add<CuiBackdrop>(MediatorNames::Backdrop, "/Back");
    add<CuiColorPicker>(MediatorNames::ColorPicker, cs_unused);
    add<CuiKeypad>(MediatorNames::Keypad, cs_unused);
    add<CuiHueObject>(MediatorNames::HueObject, cs_unused);
    add<CuiTransfer>(MediatorNames::Transfer, cs_unused);
    // as in the original, these four are not "DO NOT USE" pages
    // Transition -> "/trans" (not a workspace window), InputBox and SetName -> "/pda.inputbox", Notepad -> "/pda.notepad" (workspace windows, duplicateOnly)
    add<CuiTransition>(MediatorNames::Transition, "/trans");
    add<CuiInputBox>(MediatorNames::InputBox, "/pda.inputbox", true);
    add<CuiSetName>(MediatorNames::SetName, "/pda.inputbox", true);
    add<CuiNotepad>(MediatorNames::Notepad, "/pda.notepad", true);
}
