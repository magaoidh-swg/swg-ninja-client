// UITableTypes.h -- the cell types and cell layout flags of the UI table.
#ifndef SWG_CLIENT_UIDATA_UITABLETYPES_H
#define SWG_CLIENT_UIDATA_UITABLETYPES_H

namespace UITableTypes
{
    enum CellType
    {
        CT_none = 0,
        CT_text = 1,
        CT_image = 2,
        CT_bool = 3,
        CT_widget = 4,
        CT_integer = 5,
        CT_percent = 6,
        CT_float = 7,
        CT_numTypes = 8
    };

    // 12 * type (case-insensitively matched against the "Type" property of a column data source)
    inline const char *cellTypeName(int type)
    {
        static const char *const names[CT_numTypes] = { "none", "text", "image", "bool", "widget", "integer", "percent", "float" };
        return names[type];
    }
}

namespace UITableFlags
{
    // horizontal justification and vertical alignment bits of a column's "Flags" property (hexadecimal)
    const int LeftHorizontalJustified = 1;
    const int RightHorizontalJustified = 2;
    const int CenterHorizontalJustified = 4;
    const int TopVerticalAligned = 8;
    const int CenterVerticalAligned = 16;
    const int BottomVerticalAligned = 32;
}

#endif
