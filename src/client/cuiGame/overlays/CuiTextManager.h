// CuiTextManager.h -- text drawn in screen space: the names over heads, the fly text and damage numbers, the "GOD MODE" mark and the system status string.  The overlays
// enqueue a text with its screen position, depth (the multimap key), distance and style; CuiManager::render draws the queue far to near and clears it.
//
#ifndef SWG_CLIENT_CUIGAME_OVERLAYS_CUITEXTMANAGER_H
#define SWG_CLIENT_CUIGAME_OVERLAYS_CUITEXTMANAGER_H

#include "CuiOverlayHost.h"
#include "UITypes.h"
#include "Unicode.h"

#include <cstdint>
#include <functional>
#include <map>

class UICanvas;
class UIPage;
class UITextStyle;

class CuiTextManager
{
public:
    typedef CuiOverlay::TextEnqueueInfo TextEnqueueInfo;

    struct TextChatInfo
    {
        TextChatInfo() : chatType(0), moodType(0), isChatBubble(false) {}
        uint32_t chatType;      // +0x58
        uint32_t moodType;      // +0x5c
        bool isChatBubble;      // +0x60
    };

    struct TextInfo
    {
        TextInfo(const Unicode::String &str, float normalizedDistance, const TextChatInfo &chat, const TextEnqueueInfo &info);
        Unicode::String m_str;  // +0
        UIPoint m_pt;           // +0xc: the screen point, the truncated screen x / y of the enqueue info
        TextEnqueueInfo m_info; // +0x18
        TextChatInfo m_chatInfo;
    };

    // the calls the text manager makes into the rest of the client (all optional)
    struct Services
    {
        std::function<bool()> isAdmin;                          // PlayerObject::getHasAdminCommand: the "GOD MODE" mark.  Default: PlayerObject::getHasAdminCommand
        std::function<float()> getObjectNameFontSizeFactor;     // CuiPreferences::getObjectNameFontSizeFactor.  Default: 1.0
        std::function<void(int &width, int &height)> getRenderTargetSize;   // Graphics::getCurrentRenderTargetWidth / Height.  Default: the CuiOverlayHost's
        std::function<UIColor()> getAdminMarkColor;             // UIColor::yellow.  Default: yellow
        std::function<UIColor()> getStatusColor;                // UIColor::red.  Default: red
    };
    static Services &services();

    static void install();
    static void remove();
    static bool isInstalled();
    static void resetQueue();
    static void enqueueText(const Unicode::String &str, const TextEnqueueInfo &info);
    static void showSystemStatusString(const Unicode::String &str);
    static void render(UICanvas &canvas);
    static UITextStyle *getTextStyle(long height, const TextEnqueueInfo &info);
    static UITextStyle *getTextStyle(long height);

    // test access
    static size_t getQueueSize();
    static const std::multimap<float, TextInfo> &getQueue();
    static int getFontCount(int weight);                        // the entries of a font map (12 .. 34)
    static int getRenderedCount();                              // the number of texts the last render drew
    typedef void (*DrawFunction)(UICanvas &canvas, const TextInfo &info, UITextStyle &style);
    static void addFontForTest(int weight, int size, UITextStyle *style);   // puts a style into the font map of a weight (install found no fonts without the UI font pages)
    static void setDrawFunctionForTest(DrawFunction function);  // replaces renderPlainText so a test sees what would be drawn

private:
    CuiTextManager();
    static void renderPlainText(UICanvas &canvas, const TextInfo &info, UITextStyle &style);
};

#endif
