// SwgCuiCharacterTable.h -- the "replace every row of a two column table" sequence the skills screens run.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUICHARACTERTABLE_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUICHARACTERTABLE_H

#include "Unicode.h"

#include <string>

class UITableModelDefault;
class UIWidget;
class UIData;

namespace SwgCuiCharacterTable
{
    // the prologue: returns the table's model, emptied, or nullptr (reported UNIMPLEMENTED by the host) when the table has none
    UITableModelDefault *begin(UIWidget &table);
    // the epilogue; `sort` is false for the tables the original does not sort (stops after the UITable call); `sortColumn` is the column sorted on
    void end(UIWidget &table, UITableModelDefault *model, bool sort = true, int sortColumn = 0);
    // AppendCell(column, name, text) and, when `tooltip` is given, the LocalTooltip property of that cell
    UIData *appendCell(UITableModelDefault &model, int column, const char *name, const Unicode::String &text, const Unicode::String *tooltip = nullptr);
}

#endif
