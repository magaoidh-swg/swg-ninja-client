// UITextStyle.cpp -- see UITextStyle.h. Floating point: the retail client runs x87 in 24-bit precision, i.e. single precision here.
#include "UITextStyle.h"

#include "UICanvas.h"
#include "UIFontCharacter.h"
#include "UIManager.h"
#include "UIOutputStream.h"
#include "UIPalette.h"
#include "UIRectangleStyle.h"
#include "UIRenderState.h"
#include "UIUtils.h"
#include "UIWidget.h"

#include <cstdlib>
#include <cwctype>
#include <string>

const char *const UITextStyle::TypeName = "TextStyle";                            // string pointer
const UILowerString UITextStyle::PropertyName::Leading("Leading");
const UILowerString UITextStyle::PropertyName::DropShadowsEnabled("DropShadowsEnabled");
const UILowerString UITextStyle::PropertyName::DropShadowDepth("DropShadowDepth");

namespace
{
    // the Japanese line breaking tables: characters a line must not end with / start with
    const unsigned short kNoLineEnd[30] = {
        0x0024, 0x0028, 0x005b, 0x005c, 0x007b, 0x00a2, 0x8165, 0x8167, 0x8169, 0x816b, 0x816d, 0x816f, 0x8171, 0x8173, 0x8175,
        0x8177, 0x8179, 0x818f, 0x8190, 0x8192, 0xff08, 0xff3b, 0xff5b, 0xff1c, 0x300c, 0xff62, 0x3014, 0x300a, 0x300e, 0x3010
    };
    const unsigned short kNoLineStart[105] = {
        0x0021, 0x0025, 0x0029, 0x002c, 0x002e, 0x003f, 0x005d, 0x007d, 0x00a1, 0x00a3, 0x00a4, 0x00a5, 0x00a7, 0x00a8, 0x00a9,
        0x00aa, 0x00ab, 0x00ac, 0x00ad, 0x00ae, 0x00af, 0x00b0, 0x00de, 0x00df, 0x3001, 0x3002, 0x300b, 0x300d, 0x300f, 0x3011,
        0x3015, 0x309b, 0x309c, 0x30fc, 0x8141, 0x8142, 0x8143, 0x8144, 0x8145, 0x8146, 0x8147, 0x8148, 0x8149, 0x814a, 0x814b,
        0x8152, 0x8153, 0x8154, 0x8155, 0x8158, 0x815b, 0x8166, 0x8168, 0x816a, 0x816c, 0x816e, 0x8170, 0x8172, 0x8174, 0x8176,
        0x8178, 0x817a, 0x818b, 0x818c, 0x818d, 0x818e, 0x8191, 0x8193, 0x81f1, 0x829f, 0x82a1, 0x82a3, 0x82a5, 0x82a7, 0x82c1,
        0x82e1, 0x82e3, 0x82e5, 0x82ec, 0x8340, 0x8342, 0x8344, 0x8346, 0x8348, 0x8362, 0x8383, 0x8385, 0x8387, 0x838e, 0x8395,
        0x8396, 0xff0c, 0xff0e, 0xff63, 0xff64, 0xff61, 0xff1f, 0xff01, 0xff09, 0xff3d, 0xff5d, 0xff70, 0xff1e, 0xff9e, 0xff9f
    };

    const wchar_t *const kAlignmentNames[3] = { L"Left", L"Center", L"Right" };

    inline int absInt(int v) { return v < 0 ? -v : v; }

    inline int atoiNarrow(const char *s) { return std::atoi(s); }
}

UITextStyle::LineState::LineState()
    : canvas(nullptr), alignment(0), begin(nullptr), end(nullptr), x(0), y(0), boxWidth(0), lineWidth(0), truncate(false), selectionStart(0),
      selectionEnd(0), selectionPass(false), maxCharacters(0), baseColor(UIColor::white), anchorX(0), escapeActive(false), hitIndexOut(nullptr), drawn(0),
      shadowPass(false)
{
}

UITextStyle::UITextStyle() : mLeading(0), mUnused(1.0f), mDropShadowsEnabled(false), mDropShadowDepth(nullptr)
{
    for (int i = 0; i < 256; ++i)
        mCharacters[i] = nullptr;
}

UITextStyle::~UITextStyle()
{
    for (int i = 0; i < 256; ++i)
        if (mCharacters[i])
            mCharacters[i]->Detach(this);
    std::vector<UIFontCharacter *> more;
    mMoreCharacters.collect(more);
    for (size_t i = 0; i < more.size(); ++i)
        more[i]->Detach(this);
    delete mDropShadowDepth;
    mDropShadowDepth = nullptr;
}

bool UITextStyle::IsA(const UITypeID type) const { return type == TUITextStyle || type == TUIStyle || type == TUIObject; }
const char *UITextStyle::GetTypeName() const { return TypeName; }
UIBaseObject *UITextStyle::Clone() const { return new UITextStyle; }

// ----------------------------------------------------------------------------------------------------------------------- STLport hash table

