// CuiTextManager.cpp -- see CuiTextManager.h.
#include "CuiTextManager.h"

#include "CuiObjectTextManager.h"
#include "PlayerObject.h"
#include "UICanvas.h"
#include "UIImage.h"
#include "UIImageStyle.h"
#include "UIText.h"
#include "UITextStyle.h"
#include "UITextStyleManager.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cstdio>
#include <map>

namespace
{
    typedef std::multimap<float, CuiTextManager::TextInfo> TextMap;
    typedef std::map<int, UITextStyle *> FontMap;
    const int cs_weights = 2;                          // "default_" and "bold_": the two font maps

    CuiTextManager::Services s_services;
    bool s_installed = false;
    TextMap *s_textMap = nullptr;
    FontMap *s_fontMaps[cs_weights] = { nullptr, nullptr };
    UIText *s_text = nullptr;
    UIImage *s_image = nullptr;
    UIImage *s_image2 = nullptr;
    int s_screenWidth = 0;
    int s_screenHeight = 0;
    int s_rendered = 0;
    CuiTextManager::DrawFunction s_testDraw = nullptr;

    const float cs_distanceSoft = 192.0f;               // 0x43400000
    const float cs_distanceRange = 64.0f;
    const float cs_distanceSoftRecip = 1.0f / 192.0f;
    const float cs_distanceRangeRecip = 1.0f / 64.0f;

    void queryScreenSize(int &width, int &height)
    {
        if (s_services.getRenderTargetSize)
            s_services.getRenderTargetSize(width, height);
        else
            CuiOverlay::CuiOverlayHost::get().getRenderTargetSize(width, height);
    }

    bool adminFlag() { return s_services.isAdmin ? s_services.isAdmin() : PlayerObject::getHasAdminCommand(); }

    UIColor adminColor() { return s_services.getAdminMarkColor ? s_services.getAdminMarkColor() : UIColor::yellow; }
    UIColor statusColor() { return s_services.getStatusColor ? s_services.getStatusColor() : UIColor::red; }

    void drawText(UICanvas &canvas, const CuiTextManager::TextInfo &info, UITextStyle &style);
}

CuiTextManager::Services &CuiTextManager::services() { return s_services; }

CuiTextManager::TextInfo::TextInfo(const Unicode::String &str, float normalizedDistance, const TextChatInfo &chat, const TextEnqueueInfo &info)
    : m_str(str), m_pt(static_cast<long>(info.screenVect.x), static_cast<long>(info.screenVect.y)), m_info(info), m_chatInfo(chat)
{
    m_info.worldDistance = normalizedDistance;
}

void CuiTextManager::install()
{
    if (s_installed)
        return;
    s_textMap = new TextMap;

    static const char *const prefixes[cs_weights] = { "default_", "bold_" };
    for (int weight = 0; weight < cs_weights; ++weight)
    {
        s_fontMaps[weight] = new FontMap;
        for (int size = 12; size < 35; ++size)
        {
            char suffix[16];
            std::snprintf(suffix, sizeof(suffix), "%d", size);
            if (UITextStyle *const style = UITextStyleManager::GetInstance().GetTextStyle(UINarrowString(prefixes[weight]) + suffix))
                s_fontMaps[weight]->insert(std::make_pair(size, style));
        }
    }

    s_text = new UIText;
    s_text->SetAlignment(1);                           // centred
    s_text->SetPreLocalized(true);
    s_text->Attach(nullptr);
    s_image = new UIImage;
    s_image->Attach(nullptr);
    s_image2 = new UIImage;
    s_image2->Attach(nullptr);
    s_installed = true;
}

void CuiTextManager::remove()
{
    delete s_textMap;                                  // the free
    s_textMap = nullptr;
    for (int weight = 0; weight < cs_weights; ++weight)
    {
        delete s_fontMaps[weight];
        s_fontMaps[weight] = nullptr;
    }
    if (s_image)
        s_image->Detach(nullptr);
    if (s_image2)
        s_image2->Detach(nullptr);
    if (s_text)
        s_text->Detach(nullptr);
    s_image = nullptr;
    s_image2 = nullptr;
    s_text = nullptr;
    s_installed = false;
}

bool CuiTextManager::isInstalled() { return s_installed; }

void CuiTextManager::resetQueue()
{
    if (s_textMap)
        s_textMap->clear();
}

