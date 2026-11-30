// CuiChatBubbleManager.cpp -- see CuiChatBubbleManager.h.
#include "CuiChatBubbleManager.h"

#include "CuiObjectTextManager.h"
#include "Ftol.h"
#include "GameObjectTypes.h"
#include "LocalizationManager.h"
#include "LocalizedStringTable.h"
#include "SpatialChatManager.h"
#include "UICanvas.h"
#include "UIImage.h"
#include "UIImageStyle.h"
#include "UILowerString.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UIRectangleStyle.h"
#include "UIText.h"
#include "UITextStyle.h"
#include "UIWidgetRectangleStyles.h"
#include "UnicodeUtils.h"
#include "X87Precision.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>

#include <string.h>

using CuiOverlay::CuiOverlayHost;

namespace
{
    // ---- the settings -------------------------------------------------------------------------------------------------------------------------------
    int s_flags = 0;
    int s_flagsDefault = 0;
    float s_durationScale = 0.0f;
    float s_durationMin = 0.0f;
    float s_durationMax = 0.0f;
    float s_fontSize = 0.0f;
    float s_rangeFactor = 0.0f;
    uint32_t s_droidChatType = 0;
    bool s_installed = false;

    // ---- the widgets and styles install() finds ---------------------------------------------------------------------------------------------------------
    UIPage *s_iconPage = nullptr;          // "/MsgBox.ChatBubbleIcon"
    UIImage *s_iconOuter = nullptr;        // "Outer"
    UIImage *s_iconRing = nullptr;         // "Ring"
    UIImage *s_iconInner = nullptr;        // "Inner"
    UIText *s_bubbleText = nullptr;        // "/MsgBox.ChatBubbleText"
    UIImage *s_spout = nullptr;            // "/MsgBox.ChatSpout"
    UIImageStyle *s_defaultIconOuter = nullptr;
    UIImageStyle *s_defaultSpout = nullptr;
    UIImageStyle *s_defaultStackSpout = nullptr;
    UIRectangleStyle *s_defaultRectangle = nullptr;

    struct ChatStyles
    {
        UIImageStyle *iconOuter;       // node +0x14
        UIImageStyle *spout;           // +0x18
        UIImageStyle *stackSpout;      // +0x1c
        UIRectangleStyle *rectangle;   // +0x20
    };
    typedef std::map<uint32_t, ChatStyles> ChatStyleMap;
    ChatStyleMap *s_chatStyleMap = nullptr;

    // the screen as render measures it
    int s_screenWidth = 0;
    int s_screenHeight = 0;
    int s_maxBubbleWidth = 0;
    int s_maxBubbleHeight = 0;
    float s_screenCenterX = 0.0f;
    float s_screenCenterY = 0.0f;
    float s_screenRadius = 0.0f;

    typedef std::map<int64_t, CuiChatBubbleManager::BubbleStack> BubbleStackMap;       // nodes 0x30 bytes, value at +0x20
    BubbleStackMap s_bubbleStackMap;
    typedef std::pair<const CuiChatBubbleManager::BubbleStack *, Vector> DepthEntry;
    typedef std::multimap<float, DepthEntry> DepthMap;
    DepthMap s_depthMap;

    // the 21 rows of the chat style table: name, icon outer style, spout style, stack spout style, rectangle style (null: the default)
    const char *const s_chatGraphicsFolder = "/styles.chatBubbles";
    const char *const s_chatStyleArray[][5] = {
        { "default", "Icon.outer.default", "spout.default", "stackspout.default", "rect.default.rs" },
        { "exclaim", "Icon.outer.exclaim", "spout.exclaim", "stackspout.exclaim", "rect.exclaim.rs" },
        { "thought", "Icon.outer.thought", "spout.thought", "stackspout.thought", "rect.thought.rs" },
        { "chatter", nullptr, "spout.default", "stackspout.default", "rect.chatter.rs" },
        { "double_ring", nullptr, "spout.default", "stackspout.default", "rect.double_ring.rs" },
        { "droid", nullptr, "spout.default", "stackspout.default", "rect.droid.rs" },
        { "icy", nullptr, "spout.default", "stackspout.default", "rect.icy.rs" },
        { "moan", nullptr, "spout.default", "stackspout.default", "rect.moan.rs" },
        { "sarcastic", nullptr, "spout.default", "stackspout.default", "rect.sarcastic.rs" },
        { "scream", nullptr, "spout.default", "stackspout.default", "rect.scream.rs" },
        { "shout", nullptr, "spout.shout", "stackspout.shout", "rect.shout.rs" },
        { "stutter", nullptr, "spout.default", "stackspout.default", "rect.stutter.rs" },
        { "threaten", nullptr, "spout.default", "stackspout.default", "rect.threaten.rs" },
        { "whisper", nullptr, "spout.default", "stackspout.default", "rect.whisper.rs" },
        { "social", nullptr, "spout.social", "stackspout.social", "rect.double_ring.rs" },
        { "evil", nullptr, "spout.default", "stackspout.default", "rect.evil.rs" },
        { "evil2", nullptr, "spout.default", "stackspout.default", "rect.evil2.rs" },
        { "poetry", nullptr, "spout.default", "stackspout.default", "rect.poetry.rs" },
        { "sad", nullptr, "spout.default", "stackspout.default", "rect.sad.rs" },
        { "sing2", nullptr, "spout.default", "stackspout.default", "rect.sing2.rs" },
        { "sing3", nullptr, "spout.default", "stackspout.default", "rect.sing3.rs" }
    };
    const size_t s_numChatStyles = sizeof(s_chatStyleArray) / sizeof(s_chatStyleArray[0]);