namespace
{
    // STLport's prime list for hashtable bucket counts (__stl_prime_list)
    const unsigned long kPrimes[] = { 53ul, 97ul, 193ul, 389ul, 769ul, 1543ul, 3079ul, 6151ul, 12289ul, 24593ul, 49157ul, 98317ul, 196613ul, 393241ul,
                                      786433ul, 1572869ul, 3145739ul, 6291469ul, 12582917ul, 25165843ul, 50331653ul, 100663319ul, 201326611ul,
                                      402653189ul, 805306457ul, 1610612741ul, 3221225473ul, 4294967291ul };

    size_t nextPrime(size_t n)
    {
        for (size_t i = 0; i < sizeof(kPrimes) / sizeof(kPrimes[0]); ++i)
            if (kPrimes[i] >= n)
                return kPrimes[i];
        return kPrimes[sizeof(kPrimes) / sizeof(kPrimes[0]) - 1];
    }
}

UITextStyle::GlyphTable::GlyphTable() : mBuckets(nextPrime(100), nullptr), mCount(0) {}

UITextStyle::GlyphTable::~GlyphTable()
{
    for (size_t b = 0; b < mBuckets.size(); ++b)
        for (Node *n = mBuckets[b]; n;)
        {
            Node *next = n->next;
            delete n;
            n = next;
        }
}

UIFontCharacter *UITextStyle::GlyphTable::find(unsigned short key) const
{
    for (Node *n = mBuckets[key % mBuckets.size()]; n; n = n->next)
        if (n->key == key)
            return n->glyph;
    return nullptr;
}

UIFontCharacter *UITextStyle::GlyphTable::replace(unsigned short key, UIFontCharacter *glyph)
{
    for (Node *n = mBuckets[key % mBuckets.size()]; n; n = n->next)
        if (n->key == key)
        {
            UIFontCharacter *previous = n->glyph;
            n->glyph = glyph;
            return previous;
        }
    // resize(num_elements + 1): grow to the next prime and move every node to the head of its new bucket
    if (mCount + 1 > mBuckets.size())
    {
        const size_t n = nextPrime(mCount + 1);
        if (n > mBuckets.size())
        {
            std::vector<Node *> grown(n, nullptr);
            for (size_t b = 0; b < mBuckets.size(); ++b)
            {
                Node *first = mBuckets[b];
                while (first)
                {
                    mBuckets[b] = first->next;
                    const size_t target = first->key % n;
                    first->next = grown[target];
                    grown[target] = first;
                    first = mBuckets[b];
                }
            }
            mBuckets.swap(grown);
        }
    }
    Node *node = new Node;
    node->key = key;
    node->glyph = glyph;
    Node *&head = mBuckets[key % mBuckets.size()];
    node->next = head;
    head = node;
    ++mCount;
    return nullptr;
}

UIFontCharacter *UITextStyle::GlyphTable::erase(unsigned short key)
{
    Node **link = &mBuckets[key % mBuckets.size()];
    while (*link)
    {
        if ((*link)->key == key)
        {
            Node *dead = *link;
            UIFontCharacter *glyph = dead->glyph;
            *link = dead->next;
            delete dead;
            --mCount;
            return glyph;
        }
        link = &(*link)->next;
    }
    return nullptr;
}

void UITextStyle::GlyphTable::collect(std::vector<UIFontCharacter *> &out) const
{
    for (size_t b = 0; b < mBuckets.size(); ++b)
        for (Node *n = mBuckets[b]; n; n = n->next)
            out.push_back(n->glyph);
}

const UIFontCharacter *UITextStyle::GetCharacter(unsigned short code) const
{
    if (code > 0xff)
    {
        if (const UIFontCharacter *glyph = mMoreCharacters.find(code))
            return glyph;
    }
    else if (mCharacters[code])
        return mCharacters[code];
    return mCharacters[0];
}

const UIPoint &UITextStyle::GetDropShadowDepth() const { return mDropShadowDepth ? *mDropShadowDepth : UIPoint::one; }

// the depth object is only created for a value that differs from the default
void UITextStyle::SetDropShadowDepth(const UIPoint &depth)
{
    if (!mDropShadowDepth && depth != UIPoint::one)
        mDropShadowDepth = new UIPoint(0, 0);
    if (mDropShadowDepth)
        *mDropShadowDepth = depth;
}

bool UITextStyle::AddChild(UIBaseObject *child)
{
    if (!child || !child->IsA(TUIFontCharacter))
        return false;
    UIFontCharacter *glyph = static_cast<UIFontCharacter *>(child);
    const unsigned short index = glyph->GetIndex();
    glyph->Attach(this);
    if (index < 0x100)
    {
        if (mCharacters[index])
            mCharacters[index]->Detach(this);
        mCharacters[index] = glyph;
        glyph->SetParent(this);
        return true;
    }
    if (UIFontCharacter *previous = mMoreCharacters.replace(index, glyph))
        previous->Detach(this);
    glyph->SetParent(this);
    return true;
}