void CuiTextManager::enqueueText(const Unicode::String &str, const TextEnqueueInfo &info)
{
    if (!s_textMap)
    {
        CuiOverlay::CuiOverlayHost::get().reportUnimplemented("CuiTextManager::enqueueText: the text manager is not installed, the text is dropped");
        return;
    }
    s_textMap->insert(std::make_pair(info.screenVect.z, TextInfo(str, info.worldDistance, TextChatInfo(), info)));
}

// red heavy text of size 3 at the middle of the screen, 180 down.  The width is the one the last render cached (no query), and the
// queued TextInfo (the second one the function builds, [ebp-0x130]) keeps the distance of the enqueue info, 0 (the first one, distance 1, is dead)
void CuiTextManager::showSystemStatusString(const Unicode::String &str)
{
    if (!s_textMap)
        return;
    const int width = s_screenWidth;
    TextEnqueueInfo info;
    info.screenVect = Vector(static_cast<float>(width / 2), 180.0f, 0.0f);
    info.worldDistance = 0.0f;
    info.opacity = 1.0f;
    info.backgroundOpacity = 0.0f;
    info.textColor = statusColor();
    info.textWeight = TextEnqueueInfo::TW_heavy;
    info.textSize = 3.0f;
    s_textMap->insert(std::make_pair(info.screenVect.z, TextInfo(str, info.worldDistance, TextChatInfo(), info)));
}

// map::lower_bound: the first size not below the height, else the biggest
UITextStyle *CuiTextManager::getTextStyle(long height, const TextEnqueueInfo &info)
{
    int weight = info.textWeight;
    if (weight < 0)
        weight = 0;
    if (weight >= cs_weights)
        weight = cs_weights - 1;
    const FontMap *const fonts = s_fontMaps[weight];
    if (!fonts || fonts->empty())
        return nullptr;
    FontMap::const_iterator i = fonts->lower_bound(static_cast<int>(height));
    if (i == fonts->end())
        --i;
    return i->second;
}

// the default enqueue info (weight 0)
UITextStyle *CuiTextManager::getTextStyle(long height) { return getTextStyle(height, TextEnqueueInfo()); }

void CuiTextManager::renderPlainText(UICanvas &canvas, const TextInfo &info, UITextStyle &style)
{
    if (s_testDraw)
    {
        s_testDraw(canvas, info, style);
        return;
    }
    drawText(canvas, info, style);
}

namespace
{
    void drawText(UICanvas &canvas, const CuiTextManager::TextInfo &info, UITextStyle &style)
    {
        if (!s_text || !s_image || !s_image2)
            return;
        s_text->SetTextColor(info.m_info.textColor);
        s_text->SetBackgroundOpacity(info.m_info.backgroundOpacity);
        s_text->SetMargin(UIRect(4, 4, 4, 4));
        s_text->SetTextStyle(&style);
        s_text->SetLocalText(UIString(info.m_str.begin(), info.m_str.end()));
        s_text->SizeToContent();

        if (info.m_info.imageStyle)
        {
            s_image->SetStyle(info.m_info.imageStyle);
            s_image->SetSize(info.m_info.imageStyle->GetSize());
        }
        else
            s_image->SetStyle(nullptr);
        if (info.m_info.imageStyle2)
        {
            s_image2->SetStyle(info.m_info.imageStyle2);
            s_image2->SetSize(info.m_info.imageStyle2->GetSize());
        }
        else
            s_image2->SetStyle(nullptr);

        const int headOffset = CuiObjectTextManager::getObjectHeadPointOffset(info.m_info.id, nullptr);

        const UISize &textSize = s_text->GetSize();
        const UISize &imageSize = s_image->GetSize();
        const long upperLeftX = info.m_pt.x - (textSize.x + imageSize.x) / 2;
        const long upperY = (info.m_pt.y - textSize.y) + headOffset;
        const long actualX = upperLeftX + s_image->GetSize().x;
        const long upperRightX = s_text->GetSize().x + actualX;
        if (info.m_info.updateOffset)
            CuiObjectTextManager::setObjectHeadPointOffset(info.m_info.id, static_cast<int>(upperY - info.m_pt.y));

        canvas.PushState();
        canvas.ModifyOpacity(info.m_info.opacity);
        if (info.m_info.imageStyle)
        {
            canvas.PushState();
            canvas.Translate(UIPoint(upperLeftX, upperY));
            s_image->Render(canvas);
            canvas.PopState();
        }
        if (info.m_info.imageStyle2)
        {
            canvas.PushState();
            canvas.Translate(UIPoint(upperRightX, upperY));
            s_image2->Render(canvas);
            canvas.PopState();
        }
        canvas.Translate(UIPoint(actualX, upperY));
        s_text->SetLocation(UIPoint(actualX, upperY), false);
        s_text->Render(canvas);
        canvas.PopState();
    }
}

