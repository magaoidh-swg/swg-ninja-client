// SwgCuiCharacterTable.cpp -- see SwgCuiCharacterTable.h.
#include "SwgCuiCharacterTable.h"

#include "SwgCuiCharacterHost.h"
#include "UIData.h"
#include "UITableModelDefault.h"
#include "UIWidget.h"

UITableModelDefault *SwgCuiCharacterTable::begin(UIWidget &table)
{
    UITableModelDefault *const model = SwgCuiCharacterHost::get().tableGetModel(table);     // *(table + 0x120)
    if (!model)
        return nullptr;
    model->Attach(nullptr);                                                                  // vtable +0x10
    SwgCuiCharacterHost::get().tableSetModel(table, nullptr);
    model->ClearData();
    return model;
}

void SwgCuiCharacterTable::end(UIWidget &table, UITableModelDefault *model, bool sort, int sortColumn)
{
    if (!model)
        return;
    SwgCuiCharacterHost::get().tableSetModel(table, model);
    model->Detach(nullptr);                                                                  // vtable +0x14
    if (sort)
        model->sortOnColumn(sortColumn, UITableModel::SD_up);
}

UIData *SwgCuiCharacterTable::appendCell(UITableModelDefault &model, int column, const char *name, const Unicode::String &text, const Unicode::String *tooltip)
{
    UIData *const cell = model.AppendCell(column, name, text);
    if (cell && tooltip)
        cell->SetProperty(UITableModelDefault::DataProperties::LocalTooltip, *tooltip);      // vtable +0x2c
    return cell;
}