bool UITextStyle::RemoveChild(UIBaseObject *child)
{
    if (!child || !child->IsA(TUIFontCharacter))
        return false;
    UIFontCharacter *glyph = static_cast<UIFontCharacter *>(child);
    const unsigned short index = glyph->GetIndex();
    if (index < 0x100)
    {
        if (mCharacters[index] == glyph)
        {
            mCharacters[index]->Detach(this);
            mCharacters[index] = nullptr;
            return true;
        }
        return false;
    }
    UIFontCharacter *removed = mMoreCharacters.erase(index);
    if (!removed)
        return false;
    removed->Detach(this);
    return true;
}

UIBaseObject *UITextStyle::GetChild(const char *name) const
{
    for (int i = 0; i < 256; ++i)
        if (mCharacters[i] && mCharacters[i]->IsName(name))
            return mCharacters[i];
    std::vector<UIFontCharacter *> more;
    mMoreCharacters.collect(more);
    for (size_t i = 0; i < more.size(); ++i)
        if (more[i]->IsName(name))
            return more[i];
    return nullptr;
}

void UITextStyle::GetChildren(UIObjectList &out) const
{
    for (int i = 0; i < 256; ++i)
        if (mCharacters[i])
            out.push_back(mCharacters[i]);
    std::vector<UIFontCharacter *> more;
    mMoreCharacters.collect(more);
    for (size_t i = 0; i < more.size(); ++i)
        out.push_back(more[i]);
}

unsigned long UITextStyle::GetChildCount() const
{
    unsigned long count = 0;
    for (int i = 0; i < 256; ++i)
        if (mCharacters[i])
            ++count;
    return count + static_cast<unsigned long>(mMoreCharacters.size());
}

void UITextStyle::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::Leading);
    in.push_back(PropertyName::DropShadowsEnabled);
    in.push_back(PropertyName::DropShadowDepth);
    UIBaseObject::GetPropertyNames(in, forCopy);
}

bool UITextStyle::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::Leading)
    {
        long leading = mLeading;
        const bool ok = UIUtils::ParseLong(value, leading);
        mLeading = leading;
        return ok;
    }
    if (name == PropertyName::DropShadowsEnabled)
    {
        bool enabled = false;
        if (!UIUtils::ParseBoolean(value, enabled))
            return false;
        mDropShadowsEnabled = enabled;
        return true;
    }
    if (name == PropertyName::DropShadowDepth)
    {
        UIPoint depth(0, 0);
        if (!UIUtils::ParsePoint(value, depth))
            return false;
        SetDropShadowDepth(depth);
        return true;
    }
    return UIBaseObject::SetProperty(name, value);
}

bool UITextStyle::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Leading)
        return UIUtils::FormatLong(value, mLeading);
    if (name == PropertyName::DropShadowsEnabled)
        return UIUtils::FormatBoolean(value, mDropShadowsEnabled);
    if (name == PropertyName::DropShadowDepth)
        return UIUtils::FormatPoint(value, GetDropShadowDepth());
    return UIBaseObject::GetProperty(name, value);
}

void UITextStyle::CopyPropertiesFrom(const UIBaseObject &rhs)
{
    UIBaseObject::CopyPropertiesFrom(rhs);
    if (rhs.IsA(TUITextStyle))
    {
        const UITextStyle &other = static_cast<const UITextStyle &>(rhs);
        SetDropShadowDepth(other.GetDropShadowDepth());
        mDropShadowsEnabled = other.mDropShadowsEnabled;
    }
}

// ------------------------------------------------------------------------------------------------------------------------------ alignment names

// tested in the order Left, Center, Right; the value must be a non-empty prefix (case-insensitive)
bool UITextStyle::ParseHorizontalAlignment(const UIString &value, int &out)
{
    for (int i = 0; i < 3; ++i)
    {
        const std::wstring name(kAlignmentNames[i]);
        if (value.empty() || value.size() > name.size())
            continue;
        bool match = true;
        for (size_t c = 0; c < value.size() && match; ++c)
            match = std::towlower(static_cast<wint_t>(value[c])) == std::towlower(static_cast<wint_t>(name[c]));
        if (match)
        {
            out = i;
            return true;
        }
    }
    return false;
}

void UITextStyle::FormatHorizontalAlignment(UIString &out, int alignment)
{
    const wchar_t *name = alignment == 0 ? kAlignmentNames[0] : (alignment == 1 ? kAlignmentNames[1] : kAlignmentNames[2]);
    out.clear();
    for (const wchar_t *c = name; *c; ++c)
        out.push_back(static_cast<char16_t>(*c));
}

// ------------------------------------------------------------------------------------------------------------------------------------ escapes

