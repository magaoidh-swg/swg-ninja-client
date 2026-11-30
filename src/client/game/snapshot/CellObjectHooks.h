// CellObjectHooks.h -- the cell object factory of the PortalProperty and its "created" hook.
//
#ifndef SWG_CLIENT_GAME_SNAPSHOT_CELLOBJECTHOOKS_H
#define SWG_CLIENT_GAME_SNAPSHOT_CELLOBJECTHOOKS_H

class Object;

namespace CellObjectHooks
{
    Object *createCellObject(int cellIndex);
    void cellObjectCreated(Object *cellObject);
    void install();
}

#endif
