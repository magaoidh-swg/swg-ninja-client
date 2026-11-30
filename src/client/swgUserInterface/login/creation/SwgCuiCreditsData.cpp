// SwgCuiCreditsData.cpp -- see SwgCuiCreditsData.h.
#include "SwgCuiCreditsData.h"

#include "DataTable.h"
#include "Fatal.h"
#include "Iff.h"
#include "IffSource.h"
#include "StringId.h"
#include "UnicodeUtils.h"

#include <string>

namespace
{
    SwgCuiCreditsData::LineVector s_lines;
}

const char *const SwgCuiCreditsData::cs_dataFileName = "datatables/player/credits.iff";

void SwgCuiCreditsData::clear()                                                    // each line is destroyed
{
    s_lines.clear();
}

const SwgCuiCreditsData::LineVector &SwgCuiCreditsData::getLines()
{
    return s_lines;
}

void SwgCuiCreditsData::load()
{
    clear();

    Iff iff;
    if (!IffSource::open(cs_dataFileName, iff, true))                              // name, optional = true
    {
        Warning("Data file %s not available.", cs_dataFileName);
        return;
    }

    DataTable table;
    table.load(iff);
    if (table.getNumColumns() != ExpectedColumns)
    {
        Warning("SwgCuiCredits num columns %d != expected %d", table.getNumColumns(), static_cast<int>(ExpectedColumns));
        return;
    }

    const int rows = table.getNumRows();
    for (int row = 0; row < rows; ++row)
    {
        bool added = false;
        for (int column = 0; column < ExpectedColumns && !added; ++column)
        {
            const std::string &cell = table.getStringValue(column, row);
            if (cell.empty())
                continue;
            if (cell[0] == '@')
                s_lines.push_back(Line(column, StringId::decodeString(Unicode::narrowToWide(cell))));
            else if (cell.size() == 1 && cell[0] == '.')
                s_lines.push_back(Line(column, Unicode::narrowToWide(std::string(" "))));
            else
                s_lines.push_back(Line(column, Unicode::narrowToWide(cell)));
            added = true;
        }
        if (!added)
            s_lines.push_back(Line(EmptyLineColumn, Unicode::String()));
    }
}