const char16_t *UITextStyle::ParseEscape(const char16_t *cur, const char16_t *end, bool &literalBackslash, int *tabX, int *anchorX)
{
    literalBackslash = false;
    const char16_t *p = cur;
    const char16_t *result = end;
    if (p == end)
        return result;
    if (*p != u'\\')
        return p;
    result = p + 1;
    if (result == end)
        return result;
    const char16_t c = *result;
    if (c == u'\\')
    {
        literalBackslash = true;
        return result;
    }
    if (c == u'#')
    {
        result = p + 2;
        if (result != end)
        {
            if (*result == u'.')
                return p + 3;
            if (*result == u'p')
            {
                result = p + 3;
                if (result != end)
                {
                    while (*result != u' ')
                    {
                        ++result;
                        if (result == end)
                            return result;
                    }
                }
            }
            else
            {
                int consumed = 0;
                while (result != end)
                {
                    ++result;
                    ++consumed;
                    if (consumed > 5)
                        return result;
                }
            }
        }
    }
    else if (c == u'@')
    {
        result = p + 2;
        if (result != end)
        {
            const char first = static_cast<char>(*result);
            result = p + 3;
            if (result != end)
            {
                char digits[4] = { first, static_cast<char>(*result), 0, 0 };
                const int value = atoiNarrow(digits) * 0x15;
                if (tabX && *tabX <= value)
                    *tabX = value;
                return p + 4;
            }
        }
    }
    else if (c == u'>')
    {
        result = p + 2;
        char digits[4] = { 0, 0, 0, 0 };
        for (int n = 0; result != end && n < 3; ++n)
            digits[n] = static_cast<char>(*result++);
        if (anchorX)
            *anchorX = atoiNarrow(digits);
    }
    return result;
}

const char16_t *UITextStyle::ParseColorEscape(const char16_t *cur, const char16_t *end, const UIColor &defaultColor, UIColor &outColor)
{
    const char16_t *p = cur;
    if (p == end || *p != u'#')
        return p;
    UIString text;
    text.push_back(*p);
    ++p;
    if (p == end)
        return p;
    if (*p == u'.')
    {
        outColor = defaultColor;
        return cur + 2;
    }
    if (*p == u'p')
    {
        text.clear();
        p = cur + 2;
        while (p != end)
        {
            const char16_t c = *p;
            if (c == u' ')
            {
                ++p;
                break;
            }
            text.push_back(c);
            ++p;
        }
        UIPalette *palette = UIPalette::GetDefaultPalette();
        if (palette)
            palette->GetColor(UILowerString(UIUnicode::wideToNarrow(text)), outColor);
        return p;
    }
    int count = 0;
    do
    {
        if (p == end)
            break;
        text.push_back(*p);
        ++p;
        ++count;
    } while (count < 6);
    if (count == 6)
        UIUtils::ParseColor(text, outColor);
    return p;
}

// ---------------------------------------------------------------------------------------------------------------------------------- measuring

void UITextStyle::GetTextExtent(const UIString &text, int &width, int &leading, bool lastGlyphAdvance, bool escapes) const
{
    width = 0;
    leading = static_cast<int>(mLeading);
    bool literal = false;
    int anchor = 0;
    const char16_t *const end = text.data() + text.size();
    for (const char16_t *p = text.data(); p != end; ++p)
    {
        const char16_t c = *p;
        if (c == 9)
        {
            width = (width - width % 0x15) + 0x15;
        }
        else if (escapes && !literal && c == u'\\')
        {
            const char16_t *next = ParseEscape(p, end, literal, &width, &anchor);
            if (anchor > width)
                width = anchor;
            if (next == end)
                return;
            if (next != p)
            {
                p = next - 1;
                continue;
            }
        }
        literal = false;
        const UIFontCharacter *glyph = GetCharacter(c);
        if (glyph)
        {
            if (p + 1 == end && !lastGlyphAdvance)
                width += glyph->GetSize().x;
            else
                width += glyph->GetAdvance();
        }
    }
}

