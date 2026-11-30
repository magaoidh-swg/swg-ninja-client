// ExamineSetup.h -- the examine part of SwgCuiMediatorFactorySetup::install.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_EXAMINE_EXAMINESETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_EXAMINE_EXAMINESETUP_H

class Object;
class SwgCuiExamine;

namespace ExamineSetup
{
    // Adds the "WS_Examine" constructor to the CuiMediatorFactory (it must be installed); a name that is already registered is left alone.  Call it in the position of
    // the Examine registration inside SwgCuiMediatorFactorySetup::install (after "WS_DataStorage", before "WS_ExpMonitorBox").
    void registerMediators();

    // The Examine menu command (the CuiActions handler, tail): CuiMediatorFactory::activateInWorkspace("WS_Examine", false, true), then
    // SwgCuiExamine::setObject(object).  Returns the window (null without a workspace / registration).  This is the entry the radial menu's EXAMINE entry
    // (CuiMenuInfoTypes::EXAMINE = 7, executed through CuiRadialMenuManager's executeMenuCommand action) calls.
    SwgCuiExamine *openExamine(Object *object);
}

#endif