    const UILowerString s_indentionProperty("indention");
    const UILowerString s_marginProperty("margin");

    const float kBackgroundOpacity = 0.7f;                    // the value the spout opacity is set to

    // the maximum bubble size, in the unit render() leaves it in
    int maxBubbleWidth() { return s_maxBubbleWidth; }

    bool tangibleIsPlayer(const CuiOverlay::ObjectInfo &info) { return info.isPlayerCharacter; }

    int ftol(double v) { return SharedMath::ftolLow32(v); }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------
// BubbleStack
// ---------------------------------------------------------------------------------------------------------------------------------------------------------------

namespace
{
    // the time a bubble is shown, from its number of characters: scale * n clamped to [min, max]
    float computeTimeout(int numChars)
    {
        X87::Rounder q;
        const X87::Ext t = q.e(s_durationScale) * static_cast<double>(numChars);
        const float tAsFloat = t.toFloat();
        const float val = (t.v < static_cast<double>(s_durationMax)) ? tAsFloat : s_durationMax;
        return (s_durationMin < val) ? val : s_durationMin;
    }
}

CuiChatBubbleManager::BubbleStack::BubbleStack() : m_elementList(), m_timeout(0.0f), m_opacity(1.0f), m_maxVolume(0)
{
}

void CuiChatBubbleManager::BubbleStack::updateMaxVolume()
{
    m_maxVolume = 0;
    for (ElementList::const_iterator it = m_elementList.begin(); it != m_elementList.end(); ++it)
        if (m_maxVolume < it->m_volume)
            m_maxVolume = it->m_volume;
}

// The element goes to the front (the newest bubble is the first of the list and drawn lowest).  The first element of an empty stack starts the
// timeout; when the stack grows beyond the configured height the oldest (last) bubble is dropped and the timeout restarts for the new oldest.
void CuiChatBubbleManager::BubbleStack::addElement(const Element &element)
{
    const bool empty = m_elementList.empty();
    m_elementList.push_front(element);
    const int maxStackHeight = CuiOverlayHost::get().getChatBubblesMaxStackHeight();
    if (m_maxVolume < element.m_volume)
        m_maxVolume = element.m_volume;
    if (empty)
    {
        m_timeout = computeTimeout(static_cast<int>(element.m_text.size()));
        m_opacity = 1.0f;
        return;
    }
    if (maxStackHeight < static_cast<int>(m_elementList.size()))
    {
        m_elementList.pop_back();
        m_opacity = 1.0f;
        m_timeout = computeTimeout(static_cast<int>(m_elementList.back().m_text.size()));
        m_opacity = 1.0f;
        updateMaxVolume();
    }
}

// A stack that is too high expires at once; the oldest bubble fades for one second after its timeout, then the next one takes its place.
bool CuiChatBubbleManager::BubbleStack::update(float elapsedTime)
{
    X87::Rounder q;
    m_timeout = (q.e(m_timeout) - elapsedTime).toFloat();
    const int maxStackHeight = CuiOverlayHost::get().getChatBubblesMaxStackHeight();
    int count = 0;
    for (ElementList::const_iterator it = m_elementList.begin(); it != m_elementList.end(); ++it)
        ++count;
    if (maxStackHeight < count)
    {
        m_timeout = -1.0f;
        m_opacity = -1.0f;
    }
    if (m_timeout < 0.0f)
    {
        m_opacity = (q.e(m_opacity) - elapsedTime).toFloat();
        if (m_opacity < 0.0f)
        {
            if (m_elementList.empty())
                return false;
            m_elementList.pop_back();
            if (m_elementList.empty())
                return false;
            m_timeout = computeTimeout(static_cast<int>(m_elementList.back().m_text.size()));
            m_opacity = 1.0f;
            updateMaxVolume();
        }
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------
// settings
// ---------------------------------------------------------------------------------------------------------------------------------------------------------------

void CuiChatBubbleManager::setFlag(BubbleFlags flag, bool b)
{
    if (b)
        s_flags |= static_cast<int>(flag);
    else
        s_flags &= ~static_cast<int>(flag);
}
bool CuiChatBubbleManager::hasFlag(BubbleFlags flag) { return (s_flags & static_cast<int>(flag)) != 0; }
void CuiChatBubbleManager::setBubblesMinimized(bool b) { setFlag(BF_minimized, b); }
void CuiChatBubbleManager::setBubblesEnabled(bool b) { setFlag(BF_enabled, b); }
void CuiChatBubbleManager::setBubblesDurationScale(float f) { s_durationScale = f; }
void CuiChatBubbleManager::setBubblesDurationMin(float f) { s_durationMin = f; }
void CuiChatBubbleManager::setBubblesDurationMax(float f) { s_durationMax = f; }
void CuiChatBubbleManager::setBubbleEmotesEnabled(bool b) { setFlag(BF_enabledEmotes, b); }
void CuiChatBubbleManager::setChatBubbleRangeFactor(float f)
{
    if (0.0f < f)
        s_rangeFactor = static_cast<float>(1.0 / static_cast<double>(f));
}
void CuiChatBubbleManager::setBubbleFontSize(float f) { s_fontSize = f; }
float CuiChatBubbleManager::getBubbleFontSize() { return s_fontSize; }
void CuiChatBubbleManager::setBubbleSocialsEnabled(bool b) { setFlag(BF_enabledSocials, b); }
void CuiChatBubbleManager::setBubbleProse(bool b) { setFlag(BF_prose, b); }
void CuiChatBubbleManager::setBubbleShowSelf(bool b) { setFlag(BF_showSelf, b); }
void CuiChatBubbleManager::setBubbleShowAll(bool b) { setFlag(BF_showAll, b); }
void CuiChatBubbleManager::setBubbleShowGuild(bool b) { setFlag(BF_showGuild, b); }
void CuiChatBubbleManager::setBubbleShowGroup(bool b) { setFlag(BF_showGroup, b); }
void CuiChatBubbleManager::setBubbleShowNPC(bool b) { setFlag(BF_showNPC, b); }
void CuiChatBubbleManager::setBubbleShowPlayer(bool b) { setFlag(BF_showPlayer, b); }
float CuiChatBubbleManager::getBubblesDurationScale() { return s_durationScale; }
float CuiChatBubbleManager::getBubblesDurationMin() { return s_durationMin; }
float CuiChatBubbleManager::getBubblesDurationMax() { return s_durationMax; }
float CuiChatBubbleManager::getChatBubbleRangeFactor() { return s_rangeFactor; }
int CuiChatBubbleManager::getFlags() { return s_flags; }
int CuiChatBubbleManager::getFlagsDefault() { return s_flagsDefault; }
bool CuiChatBubbleManager::isInstalled() { return s_installed; }
UIText *CuiChatBubbleManager::getBubbleText() { return s_bubbleText; }
UIImage *CuiChatBubbleManager::getSpout() { return s_spout; }
UIPage *CuiChatBubbleManager::getIconPage() { return s_iconPage; }
size_t CuiChatBubbleManager::getStackCount() { return s_bubbleStackMap.size(); }

const CuiChatBubbleManager::BubbleStack *CuiChatBubbleManager::findStack(int64_t id)
{
    const BubbleStackMap::const_iterator it = s_bubbleStackMap.find(id);
    return it == s_bubbleStackMap.end() ? nullptr : &it->second;
}

void CuiChatBubbleManager::setScreenSizeForTest(int width, int height)
{
    s_screenWidth = width;
    s_screenHeight = height;
    s_maxBubbleWidth = width / 2;
    s_maxBubbleHeight = height / 4;
    s_screenCenterX = static_cast<float>(width) * 0.5f;
    s_screenCenterY = static_cast<float>(height) * 0.5f;
    s_screenRadius = std::sqrt(s_screenCenterX * s_screenCenterX + s_screenCenterY * s_screenCenterY);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------
// install / remove
// ---------------------------------------------------------------------------------------------------------------------------------------------------------------

void CuiChatBubbleManager::install(UIPage &rootPage)
{
    CuiOverlayHost &host = CuiOverlayHost::get();

    s_droidChatType = SpatialChatManager::getChatTypeByName("jabber");

    // the flag word: show all | show self | socials | emotes, plus the prose flag outside the Japanese locale (the original compares the locale string with "ja")
    const bool japanese = UIManager::gUIManager().GetLocale() == "ja";
    s_flags = japanese ? 0x36 : 0x10036;
    s_flagsDefault = s_flags;
    setFlag(BF_minimized, host.getChatBubblesMinimized());
    setFlag(BF_enabled, host.getChatBubblesEnabled());
    setFlag(BF_enabledEmotes, host.getChatBubbleEmotesEnabled());
    s_durationScale = host.getChatBubbleDurationScale();
    s_durationMin = host.getChatBubbleDurationMin();
    s_durationMax = host.getChatBubbleDurationMax();
    s_fontSize = host.getChatBubbleFontSize();
    s_rangeFactor = host.getChatBubbleRangeFactor();
    host.registerIntOption(&s_flags, "ChatBubbles", "flags");
    host.registerFloatOption(&s_durationScale, "ChatBubbles", "bubblesDurationScale");
    host.registerFloatOption(&s_rangeFactor, "ChatBubbles", "bubbleRangeFactor");
    host.registerFloatOption(&s_fontSize, "ChatBubbles", "bubbleFontSize");

    s_iconPage = static_cast<UIPage *>(rootPage.GetObjectFromPath("/MsgBox.ChatBubbleIcon", TUIPage));
    if (s_iconPage)
    {
        s_iconPage->SetLocation(0, 0);
        s_iconPage->Attach(nullptr);
        s_iconOuter = static_cast<UIImage *>(s_iconPage->GetObjectFromPath("Outer", TUIImage));
        s_iconRing = static_cast<UIImage *>(s_iconPage->GetObjectFromPath("Ring", TUIImage));
        s_iconInner = static_cast<UIImage *>(s_iconPage->GetObjectFromPath("Inner", TUIImage));
    }
    s_bubbleText = static_cast<UIText *>(rootPage.GetObjectFromPath("/MsgBox.ChatBubbleText", TUIText));
    if (s_bubbleText)
    {
        s_bubbleText->SetPreLocalized(true);
        if (japanese)
            s_bubbleText->SetAlignment(UITextStyle::A_Left);
        s_bubbleText->Attach(nullptr);
    }
    s_spout = static_cast<UIImage *>(rootPage.GetObjectFromPath("/MsgBox.ChatSpout", TUIImage));
    if (s_spout)
        s_spout->SetLocation(0, 0);

    // the chat bubble styles
    UIImageStyle *imageStyles[21][3];
    UIRectangleStyle *rectangleStyles[21];
    for (size_t i = 0; i < s_numChatStyles; ++i)
    {
        imageStyles[i][0] = imageStyles[i][1] = imageStyles[i][2] = nullptr;
        rectangleStyles[i] = nullptr;
    }
    UIBaseObject *const folder = rootPage.GetObjectFromPath(s_chatGraphicsFolder);
    if (folder)
    {
        for (size_t i = 0; i < s_numChatStyles; ++i)
        {
            for (int k = 0; k < 3; ++k)
            {
                const char *const name = s_chatStyleArray[i][1 + k];
                UIImageStyle *style = name ? static_cast<UIImageStyle *>(folder->GetObjectFromPath(name, TUIImageStyle)) : nullptr;
                imageStyles[i][k] = style ? style : imageStyles[0][k];
            }
            const char *const rectName = s_chatStyleArray[i][4];
            UIRectangleStyle *rect = rectName ? static_cast<UIRectangleStyle *>(folder->GetObjectFromPath(rectName, TUIRectangleStyle)) : nullptr;
            rectangleStyles[i] = rect ? rect : rectangleStyles[0];
        }
    }
    s_defaultIconOuter = imageStyles[0][0];
    s_defaultSpout = imageStyles[0][1];
    s_defaultStackSpout = imageStyles[0][2];
    s_defaultRectangle = rectangleStyles[0];

    delete s_chatStyleMap;
    s_chatStyleMap = new ChatStyleMap;

    LocalizedStringTable *const table = LocalizationManager::getManager().fetchStringTable("chat_bubble_icon_types");
    if (!table)
        WarningStrictFatal("No chat bubble icon table %s", "chat_bubble_icon_types");
    else
    {
        const LocalizedStringTable::NameMap_t &nameMap = table->getNameMap();
        for (LocalizedStringTable::NameMap_t::const_iterator it = nameMap.begin(); it != nameMap.end(); ++it)
        {
            int styleIndex = -1;
            for (size_t i = 0; i < s_numChatStyles; ++i)
            {
                if (_stricmp(s_chatStyleArray[i][0], it->first.c_str()) == 0)
                {
                    styleIndex = static_cast<int>(i);
                    break;
                }
            }
            if (styleIndex < 0)
                continue;
            const LocalizedString *const locstr = table->getLocalizedString(it->second);
            if (!locstr)
                continue;
            const size_t numLines = locstr->getNumLines();
            for (size_t line = 0; line < numLines; ++line)
            {
                const std::string narrow = Unicode::wideToNarrow(locstr->getStringLine(line));
                if (narrow.empty())
                    continue;
                const uint32_t chatType = SpatialChatManager::getChatTypeByName(narrow);
                if (chatType == 0)
                    continue;
                ChatStyles styles;
                styles.iconOuter = imageStyles[styleIndex][0];
                styles.spout = imageStyles[styleIndex][1];
                styles.stackSpout = imageStyles[styleIndex][2];
                styles.rectangle = rectangleStyles[styleIndex];
                s_chatStyleMap->insert(std::make_pair(chatType, styles));
            }
        }
        LocalizationManager::getManager().releaseStringTable(table);
    }
    s_installed = true;
}

void CuiChatBubbleManager::remove()
{
    delete s_chatStyleMap;
    s_chatStyleMap = nullptr;
    if (s_bubbleText)
        s_bubbleText->Detach(nullptr);
    s_bubbleText = nullptr;
    if (s_iconPage)
        s_iconPage->Detach(nullptr);
    s_iconPage = nullptr;
    s_iconOuter = nullptr;
    s_iconRing = nullptr;
    s_iconInner = nullptr;
    s_installed = false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------
// the stacks
// ---------------------------------------------------------------------------------------------------------------------------------------------------------------

void CuiChatBubbleManager::update(float elapsedTime)
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    for (BubbleStackMap::iterator it = s_bubbleStackMap.begin(); it != s_bubbleStackMap.end();)
    {
        if (!host.findObject(it->first) || !it->second.update(elapsedTime))
            s_bubbleStackMap.erase(it++);
        else
            ++it;
    }
}

void CuiChatBubbleManager::enqueueChat(int64_t id, const Unicode::String &text, uint32_t chatType, uint32_t mood, uint16_t volume)
{
    if (!chatBubbleOk(nullptr, id))
        return;
    CuiOverlayHost &host = CuiOverlayHost::get();
    if (chatType == 0)
    {
        const ObjectHandle object = host.findObject(id);
        if (object)
        {
            CuiOverlay::ObjectInfo info;
            host.describe(object, info);
            if (info.gameObjectType == GameObjectTypes::GOT_creature_droid || info.gameObjectType == GameObjectTypes::GOT_creature_droid_probe)
                chatType = s_droidChatType;
        }
    }
    s_bubbleStackMap[id].addElement(BubbleStack::Element(text, chatType, mood, volume));
}

void CuiChatBubbleManager::clearAll()
{
    s_bubbleStackMap.clear();
}

void CuiChatBubbleManager::clearBubblesFor(int64_t id)
{
    s_bubbleStackMap.erase(id);
}

bool CuiChatBubbleManager::objectHasChatBubblesVisible(int64_t id)
{
    const BubbleStackMap::const_iterator it = s_bubbleStackMap.find(id);
    if (it == s_bubbleStackMap.end())
        return false;
    return hasFlag(BF_enabled) && chatBubbleOk(nullptr, it->first);
}

// Who gets a bubble: ships never, the player by the show-self flag, everybody by the show-all flag, else players / npcs / the group / the guild
// by their flags.
bool CuiChatBubbleManager::chatBubbleOk(ObjectHandle player, int64_t other)
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    if (!player)
    {
        player = host.getPlayerCreature();
        if (!player)
            return false;
    }
    const ObjectHandle object = host.findObject(other);
    CuiOverlay::ObjectInfo info;
    bool clientObject = false;
    if (object && host.describe(object, info) && info.isClientObject)
    {
        clientObject = true;
        if (info.isShip)
            return false;
    }
    CuiOverlay::ObjectInfo playerInfo;
    host.describe(player, playerInfo);
    if (playerInfo.id == other)
        return hasFlag(BF_showSelf);
    if (hasFlag(BF_showAll))
        return true;
    if (!clientObject)
        return false;

    if (info.isTangible)
    {
        if (!tangibleIsPlayer(info))
        {
            if (hasFlag(BF_showNPC))
                return true;
        }
        else if (hasFlag(BF_showPlayer))
            return true;
    }
    if (hasFlag(BF_showGroup))
    {
        if (playerInfo.groupId != 0 && host.groupHasMember(playerInfo.groupId, other))
            return true;
    }
    if (hasFlag(BF_showGuild) && playerInfo.guildId != 0)
    {
        if (info.isCreature && info.guildId == playerInfo.guildId)
            return true;
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------
// layout
// ---------------------------------------------------------------------------------------------------------------------------------------------------------------

void CuiChatBubbleManager::autoSizeText(UIText &text, UITextStyle &style, const Unicode::String &str)
{
    text.SetMaxLines(-1);

    int measuredWidth = 0;
    int measuredHeight = 0;
    style.GetTextExtent(str, measuredWidth, measuredHeight, true, true);        // the pair is {width, leading}
    X87::Rounder q;
    const X87::Ext ratio = (q.e(measuredWidth) / measuredHeight) * 0.5;
    const int divisor = ftol(q.sqrt(ratio).v);
    if (1 < divisor)
        measuredWidth = measuredWidth / divisor;

    text.SetHeight(0);
    text.SetTextStyle(&style);
    text.SetLocalText(str);

    const UIRect &margin = text.GetMargin();
    measuredWidth = measuredWidth + static_cast<int>(style.GetLeading()) + margin.right + margin.left;
    if (s_maxBubbleWidth <= measuredWidth)
        measuredWidth = s_maxBubbleWidth;
    if (s_bubbleText)
        s_bubbleText->SetWidth(measuredWidth);

    UISize newSize(0, 0);
    text.GetScrollExtent(newSize);
    if (s_maxBubbleHeight <= newSize.y)
        newSize.y = s_maxBubbleHeight;
    text.SetSize(newSize);

    const int lineHeight = static_cast<int>(style.GetLeading());
    text.SetMaxLines(((text.GetSize().y - margin.bottom) - margin.top) / lineHeight);
}

// A head point that does not project (behind the camera): the direction of its camera-space x / y from the screen center, scaled to the screen
// radius, then clipped to the screen rectangle.  A point that projects gets the offset added to its screen y.
void CuiChatBubbleManager::calculateScreenVector(ObjectHandle camera, const Vector &headPoint, int offset, Vector &screenVector)
{
    CuiOverlayHost &host = CuiOverlayHost::get();
    X87::Rounder q;
    float px = 0.0f, py = 0.0f, pz = 0.0f;
    if (host.projectInCameraSpace(camera, headPoint, &px, &py, &pz, true))
    {
        screenVector = Vector(px, py, pz);
        screenVector.y = (q.e(static_cast<double>(offset)) + screenVector.y).toFloat();
        return;
    }
    // the length, the scale and the scaled y stay in registers (x is stored as a float); the length is compared with the DOUBLE 0.0001
    // (fcom qword) before any rounding to a float
    screenVector = headPoint;
    X87::Ext length = q.sqrt(q.e(screenVector.y) * screenVector.y + q.e(screenVector.x) * screenVector.x);
    if (length.v < 0.0001)
    {
        screenVector.x = 0.0f;
        length = q.e(1.0);
        screenVector.y = 1.0f;
    }
    const X87::Ext scale = (q.e(1.0) / length) * s_screenRadius;
    screenVector.x = (scale * screenVector.x).toFloat();
    const X87::Ext yScaled = scale * screenVector.y - static_cast<double>(offset);      // fisub
    screenVector.y = yScaled.toFloat();
    const float x = screenVector.x;
    const X87::Ext y = yScaled;
    if (x <= s_screenCenterX)
    {
        if (x < -s_screenCenterX)
        {
            screenVector.y = -(((q.e(s_screenCenterX) / x) * y).toFloat());
            screenVector.x = -s_screenCenterX;
        }
        else if (y <= s_screenCenterY)
        {
            if (y < -s_screenCenterY)
            {
                screenVector.x = -(((q.e(s_screenCenterY) / y) * x).toFloat());
                screenVector.y = -s_screenCenterY;
            }
        }
        else
        {
            screenVector.x = ((q.e(s_screenCenterY) / y) * x).toFloat();
            screenVector.y = s_screenCenterY;
        }
    }
    else
    {
        screenVector.y = ((q.e(s_screenCenterX) / x) * y).toFloat();
        screenVector.x = s_screenCenterX;
    }
    screenVector.x = (q.e(s_screenCenterX) + screenVector.x).toFloat();
    screenVector.y = (q.e(s_screenCenterY) - screenVector.y).toFloat();
}

void CuiChatBubbleManager::renderBubble(UICanvas &canvas, UITextStyle &style, const BubbleStack::Element &element, const UIPoint &target, bool stacked, UIRect &lastExtent)
{
    UIImageStyle *outerStyle = s_defaultIconOuter;
    UIImageStyle *spoutStyle = stacked ? s_defaultStackSpout : s_defaultSpout;
    UIRectangleStyle *rectangleStyle = s_defaultRectangle;
    long spoutIndention = 0;
    UIRect textMargin(0, 0, 0, 0);

    if (element.m_chatType != 0 && s_chatStyleMap)
    {
        const ChatStyleMap::const_iterator found = s_chatStyleMap->find(element.m_chatType);
        if (found != s_chatStyleMap->end())
        {
            outerStyle = found->second.iconOuter;
            spoutStyle = stacked ? found->second.stackSpout : found->second.spout;
            rectangleStyle = found->second.rectangle;
        }
    }

    if (s_iconOuter)
        s_iconOuter->SetStyle(outerStyle);
    if (spoutStyle)
        spoutStyle->GetPropertyLong(s_indentionProperty, spoutIndention);
    if (s_spout)
    {
        s_spout->SetStyle(spoutStyle);
        if (spoutStyle)
            s_spout->SetSize(spoutStyle->GetSize());
        s_spout->SetOpacity(kBackgroundOpacity);
    }
    if (s_bubbleText && s_bubbleText->GetRectangleStyles())
        s_bubbleText->GetRectangleStyles()->SetStyle(UIWidgetRectangleStyles::S_Default, rectangleStyle);
    if (rectangleStyle && !rectangleStyle->GetPropertyRect(s_marginProperty, textMargin))
    {
        const UIImageStyle *const north = rectangleStyle->GetFragment(UIRectangleStyle::F_North);
        if (north)
            textMargin.top = textMargin.bottom = north->GetHeight();
        const UIImageStyle *const east = rectangleStyle->GetFragment(UIRectangleStyle::F_East);
        if (east)
            textMargin.left = textMargin.right = east->GetWidth();
    }
    if (s_bubbleText)
        s_bubbleText->SetMargin(textMargin);

    UISize bubbleSize(0, 0);
    bubbleSize.y = (spoutStyle ? spoutStyle->GetHeight() : 0) - spoutIndention;

    const bool minimized = hasFlag(BF_minimized);
    UIWidget *const bubble = minimized ? static_cast<UIWidget *>(s_iconPage) : static_cast<UIWidget *>(s_bubbleText);
    if (!bubble)
        return;
    if (!minimized)
        autoSizeText(*s_bubbleText, style, element.m_text);
    bubbleSize.x = bubble->GetWidth();
    bubbleSize.y += bubble->GetHeight();

    const long halfWidth = bubbleSize.x / 2;
    UIPoint actualTextPoint(target.x - halfWidth, target.y - bubbleSize.y);
    if (s_screenWidth <= actualTextPoint.x + bubbleSize.x)
        actualTextPoint.x = s_screenWidth - bubbleSize.x;
    if (actualTextPoint.x < 0)
        actualTextPoint.x = 0;
    if (!stacked)
    {
        if (s_screenHeight <= actualTextPoint.y + bubbleSize.y)
            actualTextPoint.y = s_screenHeight - bubbleSize.y;
        if (actualTextPoint.y < 0)
            actualTextPoint.y = 0;
    }

    canvas.PushState();
    const long bubbleOrIconHeight = bubble->GetHeight();
    if (actualTextPoint.y + bubbleOrIconHeight <= target.y)
    {
        const long spaceUnderBubble = ((target.y - bubbleOrIconHeight) - actualTextPoint.y) + spoutIndention;
        if (s_spout && spaceUnderBubble < s_spout->GetHeight())
            s_spout->SetHeight(spaceUnderBubble + spoutIndention);

        UIPoint translate(target);
        const long spoutWidth = s_spout ? s_spout->GetWidth() : 0;
        const long spoutHeight = s_spout ? s_spout->GetHeight() : 0;
        const long spoutHalfWidth = spoutWidth / 2;
        if (stacked)
        {
            if (bubbleSize.x < lastExtent.right - lastExtent.left)
                translate.x = halfWidth + actualTextPoint.x;
            else
                translate.x = (lastExtent.left + lastExtent.right) / 2;
            const long upper = lastExtent.right - spoutHalfWidth;
            const long lower = lastExtent.left + spoutHalfWidth;
            long value = (translate.x <= upper) ? translate.x : upper;
            if (value <= lower)
                value = lower;
            translate.x = value;
        }
        translate.y = target.y - spoutHeight;
        translate.x -= spoutHalfWidth;

        UIFloatPoint shear(0.0f, 0.0f);
        if (s_screenWidth <= spoutWidth + translate.x)
        {
            translate.x = s_screenWidth - spoutWidth;
            if (!stacked)
            {
                const long limit = halfWidth - spoutWidth;
                const long push = (spoutHeight <= limit) ? spoutHeight : limit;
                translate.x -= push;
                shear.x = static_cast<float>(static_cast<double>(push) / static_cast<double>(spoutHeight));
            }
        }
        if (translate.x < 0)
        {
            translate.x = 0;
            if (!stacked)
            {
                const long limit = halfWidth - spoutWidth;
                const long push = (spoutHeight <= limit) ? spoutHeight : limit;
                translate.x = push;
                shear.x = -static_cast<float>(static_cast<double>(push) / static_cast<double>(spoutHeight));
            }
        }
        canvas.Translate(translate);
        canvas.Shear(shear);
        if (s_spout)
        {
            canvas.ModifyOpacity(s_spout->GetOpacity());
            canvas.ModifyColor(s_spout->GetColor());
            s_spout->Render(canvas);
        }
    }
    canvas.RestoreState();

    canvas.Translate(actualTextPoint);
    if (!minimized)
    {
        canvas.SetClip(UIRect(0, 0, s_bubbleText->GetSize().x, s_bubbleText->GetSize().y));
        s_bubbleText->Render(canvas);
    }
    else
    {
        canvas.Translate(UIPoint(0, bubbleOrIconHeight / 2));
        s_iconPage->Render(canvas);
    }
    canvas.PopState();

    lastExtent.Set(actualTextPoint.x, actualTextPoint.y, actualTextPoint.x + bubbleSize.x, actualTextPoint.y + bubbleSize.y);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------
// render
// ---------------------------------------------------------------------------------------------------------------------------------------------------------------

namespace
{
    // the bubble text starts every frame with a 70% opaque background and black text
    void initBubbles()
    {
        if (!s_bubbleText)
            return;
        s_bubbleText->SetBackgroundOpacity(kBackgroundOpacity);
        s_bubbleText->SetTextColor(UIColor::black);
    }
}

// Collects the stacks whose speaker the player may see and who can be seen (distance scaled by how far away from the view direction the speaker
// is), sorts them by that distance and draws them far to near, each stack bottom (newest) to top.
void CuiChatBubbleManager::render(UICanvas &canvas, ObjectHandle camera)
{
    if (!hasFlag(BF_enabled) || s_bubbleStackMap.empty())
        return;
    CuiOverlayHost &host = CuiOverlayHost::get();
    X87::Rounder q;

    int width = 0, height = 0;
    host.getRenderTargetSize(width, height);
    s_screenWidth = width;
    s_screenHeight = height;
    const float screenX = static_cast<float>(width);
    const float screenY = static_cast<float>(height);
    s_maxBubbleWidth = width / 2;
    s_screenCenterX = (q.e(screenX) * 0.5).toFloat();
    s_maxBubbleHeight = height / 4;
    s_screenCenterY = (q.e(screenY) * 0.5).toFloat();
    s_screenRadius = q.sqrt(q.e(s_screenCenterY) * s_screenCenterY + q.e(s_screenCenterX) * s_screenCenterX).toFloat();
    initBubbles();
    s_depthMap.clear();

    const ObjectHandle player = host.getPlayerCreature();
    CuiOverlay::ObjectInfo cameraInfo;
    host.describe(camera, cameraInfo);
    const ObjectHandle cell = cameraInfo.parentCell;
    const Vector cameraPosition = cameraInfo.o2w.getPosition_p();

    for (BubbleStackMap::iterator it = s_bubbleStackMap.begin(); it != s_bubbleStackMap.end(); ++it)
    {
        if (!chatBubbleOk(player, it->first))
            continue;
        const ObjectHandle object = host.findObject(it->first);
        if (!object)
            continue;
        if (object == host.getPlayer())
        {
            if (host.isViewFirstPerson())
                continue;
        }
        float timeFactor = 1.0f;
        if (!CuiObjectTextManager::canSee(cameraPosition, cell, object, timeFactor))
            continue;

        Vector screenVector(0.0f, 0.0f, 0.0f);
        CuiOverlay::ObjectInfo info;
        host.describe(object, info);
        const int offset = CuiObjectTextManager::getObjectHeadPointOffset(info.id, nullptr);
        const Vector headPointObject = CuiObjectTextManager::getCurrentObjectHeadPoint_o(object);
        const Vector headPointWorld = info.o2w.rotateTranslate_l2p(headPointObject);
        long headX = 0, headY = 0;
        if (CuiObjectTextManager::getObjectHeadPoint(object, camera, 0.0f, headX, headY))
        {
            screenVector.x = static_cast<float>(headX);
            screenVector.y = static_cast<float>(headY + offset);
        }
        else
        {
            const Vector headPointCamera = cameraInfo.o2w.rotateTranslate_p2l(headPointWorld);
            calculateScreenVector(camera, headPointCamera, 0, screenVector);
        }

        // the distance of the head point from the object origin, longer when the speaker is hard to see, then scaled by the range factor.
        // the square root stays in a register; ((1 - timeFactor) + 1) * sqrt is compared with the float volume (fcom dword); the scaled
        // distance is stored as a float (fst) but compared UNROUNDED with the unrounded volume * rangeFactor (fxch, fcompp)
        const X87::Ext dist = q.sqrt(q.e(headPointObject.z) * headPointObject.z + q.e(headPointObject.x) * headPointObject.x + q.e(headPointObject.y) * headPointObject.y);
        const float maxVolume = static_cast<float>(it->second.getMaxVolume());
        const X87::Ext hardDistance = (q.e(1.0) - timeFactor + 1.0) * dist;
        if (maxVolume < hardDistance.v)
            continue;
        const X87::Ext scaledExt = hardDistance * s_rangeFactor;
        const float scaled = scaledExt.toFloat();
        const X87::Ext limit = q.e(maxVolume) * s_rangeFactor;      // fild volume, fmul: the same value for the second test
        if (limit < scaledExt)
            continue;

        // scale by the angle between the view direction and the direction to the speaker (x1 straight ahead, x3 at right angles, x5 behind)
        const Transform::matrix_t &m = cameraInfo.o2w.matrix;
        const Vector frameK(m[0][2], m[1][2], m[2][2]);
        Vector toTarget((q.e(headPointWorld.x) - cameraPosition.x).toFloat(), (q.e(headPointWorld.y) - cameraPosition.y).toFloat(),
                        (q.e(headPointWorld.z) - cameraPosition.z).toFloat());
        toTarget.approximateNormalize();
        const X87::Ext dot = q.e(frameK.z) * toTarget.z + q.e(frameK.y) * toTarget.y + q.e(frameK.x) * toTarget.x;
        const X87::Ext oneMinusDot = q.e(1.0) - dot;
        const X87::Ext finalExt = ((oneMinusDot + oneMinusDot) + 1.0) * scaled;      // fmul dword [ebp-4]: the float scaled distance
        if (limit < finalExt)                                                       // fld st(1), fcompp: unrounded, then fstp dword as the key
            continue;
        const float finalDistance = finalExt.toFloat();
        s_depthMap.insert(std::make_pair(finalDistance, DepthEntry(&it->second, screenVector)));
    }

    const float chatBubbleFontSize = getBubbleFontSize();
    for (DepthMap::reverse_iterator rit = s_depthMap.rbegin(); rit != s_depthMap.rend(); ++rit)
    {
        const float worldDistance = rit->first;
        const BubbleStack &stack = *rit->second.first;
        const Vector &screenVector = rit->second.second;
        bool stacked = false;
        UIPoint target(static_cast<long>(ftol(screenVector.x)), static_cast<long>(ftol(screenVector.y)));
        const float oldOpacity = canvas.GetOpacity();
        UIRect lastExtent(0, 0, 0, 0);
        const BubbleStack::ElementList &elements = stack.getElements();

        for (BubbleStack::ElementList::const_iterator eit = elements.begin(); eit != elements.end(); ++eit)
        {
            const BubbleStack::Element &element = *eit;
            const X87::Ext volume = q.e(static_cast<double>(element.m_volume)) * s_rangeFactor;
            const float modifiedVolume = volume.toFloat();
            if (worldDistance > volume.v)
                continue;
            const float softLimit = (q.e(0.75) * volume.v).toFloat();
            const float range = (q.e(volume.v) - softLimit).toFloat();
            const float rangeRecip = (q.e(1.0) / range).toFloat();
            const float beyondSoft = (q.e(worldDistance) - softLimit).toFloat();
            const float raw = (-((q.e(1.0) / softLimit) * beyondSoft)).toFloat();
            // 0 unless raw > 0 (a NaN gives 0 too: test ah,5 / jp), at most 1
            const float textScale = !(raw > 0.0f) ? 0.0f : ((1.0f <= raw) ? 1.0f : raw);
            const long fontHeight = ftol(((q.e(textScale) * chatBubbleFontSize) * 4.5 + 12.0).v);
            UITextStyle *const style = host.getTextStyle(fontHeight);
            if (!style)
                continue;

            const bool top = (&element == &elements.back());
            const float topOpacity = top ? stack.getTopBubbleOpacity() : 1.0f;
            // the distance opacity stays in a register until it is multiplied by the top bubble opacity
            X87::Ext distanceOpacity = q.e(oldOpacity);
            if (softLimit < worldDistance)
                distanceOpacity = ((q.e(range) - beyondSoft) * rangeRecip) * oldOpacity;
            canvas.SetOpacity((distanceOpacity * topOpacity).toFloat());
            (void)modifiedVolume;

            renderBubble(canvas, *style, element, target, stacked, lastExtent);

            if (hasFlag(BF_minimized))
                break;
            target.y = lastExtent.top;
            stacked = true;
            if (lastExtent.top < 0)
                break;
        }
        canvas.SetOpacity(oldOpacity);
    }
}