void CuiTextManager::render(UICanvas &canvas)
{
    if (!s_installed)
        return;
    const float oldOpacity = canvas.GetOpacity();
    queryScreenSize(s_screenWidth, s_screenHeight);
    s_rendered = 0;

    // the "GOD MODE" mark while the command list holds "admin"
    if (adminFlag())
    {
        static TextInfo *s_god = nullptr;
        if (!s_god)
        {
            TextEnqueueInfo info;
            info.screenVect = Vector(0.0f, 200.0f, 0.0f);
            info.worldDistance = 0.0f;
            info.opacity = 1.0f;
            info.backgroundOpacity = 0.0f;
            info.textColor = adminColor();
            info.textWeight = TextEnqueueInfo::TW_heavy;
            info.textSize = 3.0f;
            s_god = new TextInfo(Unicode::narrowToWide("GOD MODE"), 1.0f, TextChatInfo(), info);
        }
        s_god->m_pt.x = s_screenWidth / 2;
        s_god->m_info.screenVect.x = static_cast<float>(s_god->m_pt.x);
        if (UITextStyle *const style = getTextStyle(20, s_god->m_info))
        {
            canvas.SetOpacity(1.0f);
            renderPlainText(canvas, *s_god, *style);
            ++s_rendered;
        }
    }

    if (s_textMap && !s_textMap->empty())
    {
        canvas.SetClip(UIRect(0, 0, s_screenWidth, s_screenHeight));
        const float fontFactor = s_services.getObjectNameFontSizeFactor ? s_services.getObjectNameFontSizeFactor() : 1.0f;
        for (TextMap::reverse_iterator it = s_textMap->rbegin(); it != s_textMap->rend(); ++it)
        {
            const TextInfo &info = it->second;
            if (info.m_str.empty())
                continue;
            const float distance = info.m_info.worldDistance;                // already normalised by the enqueue
            // x87: -(d - 192) * recip is rounded to a float once ([ebp-0x14]), clamped to 0 .. 1, then (s * 11 + 9) * textSize * fontFactor is
            // truncated (__ftol) without intermediate rounding; double keeps the float operands exact up to the last product
            const float scale = std::min(1.0f, std::max(0.0f, static_cast<float>(-(static_cast<double>(distance) - static_cast<double>(cs_distanceSoft)) *
                                                                                  static_cast<double>(cs_distanceSoftRecip))));
            const int size = static_cast<int>((static_cast<double>(scale) * 11.0 + 9.0) * static_cast<double>(info.m_info.textSize) * static_cast<double>(fontFactor));
            UITextStyle *const style = getTextStyle(size, info.m_info);
            if (!style)
                continue;
            float opacity = oldOpacity;
            if (distance > cs_distanceSoft)
                opacity = static_cast<float>((static_cast<double>(cs_distanceRange) - (static_cast<double>(distance) - static_cast<double>(cs_distanceSoft))) *
                                             static_cast<double>(cs_distanceRangeRecip) * static_cast<double>(oldOpacity));
            canvas.SetOpacity(opacity);
            if (!info.m_chatInfo.isChatBubble)                               // the bubbles are CuiChatBubbleManager's
            {
                renderPlainText(canvas, info, *style);
                ++s_rendered;
            }
        }
    }
    canvas.SetOpacity(oldOpacity);
}

size_t CuiTextManager::getQueueSize() { return s_textMap ? s_textMap->size() : 0; }
const std::multimap<float, CuiTextManager::TextInfo> &CuiTextManager::getQueue()
{
    static const TextMap empty;
    return s_textMap ? *s_textMap : empty;
}
int CuiTextManager::getFontCount(int weight) { return (weight >= 0 && weight < cs_weights && s_fontMaps[weight]) ? static_cast<int>(s_fontMaps[weight]->size()) : 0; }
int CuiTextManager::getRenderedCount() { return s_rendered; }
void CuiTextManager::addFontForTest(int weight, int size, UITextStyle *style)
{
    if (weight >= 0 && weight < cs_weights && s_fontMaps[weight])
        s_fontMaps[weight]->insert(std::make_pair(size, style));
}
void CuiTextManager::setDrawFunctionForTest(DrawFunction function) { s_testDraw = function; }
