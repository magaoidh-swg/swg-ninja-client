// ExamineSetup.cpp -- see ExamineSetup.h.
#include "ExamineSetup.h"

#include "CuiMediatorFactory.h"
#include "Object.h"
#include "SwgCuiExamine.h"

void ExamineSetup::registerMediators()          // the "WS_Examine" registration of (Constructor<SwgCuiExamine>: get, create, createInto)
{
    if (CuiMediatorFactory::findConstructor(SwgCuiExamine::MediatorName))
        return;
    CuiMediatorFactory::addConstructor(SwgCuiExamine::MediatorName,
                                       new CuiMediatorFactory::Constructor<SwgCuiExamine>(SwgCuiExamine::PagePath, true));
}

SwgCuiExamine *ExamineSetup::openExamine(Object *object)          // inside the CuiActions handler
{
    SwgCuiExamine *const examine = dynamic_cast<SwgCuiExamine *>(CuiMediatorFactory::activateInWorkspace(SwgCuiExamine::MediatorName, false, true));
    if (examine)
        examine->setObject(object);
    return examine;
}
