// W821Support.h -- TEST-ONLY helpers of the ground HUD and chat window tests: a page loader that knows the real Data / Text / Image / Textbox / Button widgets, and string helpers.
#ifndef SWG_TESTS_HUDGROUNDCHAT_SUPPORT_H
#define SWG_TESTS_HUDGROUNDCHAT_SUPPORT_H

#include "UIBaseObject.h"
#include "UIButton.h"
#include "UIData.h"
#include "UIImage.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UIString.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UIWidget.h"

#include <cstring>
#include <string>

namespace W821
{
    class Loader : public UILoader
    {
    public:
        Loader()
        {
            AddToken("Data", &m_data);
            AddToken("Text", &m_text);
            AddToken("Textbox", &m_textbox);
            AddToken("Image", &m_image);
            AddToken("Button", &m_button);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UITextbox> m_textbox;
        UIStandardLoader<UIImage> m_image;
        UIStandardLoader<UIButton> m_button;
    };

    inline UIPage *loadPage(const std::string &doc, const char *pageName)
    {
        Loader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        UIBaseObject *root = tops.front();
        return root ? dynamic_cast<UIPage *>(pageName ? root->GetObjectFromPath(pageName) : root) : nullptr;
    }

    inline UIString W(const char *s) { return UIString(s, s + std::strlen(s)); }
    inline std::string N(const UIString &s)
    {
        std::string r;
        for (size_t i = 0; i < s.size(); ++i)
            r += static_cast<char>(s[i]);
        return r;
    }

    // one status bar page (the layout of the retail "SwgCuiMfdStatusBar" pages: a frame page holding the bar parts)
    inline std::string barXml(const char *name, const char *width = "200")
    {
        std::string s = "<Page Name='";
        s += name;
        s += "' Size='";
        s += width;
        s += ",20'><Data Name='CodeData' ValueText='ValueText' current='frame.current' currentMax='frame.currentMax' recentMax='frame.recentMax' "
             "recentCurrent='frame.recentCurrent' normalMax='frame.normalMax' currentTick='frame.currentTick'/><Text Name='ValueText' Size='50,20'/>"
             "<Page Name='frame' Size='";
        s += width;
        s += ",20'><Page Name='current' Size='0,20'/><Page Name='currentMax' Size='0,20'/><Page Name='recentMax' Size='0,20'/><Page Name='recentCurrent' Size='0,20'/>"
             "<Page Name='normalMax' Size='0,20'/><Page Name='currentTick' Size='4,20'/></Page></Page>";
        return s;
    }

    inline UIPage *child(UIPage &page, const char *path) { return dynamic_cast<UIPage *>(page.GetObjectFromPath(path)); }
}

#endif