void UITextStyle::LayoutText(const UIString &text, int maxLines, int maxWidth, int &outWidth, int &outHeight, std::vector<const char16_t *> *lineStarts,
                             std::vector<int> *lineWidths, bool keepTrailingSpace, bool escapes, bool forceDefaultWrap) const
{
    outWidth = 0;
    outHeight = 0;
    const char16_t *const textBegin = text.data();
    const char16_t *const textEnd = text.data() + text.size();
    const int requestedWidth = maxWidth;
    int indent = 0;   // local_1c: the column "\\>nnn" set
    if (textBegin == textEnd)
        goto finish;
    {
        int trailingSpace = 0;   // iVar17
        int curWidth = 0;        // local_10
        bool lineBreakPending = false;   // local_5
        int breakWidth = 0;      // local_18: width up to the last break opportunity
        bool literalBackslash = false;   // local_6
        int lastAdvance = 0;     // local_28
        bool startedLine = false;   // local_7
        int lineCounter = 1;     // local_30
        const char16_t *lineStart = textBegin;   // local_24
        const char16_t *lastBreak = textEnd;     // local_20
        const bool japanese = !forceDefaultWrap && UIManager::gUIManager().GetLocale() == "ja";
        if (maxLines == 1)
            maxWidth = 0x4000;
        const char16_t *cur = textBegin;
        for (;;)
        {
            if (lineBreakPending)
            {
                startedLine = true;
                if (!keepTrailingSpace && trailingSpace != 0)
                    curWidth -= trailingSpace;
                if (lineStarts)
                    lineStarts->push_back(lineStart);
                if (lineWidths)
                    lineWidths->push_back(curWidth);
                if (curWidth > outWidth)
                    outWidth = curWidth;
                outHeight += static_cast<int>(mLeading);
                lastBreak = textEnd;
                trailingSpace = 0;
                ++lineCounter;
                lineBreakPending = false;
                breakWidth = 0;
                curWidth = indent;
                lastAdvance = 0;
                lineStart = cur;
                maxWidth = (lineCounter == maxLines) ? 0x4000 : requestedWidth;
            }
            if (cur == textEnd)
                break;
            const char16_t c = *cur;
            startedLine = false;
            if (c == 0xd)
            {
                ++cur;
                continue;
            }
            if (c == 10)
            {
                lineBreakPending = true;
                ++cur;
                continue;
            }
            if (escapes && !literalBackslash && c == u'\\')
            {
                const char16_t *next = ParseEscape(cur, textEnd, literalBackslash, &curWidth, &indent);
                if (indent > curWidth)
                    curWidth = indent;
                if (next == textEnd)
                    goto afterLoop;
                if (next != cur)
                {
                    cur = next;
                    continue;
                }
            }
            literalBackslash = false;
            const UIFontCharacter *glyph = GetCharacter(c);
            if (!glyph)
            {
                ++cur;
                continue;
            }
            const int advance = glyph->GetAdvance();
            if (!keepTrailingSpace)
            {
                trailingSpace = 0;
                lastAdvance = 0;
            }
            if (maxWidth == 0 || curWidth <= indent || advance + curWidth <= maxWidth)
            {
                curWidth += advance;
                if (c == u' ' || c == u'-' || c == u',' || c == u';' || c == 0x30fb)
                {
                    lastBreak = cur;
                    breakWidth = curWidth;
                    if (c == u' ')
                        breakWidth = curWidth - advance;
                    else if (!keepTrailingSpace)
                        breakWidth = curWidth - trailingSpace;
                }
                trailingSpace = lastAdvance;
                if (japanese)
                {
                    bool canBreak = true;
                    for (size_t i = 0; i < sizeof(kNoLineEnd) / sizeof(kNoLineEnd[0]); ++i)
                        if (kNoLineEnd[i] == c)
                            canBreak = false;
                    if ((c > 0x60 && c < 0x7b) || (c > 0x40 && c < 0x5b))
                        canBreak = false;
                    if (cur + 1 != textEnd)
                        for (size_t i = 0; i < sizeof(kNoLineStart) / sizeof(kNoLineStart[0]); ++i)
                            if (cur[1] == kNoLineStart[i])
                                canBreak = false;
                    if (canBreak)
                    {
                        lastBreak = cur;
                        breakWidth = curWidth;
                    }
                }
                ++cur;
                continue;
            }
            // the glyph does not fit on this line
            if (lastBreak == textEnd)
            {
                if (cur != textBegin)
                    --cur;
                lineBreakPending = true;
                ++cur;
            }
            else
            {
                curWidth = breakWidth;
                lineBreakPending = true;
                cur = lastBreak + 1;
            }
        }
    afterLoop:
        if (startedLine || curWidth != 0)
        {
            if (startedLine || curWidth < 0)
                curWidth = indent;
            if (!keepTrailingSpace && trailingSpace != 0)
                curWidth -= trailingSpace;
            if (lineStarts)
                lineStarts->push_back(lineStart);
            if (lineWidths)
                lineWidths->push_back(curWidth);
            if (curWidth > outWidth)
                outWidth = curWidth;
            outHeight += static_cast<int>(mLeading);
        }
    }
finish:
    if (lineWidths)
        lineWidths->push_back(0);
    if (lineStarts)
        lineStarts->push_back(textEnd);
}

void UITextStyle::GetTextSize(const UIString &text, int maxWidth, int &outWidth, int &outHeight, bool keepTrailingSpace, bool escapes) const
{
    LayoutText(text, -1, maxWidth, outWidth, outHeight, nullptr, nullptr, keepTrailingSpace, escapes, false);
}

// ------------------------------------------------------------------------------------------------------------------------------------ drawing

