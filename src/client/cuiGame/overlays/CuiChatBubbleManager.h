// CuiChatBubbleManager.h -- the speech bubbles drawn over the heads of the speakers of spatial chat, emotes and socials.
//
#ifndef SWG_CLIENT_CUIGAME_OVERLAYS_CUICHATBUBBLEMANAGER_H
#define SWG_CLIENT_CUIGAME_OVERLAYS_CUICHATBUBBLEMANAGER_H

#include "CuiOverlayHost.h"
#include "UITypes.h"

#include <cstdint>
#include <list>

class UICanvas;
class UIImage;
class UIPage;
class UIText;
class UITextStyle;

class CuiChatBubbleManager
{
public:
    typedef CuiOverlay::ObjectHandle ObjectHandle;

    enum BubbleFlags
    {
        BF_enabled = 0x00000001,
        BF_enabledEmotes = 0x00000002,
        BF_enabledSocials = 0x00000004,
        BF_minimized = 0x00000008,
        BF_showSelf = 0x00000010,
        BF_showAll = 0x00000020,
        BF_showGuild = 0x00000040,
        BF_showGroup = 0x00000080,
        BF_showNPC = 0x00000100,
        BF_showPlayer = 0x00000200,
        BF_prose = 0x00010000
    };

    // the bubbles of one speaker (the value of the 0x30 byte map nodes, at node +0x20)
    class BubbleStack
    {
    public:
        // 0x20 bytes: text +0x00, chatType +0x0c, mood +0x10, volume +0x14, lastFontSize +0x18, lastTextSize +0x1c
        struct Element
        {
            Element() : m_text(), m_chatType(0), m_mood(0), m_volume(0), m_lastFontSize(0), m_lastTextSize(0) {}
            Element(const Unicode::String &text, uint32_t chatType, uint32_t mood, uint16_t volume)
                : m_text(text), m_chatType(chatType), m_mood(mood), m_volume(volume), m_lastFontSize(0), m_lastTextSize(0)
            {
            }
            Unicode::String m_text;
            uint32_t m_chatType;
            uint32_t m_mood;
            uint16_t m_volume;
            mutable long m_lastFontSize;
            mutable long m_lastTextSize;
        };
        typedef std::list<Element> ElementList;

        BubbleStack();
        void addElement(const Element &element);                // pushed to the front
        bool update(float elapsedTime);                         // false when the stack is empty and has to go
        void updateMaxVolume();
        const ElementList &getElements() const { return m_elementList; }
        float getTopBubbleOpacity() const { return m_opacity; }
        float getTimeout() const { return m_timeout; }
        uint16_t getMaxVolume() const { return m_maxVolume; }

    private:
        ElementList m_elementList;      // +0x00 (the STLport list head)
        float m_timeout;                // +0x04
        float m_opacity;                // +0x08 (1.0)
        uint16_t m_maxVolume;           // +0x0c
    };

    // ---- life cycle ------------------------------------------------------------------------------------------------------------------------------
    static void install(UIPage &rootPage);
    static void remove();
    static bool isInstalled();
    static void update(float elapsedTime);
    static void render(UICanvas &canvas, ObjectHandle camera);

    // ---- the bubbles -----------------------------------------------------------------------------------------------------------------------------
    static void enqueueChat(int64_t id, const Unicode::String &text, uint32_t chatType, uint32_t mood, uint16_t volume);
    static bool objectHasChatBubblesVisible(int64_t id);
    static void clearAll();
    static void clearBubblesFor(int64_t id);
    static bool chatBubbleOk(ObjectHandle player, int64_t other);   // player null: Game::getPlayerCreature

    // ---- settings --------------------------------------------------------------------------------------------------------------------------------
    static void setBubblesMinimized(bool b);
    static void setBubblesEnabled(bool b);
    static void setBubblesDurationScale(float f);
    static void setBubblesDurationMin(float f);
    static void setBubblesDurationMax(float f);
    static void setBubbleEmotesEnabled(bool b);
    static void setChatBubbleRangeFactor(float f);
    static void setBubbleFontSize(float f);
    static float getBubbleFontSize();
    static void setFlag(BubbleFlags flag, bool b);
    static bool hasFlag(BubbleFlags flag);
    static void setBubbleSocialsEnabled(bool b);
    static void setBubbleProse(bool b);
    static void setBubbleShowSelf(bool b);
    static void setBubbleShowAll(bool b);
    static void setBubbleShowGuild(bool b);
    static void setBubbleShowGroup(bool b);
    static void setBubbleShowNPC(bool b);
    static void setBubbleShowPlayer(bool b);
    static float getBubblesDurationScale();
    static float getBubblesDurationMin();
    static float getBubblesDurationMax();
    static float getChatBubbleRangeFactor();                    // the stored reciprocal
    static int getFlags();
    static int getFlagsDefault();

    // ---- layout (public for the tests) -----------------------------------------------------------------------------------------------------------
    // sizes the bubble text widget to the text (aspect ratio from the measured text, at most half the screen wide, a quarter high)
    static void autoSizeText(UIText &text, UITextStyle &style, const Unicode::String &str);
    // draws one bubble (spout then text, or the minimized icon) with its tip at `target` and reports the rectangle it covered in lastExtent
    static void renderBubble(UICanvas &canvas, UITextStyle &style, const BubbleStack::Element &element, const UIPoint &target, bool stacked, UIRect &lastExtent);
    // where a point behind the camera / off screen is clamped to the screen edge (the head point is in camera space)
    static void calculateScreenVector(ObjectHandle camera, const Vector &headPointInCameraSpace, int offset, Vector &screenVector);
    // the sizes of the render target as render computes them
    static void setScreenSizeForTest(int width, int height);

    // ---- test access -----------------------------------------------------------------------------------------------------------------------------
    static const BubbleStack *findStack(int64_t id);
    static size_t getStackCount();
    static UIText *getBubbleText();
    static UIImage *getSpout();
    static UIPage *getIconPage();
};

#endif
