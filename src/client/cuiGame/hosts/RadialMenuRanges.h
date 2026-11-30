// RadialMenuRanges.h -- RadialMenuManager::getRangeForMenuType and the table loader it runs on first use.
#ifndef SWG_CLIENT_CUIGAME_HOSTS_RADIALMENURANGES_H
#define SWG_CLIENT_CUIGAME_HOSTS_RADIALMENURANGES_H

#include <string>

class DataTable;

namespace RadialMenuRanges
{
    bool getRangeForMenuType(int menuType, float &range);
    // the client command a menu type runs (column 2 of the row) and whether it takes the menu's target (column 3); false when the table has no such row
    bool getCommandForMenuType(int menuType, std::string &command, bool &passesTarget);
    void load();
    int getRowCount();
    void reset();                                               // test support: forgets the loaded map
    // test support: fills the map from a table instead of the file
    void loadFromTable(const DataTable &table);
}

#endif
