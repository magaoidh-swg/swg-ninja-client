// CellObjectHooks.cpp -- see CellObjectHooks.h.
#include "CellObjectHooks.h"

#include "CellObject.h"
#include "ClientObject.h"
#include "Fatal.h"
#include "Object.h"
#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "PortalProperty.h"
#include "SnapshotDiag.h"

Object *CellObjectHooks::createCellObject(int cellIndex)
{
    const ObjectTemplate *const cellTemplate = ObjectTemplateList::fetch("object/cell/shared_cell.iff");
    if (!cellTemplate)
        Fatal("CellObjectHooks::createCellObject: object/cell/shared_cell.iff does not load");
    Object *const object = cellTemplate->createObject();     // vtable slot 6
    cellTemplate->releaseReference();                        // vtable slot 2
    if (CellObject *const cellObject = dynamic_cast<CellObject *>(object))
        cellObject->setCell(cellIndex);
    return object;
}

void CellObjectHooks::cellObjectCreated(Object *cellObject)
{
    if (ClientObject *const clientObject = cellObject->asClientObject())
        clientObject->endBaselines();                         // vtable slot 31
}

// PortalProperty::setCreateCellObjectHookFunctions stores the two hooks, then loads the door style table itself (Portal::loadDoorStyleTable:
// datatables/appearance/door_style.iff, ExitChain "Portal::remove")
void CellObjectHooks::install()
{
    PortalProperty::setCreateCellObjectHookFunctions(&CellObjectHooks::createCellObject, &CellObjectHooks::cellObjectCreated);
}

// SnapshotInstall::install (the snapshot install sequence: these hooks, BuildingInteriorLayouts, the cell notification
// WorldSnapshot, ClientInteriorLayoutManager) had no caller -- SetupClientGame::install runs those steps itself -- and its cell notification
// binding duplicated InteriorBindings::install.  Removed.
