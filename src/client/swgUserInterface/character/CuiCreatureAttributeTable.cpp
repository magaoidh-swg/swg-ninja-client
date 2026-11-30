// CuiCreatureAttributeTable.cpp -- see CuiCreatureAttributeTable.h.
#include "CuiCreatureAttributeTable.h"

#include "UIData.h"
#include "UIPage.h"
#include "UITable.h"
#include "UITableModel.h"
#include "UITableModelDefault.h"
#include "UIText.h"
#include "UIUtils.h"
#include "UIWidget.h"

namespace
{
    const long kBarScale = 1300;                   // 0x514: the bar widths are value * width / 1300

    UIString formatLong(long value)
    {
        UIString s;
        UIUtils::FormatLong(s, value);
        return s;
    }

    void setCellText(UITableModelDefault &model, int row, int col, const UIString &text)
    {
        if (UIData *const data = model.GetCellDataLogical(row, col))
            data->SetProperty(UITableModelDefault::DataProperties::Value, text);   // vtable +0x2c
    }

    void setChildWidth(UIWidget &bar, const char *name, long width)
    {
        if (UIWidget *const child = dynamic_cast<UIWidget *>(bar.GetChild(name)))   // vtable +0x4c, dynamic_cast to UIWidget
            child->SetWidth(width);                                             // vtable +0x7c
    }
}

CuiCreatureAttributeTable::CuiCreatureAttributeTable(UIPage &page)
: CuiMediator("CuiCreatureAttributeTable", page),
  UIEventCallback(),
  m_table(nullptr),
  m_text(nullptr),
  m_selectedRow(0),
  m_showMaximum(false)
{
    getCodeDataObject(TUITable, m_table, "table", false);
    getCodeDataObject(TUIText, m_text, "text", false);
    registerMediatorObject(*m_table, true);
}

// per attribute row the value text, the bar, the wounds, the modifier (maximum - unmodified maximum + encumbrance) and the encumbrance
void CuiCreatureAttributeTable::update(const Values &values)
{
    UITableModelDefault *const model = dynamic_cast<UITableModelDefault *>(m_table->GetTableModel());   // table +0x120
    if (!model)
        return;
    for (int row = 0; row < AttributeCount; ++row)
    {
        const int value = values.value[row];                                    // +0x410[row]
        const int wounds = values.wounds[row];                                  // +0x4b8[row]
        const int maximum = values.maximum[row];                                // +0x448[row]
        const int woundedMaximum = maximum - wounds;
        // the six secondary attributes show the encumbrance of their pool (bonus vector +0x504[row / 3]); the three pools (0, 3, 6) show none
        const int encumbrance = (row == 0 || row == 3 || row == 6) ? 0 : values.encumbrance[row / 3];
        const int modifier = maximum - values.unmodifiedMaximum[row] + encumbrance;   // +0x448 - +0x480 + encumbrance

        UIString text = formatLong(value);
        if (m_showMaximum)
        {
            text += UIUnicode::narrowToWide(" / ");
            text += formatLong(woundedMaximum);
        }
        setCellText(*model, row, 1, text);

        UIWidget *bar = nullptr;
        model->GetValueAtWidget(row, 2, bar);                                   // vtable +0x80
        if (bar)
        {
            bar->SetProperty(UITableModel::DataProperties::WidgetValue, formatLong(value));
            const long width = bar->GetWidth();                                 // +0x34
            setChildWidth(*bar, "maxvalue", width * maximum / kBarScale);
            setChildWidth(*bar, "currentmaxvalue", width * woundedMaximum / kBarScale);
            setChildWidth(*bar, "value", width * value / kBarScale);
        }

        const int columns = model->GetColumnCount();
        if (columns > 3)
            setCellText(*model, row, 3, formatLong(wounds));
        if (columns > 4)
            setCellText(*model, row, 4, formatLong(modifier));
        if (columns > 5)
            setCellText(*model, row, 5, formatLong(encumbrance));
    }
    model->fireDataChanged();
}
