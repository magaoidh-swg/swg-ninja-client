// CuiPopupHelpData.h -- one entry of the "PopupHelp" data source of a page: the widget the help text points at, the (localised) text, where the balloon prefers to sit and two
// scripts run before / after it is shown.
#ifndef SWG_CLIENT_USERINTERFACE_CUIPOPUPHELPDATA_H
#define SWG_CLIENT_USERINTERFACE_CUIPOPUPHELPDATA_H

#include "UIString.h"

#include <string>

class UIData;

class CuiPopupHelpData
{
public:
    enum DesiredPosition
    {
        DP_nw,       // 0
        DP_ne,       // 1
        DP_sw,       // 2
        DP_se,       // 3
        DP_count     // 4: not a position (an unknown name in the data)
    };

    struct DesiredPositionNames
    {
        static const std::string nw;       // text
        static const std::string ne;
        static const std::string sw;
        static const std::string se;
    };

    static DesiredPosition findPositionByName(const std::string &name);        // nw 0, ne 1, sw 2, se 3 (exact, case sensitive), else 4

    CuiPopupHelpData();
    explicit CuiPopupHelpData(const UIData &data);
    void loadFromData(const UIData &data);

    std::string widgetPath;                                                     // +00
    UIString localText;                                                         // +0c
    DesiredPosition desiredPosition;                                            // +18
    UIString scriptPre;                                                         // +1c
    UIString scriptPost;                                                        // +28
};

#endif