int UITextStyle::RenderLine(LineState &s, const UIRectangleStyle *background) const
{
    if (!UIRenderState::GetTextEnabled() && !s.selectionPass && s.hitIndexOut == nullptr)
        return 0;

    const UIPoint shadowDepth = GetDropShadowDepth();   // piVar4 (local_64 / local_60)

    // a drop shadow is drawn first, by drawing the same line again, black, one pixel (the global offset) to the lower right
    if (UIRenderState::GetDropShadowsEnabled() && !s.shadowPass &&
        (mDropShadowsEnabled || (UIRenderState::GetBrightTextShadows() && static_cast<unsigned>(s.baseColor.b) + s.baseColor.g + s.baseColor.r >= 200)))
    {
        LineState shadow(s);
        const UIPoint offset = UIRenderState::GetShadowOffset();
        shadow.x += offset.x;
        shadow.boxWidth -= offset.x;
        shadow.lineWidth -= offset.x;
        shadow.y += offset.y;
        shadow.baseColor = UIColor::black;
        shadow.shadowPass = true;
        UIColor savedColor = s.canvas ? s.canvas->GetColor() : UIColor::white;
        RenderLine(shadow, nullptr);
        if (s.canvas)
        {
            UIColor restored = s.canvas->GetColor();
            restored.r = savedColor.r;
            restored.g = savedColor.g;
            restored.b = savedColor.b;
            s.canvas->SetColor(restored);
        }
    }

    UICanvas *const canvas = s.canvas;
    float savedOpacity = 0.0f;
    if (canvas)
    {
        savedOpacity = canvas->GetOpacity();
        canvas->SetOpacity(UIWidget::ComputeRelativeOpacity(savedOpacity, UIRenderState::GetTextOpacityRelativeMin()));
        if (s.shadowPass)
        {
            UIColor c = canvas->GetColor();
            c.r = s.baseColor.r;
            c.g = s.baseColor.g;
            c.b = s.baseColor.b;
            canvas->SetColor(c);
        }
    }

    const int y = s.y;
    int x = s.x > s.anchorX ? s.x : s.anchorX;   // local_c
    if (s.lineWidth > 0)
    {
        if (s.alignment == A_Right)
            x += s.boxWidth - s.lineWidth;
        else if (s.alignment == A_Center && s.lineWidth < s.boxWidth)
            x += (s.boxWidth - s.lineWidth) / 2;
    }

    const UIFontCharacter *ellipsis = nullptr;
    int ellipsisAdvance = 0;
    if (s.truncate)
    {
        ellipsis = GetCharacter(0x2e);
        if (ellipsis)
            ellipsisAdvance = ellipsis->GetAdvance();
    }

    int limit = 0;   // local_38
    bool needEllipsis = false;   // local_f
    if (s.truncate)
    {
        if (x < 1)
            x = 0;
        const int lineRight = s.lineWidth + x;
        const int boxRight = s.x + s.boxWidth;
        limit = lineRight <= boxRight ? lineRight : boxRight;
        needEllipsis = s.boxWidth < s.lineWidth;
        if (needEllipsis)
            limit -= ellipsisAdvance * 3;
    }

    const UIFontCharacter *previous = nullptr;   // local_28
    int index = 0;                               // local_2c
    bool hitDone = false;                        // local_d
    const char16_t *p = s.begin;
    const char16_t *const end = s.end;
    int leadingValue = static_cast<int>(mLeading);

    while (p != end)
    {
        const char16_t c = *p;
        bool draw = false;
        unsigned short drawCode = 0;
        if (c == 0xd)
        {
            // skipped
        }
        else if (c == 9)
        {
            x += 0x15 - x % 0x15;
        }
        else if (c == 10 && !s.selectionPass)
        {
            break;
        }
        else
        {
            bool decided = false;
            if (c == u'\\' && c != 10)
            {
                s.escapeActive = !s.escapeActive;
                if (s.escapeActive)
                    decided = true;           // the first backslash only opens an escape
                else
                {
                    draw = true;              // "\\\\": the literal backslash
                    drawCode = c;
                    decided = true;
                }
            }
            if (!decided)
            {
                if (s.escapeActive)
                {
                    s.escapeActive = false;
                    if (c == u'#')
                    {
                        UIColor parsed = canvas ? canvas->GetColor() : UIColor::white;
                        const char16_t *next = ParseColorEscape(p, end, s.baseColor, parsed);
                        if (!s.selectionPass && canvas && !s.shadowPass)
                        {
                            UIColor c2 = canvas->GetColor();
                            c2.r = parsed.r;
                            c2.g = parsed.g;
                            c2.b = parsed.b;
                            canvas->SetColor(c2);
                        }
                        p = next - 1;
                    }
                    else if (c == u'@')
                    {
                        bool literal = false;
                        int dummy = 0;
                        --p;
                        const char16_t *next = ParseEscape(p, end, literal, &x, &dummy);
                        p = next - 1;
                    }
                    else if (c == u'>')
                    {
                        bool literal = false;
                        int dummy = 0;
                        --p;
                        const char16_t *next = ParseEscape(p, end, literal, &dummy, &s.anchorX);
                        if (x < s.anchorX)
                            x = s.anchorX;
                        p = next - 1;
                    }
                    else
                    {
                        draw = true;
                        drawCode = (c == 10) ? 0x20 : c;
                    }
                }
                else
                {
                    draw = true;
                    drawCode = (c == 10) ? 0x20 : c;
                }
            }
        }

        if (draw)
        {
            const UIFontCharacter *glyph = GetCharacter(drawCode);
            if (glyph)
            {
                const int previousAdvance = previous ? previous->GetAdvance() : 0;
                const int advance = glyph->GetAdvance();
                if (s.hitIndexOut == nullptr)
                {
                    if (0 < s.maxCharacters && s.maxCharacters <= s.drawn)
                        break;
                    if (s.truncate && ellipsis && needEllipsis && limit < advance + x)
                    {
                        // out of room: three dots and stop
                        const UISize dotSize(ellipsis->GetSize().x, leadingValue);
                        for (int dot = 0; dot < 3; ++dot)
                        {
                            if (canvas)
                                canvas->BltFromNoScaleOrRotate(ellipsis->GetSourceCanvas(), ellipsis->GetSourcePoint(), UIPoint(x, y), dotSize);
                            x += ellipsis->GetAdvance();
                        }
                        ++s.drawn;
                        break;
                    }
                    if (canvas)
                    {
                        if (!s.selectionPass)
                        {
                            const UISize glyphSize(glyph->GetSize().x, leadingValue);
                            x += glyph->GetAdvancePre();
                            if (background)
                            {
                                const int bx = x - shadowDepth.x;
                                const int by = y - shadowDepth.y;
                                const UISize backgroundSize(glyphSize.x + shadowDepth.x * 2, leadingValue + shadowDepth.y * 2);
                                canvas->Translate(bx, by);
                                background->Render(0, *canvas, backgroundSize);
                                canvas->Translate(-bx, -by);
                            }
                            canvas->BltFromNoScaleOrRotate(glyph->GetSourceCanvas(), glyph->GetSourcePoint(), UIPoint(x, y), glyphSize);
                            x -= glyph->GetAdvancePre();
                        }
                        else if (s.selectionStart <= index && index < s.selectionEnd)
                        {
                            canvas->BltFromNoScaleOrRotate(nullptr, glyph->GetSourcePoint(), UIPoint(x, y), UISize(advance, leadingValue));
                        }
                        ++s.drawn;
                    }
                }
                else if (!hitDone && (s.selectionEnd < x || (x - previousAdvance / 2 <= s.selectionEnd && s.selectionEnd < advance / 2 + x)))
                {
                    hitDone = true;
                    *s.hitIndexOut = index;
                }
                previous = glyph;
                x += advance;
            }
        }
        ++p;
        ++index;
    }

    if (s.hitIndexOut && !hitDone)
        *s.hitIndexOut = index > 0 ? index : 0;

    if (canvas)
        canvas->SetOpacity(savedOpacity);
    return x;
}

