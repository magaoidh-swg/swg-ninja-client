// CuiPopupHelpData.cpp -- see CuiPopupHelpData.h.
#include "CuiPopupHelpData.h"

#include "UIData.h"

const std::string CuiPopupHelpData::DesiredPositionNames::nw = "nw";
const std::string CuiPopupHelpData::DesiredPositionNames::ne = "ne";
const std::string CuiPopupHelpData::DesiredPositionNames::sw = "sw";
const std::string CuiPopupHelpData::DesiredPositionNames::se = "se";

CuiPopupHelpData::DesiredPosition CuiPopupHelpData::findPositionByName(const std::string &name)
{
    // the original compares the length and then the bytes against the four statics in the order nw, ne, sw, se
    if (name == DesiredPositionNames::nw)
        return DP_nw;
    if (name == DesiredPositionNames::ne)
        return DP_ne;
    if (name == DesiredPositionNames::sw)
        return DP_sw;
    if (name == DesiredPositionNames::se)
        return DP_se;
    return DP_count;
}

CuiPopupHelpData::CuiPopupHelpData()
: widgetPath(),
  localText(),
  desiredPosition(DP_nw),
  scriptPre(),
  scriptPost()
{
}

CuiPopupHelpData::CuiPopupHelpData(const UIData &data)
: widgetPath(),
  localText(),
  desiredPosition(DP_nw),
  scriptPre(),
  scriptPost()
{
    loadFromData(data);
}

void CuiPopupHelpData::loadFromData(const UIData &data)
{
    static const UILowerString prop_widget("Widget");
    static const UILowerString prop_localText("LocalText");
    static const UILowerString prop_text("Text");
    static const UILowerString prop_desiredPosition("DesiredPosition");
    static const UILowerString prop_scriptPre("ScriptPre");
    static const UILowerString prop_scriptPost("ScriptPost");

    data.GetPropertyNarrow(prop_widget, widgetPath);

    // the text: "LocalText", else "Text" (no complaint when both are missing)
    if (!data.GetProperty(prop_localText, localText))                       // vtable +0x34
        data.GetProperty(prop_text, localText);

    std::string positionName;
    if (data.GetPropertyNarrow(prop_desiredPosition, positionName))
        desiredPosition = findPositionByName(positionName);

    data.GetProperty(prop_scriptPre, scriptPre);
    data.GetProperty(prop_scriptPost, scriptPost);
}
