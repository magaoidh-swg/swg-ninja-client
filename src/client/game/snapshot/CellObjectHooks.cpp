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
    Object *const object = cellTemplate->createObject();
    cellTemplate->releaseReference();
    if (CellObject *const cellObject = dynamic_cast<CellObject *>(object))
        cellObject->setCell(cellIndex);
    return object;
}

void CellObjectHooks::cellObjectCreated(Object *cellObject)
{
    if (ClientObject *const clientObject = cellObject->asClientObject())
        clientObject->endBaselines();
}

// stores the two hooks, then loads the door style table (datatables/appearance/door_style.iff, ExitChain "Portal::remove";
// here Portal::loadDoorStyleTable, called by PortalProperty::setCreateCellObjectHookFunctions itself)
void CellObjectHooks::install()
{
    PortalProperty::setCreateCellObjectHookFunctions(&CellObjectHooks::createCellObject, &CellObjectHooks::cellObjectCreated);
}

// SetupClientGame::install runs the snapshot install steps itself (these hooks, BuildingInteriorLayouts, the cell notification through
// InteriorBindings::install, WorldSnapshot, ClientInteriorLayoutManager); there is no separate snapshot install function.