void UITextStyle::RenderText(int alignment, const std::vector<const char16_t *> &lineStarts, const std::vector<int> &lineWidths, UICanvas &canvas,
                             const UIPoint &origin, const UISize &boxSize, int maxLines, bool truncate, int maxCharacters,
                             const UIRectangleStyle *background) const
{
    if (!UIRenderState::GetTextEnabled())
        return;
    const UIRect &clip = canvas.GetClipRaw();
    const UIPoint &translation = canvas.GetTranslation();
    const int clipBottom = clip.bottom - translation.y;
    const int clipRight = clip.right - translation.x;
    const int lineCount = static_cast<int>(lineStarts.size());
    UIRect visible(origin.x, origin.y, clipRight, (lineCount - 1) * static_cast<int>(mLeading) + origin.y);
    if (!UIUtils::ClipRect(visible, clip.left - translation.x, clip.top - translation.y, clipRight, clipBottom))
        return;

    int first, last;
    if (mLeading == 0)
    {
        UIManager::reportUnimplemented("UITextStyle::RenderText: the text style has an mLeading of zero");
        first = 0;
        last = 2;
    }
    else
    {
        first = (visible.top - origin.y) / static_cast<int>(mLeading);
        last = (visible.bottom - origin.y) / static_cast<int>(mLeading) + 2;
    }
    if (lineCount < last)
        last = lineCount;

    LineState s;
    s.canvas = &canvas;
    s.alignment = alignment;
    s.x = origin.x;
    s.y = static_cast<int>(mLeading) * first + origin.y;
    s.boxWidth = boxSize.x;
    s.maxCharacters = maxCharacters;
    s.baseColor = canvas.GetColor();

    int drawnLines = 0;
    int leading = static_cast<int>(mLeading);
    int lineY = s.y;
    for (int line = first; line < last - 1; ++line)
    {
        if (0 < maxLines && maxLines <= drawnLines)
            return;
        if (visible.top <= leading + lineY)
        {
            if (visible.bottom < lineY)
                return;
            s.begin = lineStarts[line];
            s.end = lineStarts[line + 1];
            s.lineWidth = lineWidths[line];
            ++drawnLines;
            if (truncate && drawnLines == maxLines && maxLines != 0)
            {
                s.end = lineStarts.back();
                s.truncate = true;
            }
            s.y = lineY;
            RenderLine(s, background);
            leading = static_cast<int>(mLeading);
            lineY += leading;
        }
    }
}

void UITextStyle::RenderText(int alignment, const UIString &text, UICanvas &canvas, const UIPoint &origin, const int *wrapWidth, int maxLines, bool truncate,
                             bool forceDefaultWrap) const
{
    if (!UIRenderState::GetTextEnabled())
        return;
    std::vector<const char16_t *> lineStarts;
    std::vector<int> lineWidths;
    int maxWidth = 0;
    if (wrapWidth && (maxLines != 1 || !truncate))
        maxWidth = *wrapWidth;
    int width = 0;
    int height = 0;
    LayoutText(text, maxLines, maxWidth, width, height, &lineStarts, &lineWidths, true, true, forceDefaultWrap);
    const UIRect &clip = canvas.GetClipRaw();
    const UIPoint &translation = canvas.GetTranslation();
    int left = clip.left - translation.x;
    const int top = clip.top - translation.y;
    int right = clip.right - translation.x;
    const int bottom = clip.bottom - translation.y;
    if (origin.x >= left)
        left = origin.x;
    if (wrapWidth)
    {
        const int limit = *wrapWidth + origin.x;
        if (!(right < limit))
            right = limit;
    }
    const UISize box(right - left, bottom - top);
    RenderText(alignment, lineStarts, lineWidths, canvas, origin, box, maxLines, truncate, -1, nullptr);
}

