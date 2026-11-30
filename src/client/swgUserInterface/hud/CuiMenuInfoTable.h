// CuiMenuInfoTable.h -- the label / cursor table of the radial menu item types: Cui::MenuInfoTypes::getLocalizedLabel looks the label up, the HUD's cursor of
// the hovered object the cursor.
#ifndef SWG_CLIENT_HUD_CUIMENUINFOTABLE_H
#define SWG_CLIENT_HUD_CUIMENUINFOTABLE_H

namespace Cui
{
    namespace MenuInfoTypes
    {
        struct LabelInfo
        {
            int type;                       // key.first
            unsigned int gameObjectType;    // key.second
            const char *stringKey;          // StringId("ui_radial", stringKey) is the label
            const char *cursorPath;         // the UIManager path of the cursor, null when the entry has none
        };

        extern const char *const cs_labelTable;            // "ui_radial"
        extern const char *const cs_unknownLabel;          // L"err": the label of a type the table does not know

        // null when the table has no entry for the type
        const LabelInfo *findLabelInfo(int type, unsigned int gameObjectType);
        // without the object: the cursor path of an entry (null: none)
        const char *getCursorPath(int type, unsigned int gameObjectType);
        int getLabelInfoCount();
        const LabelInfo *getLabelInfo(int index);
    }
}

#endif