UIPoint UITextStyle::GetCharacterPosition(int alignment, const std::vector<const char16_t *> &lineStarts, const std::vector<int> &lineWidths,
                                          const UIPoint &origin, int boxWidth, int index) const
{
    LineState s;
    s.alignment = alignment;
    s.x = origin.x;
    s.y = origin.y;
    s.boxWidth = boxWidth;
    const int count = static_cast<int>(lineStarts.size());
    int characters = 0;
    for (int line = 0; line < count && characters < index; ++line)
    {
        const char16_t *begin = lineStarts[line];
        // the original reads one entry past the last start when the index lies beyond the text; stay inside the table instead
        const char16_t *lineEnd = line + 1 < count ? lineStarts[line + 1] : begin;
        const int next = static_cast<int>(lineEnd - begin) + characters;
        if (index <= next)
        {
            const int inLine = index - characters;
            if (inLine < 1 || begin[inLine - 1] != 10)
            {
                s.begin = begin;
                s.end = begin + inLine;
                s.lineWidth = line < static_cast<int>(lineWidths.size()) ? lineWidths[line] : 0;
                return UIPoint(RenderLine(s, nullptr), s.y);
            }
        }
        s.y += static_cast<int>(mLeading);
        characters = next;
    }
    return UIPoint(origin.x, s.y);
}

int UITextStyle::GetCharacterAtPoint(int alignment, const std::vector<const char16_t *> &lineStarts, const std::vector<int> &lineWidths, const UIPoint &origin,
                                     int boxWidth, int maxLines, const UIPoint &point) const
{
    if (lineStarts.empty())
        return 0;
    const int count = static_cast<int>(lineStarts.size());
    const int lines = count - 1;
    if (point.y < origin.y)
        return 0;
    LineState s;
    s.alignment = alignment;
    s.x = origin.x;
    s.y = origin.y;
    s.boxWidth = boxWidth;
    s.truncate = true;
    s.selectionEnd = point.x;   // the x being looked for (see RenderLine)
    int hit = 0;
    s.hitIndexOut = &hit;
    for (int line = 0; line < lines; ++line)
    {
        if (0 < maxLines && maxLines <= line)
            break;
        const int nextY = s.y + static_cast<int>(mLeading);
        if (point.y < nextY || line == count - 2)
        {
            hit = 0;
            s.begin = lineStarts[line];
            s.end = lineStarts[line + 1];
            s.lineWidth = lineWidths[line];
            RenderLine(s, nullptr);
            return static_cast<int>(lineStarts[line] - lineStarts[0]) + hit;
        }
        s.y = nextY;
    }
    return static_cast<int>(lineStarts.back() - lineStarts.front());
}

void UITextStyle::RenderSelection(int alignment, const std::vector<const char16_t *> &lineStarts, const std::vector<int> &lineWidths, UICanvas &canvas,
                                  const UIPoint &origin, const UISize &boxSize, int maxLines, int selectionStart, int selectionEnd) const
{
    const UIRect &clip = canvas.GetClipRaw();
    const UIPoint &translation = canvas.GetTranslation();
    const int clipBottom = clip.bottom - translation.y;
    const int clipRight = clip.right - translation.x;
    const int lineCount = static_cast<int>(lineStarts.size());
    UIRect visible(origin.x, origin.y, clipRight, (lineCount - 1) * static_cast<int>(mLeading) + origin.y);
    if (!UIUtils::ClipRect(visible, clip.left - translation.x, clip.top - translation.y, clipRight, clipBottom))
        return;

    int leading = static_cast<int>(mLeading);
    const int first = (visible.top - origin.y) / leading;
    int last = (visible.bottom - origin.y) / leading + 2;
    if (lineCount < last)
        last = lineCount;

    LineState s;
    s.canvas = &canvas;
    s.alignment = alignment;
    s.x = origin.x;
    s.y = origin.y;
    s.boxWidth = boxSize.x;
    s.selectionPass = true;
    s.baseColor = UIColor::white;

    int drawnLines = 0;
    int characterOffset = 0;   // iVar3: index of the first character of the line
    for (int line = 0; line < last - 1; ++line)
    {
        if (0 < maxLines && maxLines <= drawnLines)
            return;
        if (selectionEnd <= characterOffset)
            return;
        if (visible.bottom < s.y)
            return;
        s.begin = lineStarts[line];
        s.end = lineStarts[line + 1];
        const int nextOffset = static_cast<int>(s.end - s.begin) + characterOffset;
        if (visible.top <= leading + s.y && first <= line)
        {
            if (selectionStart <= characterOffset || selectionStart <= nextOffset)
            {
                s.lineWidth = lineWidths[line];
                s.selectionEnd = selectionEnd - characterOffset;
                s.selectionStart = selectionStart - characterOffset;
                RenderLine(s, nullptr);
            }
            ++drawnLines;
        }
        leading = static_cast<int>(mLeading);
        s.y += leading;
        characterOffset = nextOffset;
    }
}
