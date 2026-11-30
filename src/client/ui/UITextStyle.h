// UITextStyle.h -- a bitmap font: up to 256 low glyphs in a table, the rest in a map, plus the leading and the drop shadow settings; it measures,
// wraps and draws UIString text on a UICanvas, with the in-band escapes of the SWG UI text ("\\#RRGGBB", "\\#.", "\\#pname ", "\\@nn", "\\>nnn").
//
// Also here: the hit-testing / caret helpers (position of a character) and (character at a point) and the one-call wrapper
// (layout + clip + draw, used by UIButton).  Reported as UNIMPLEMENTED when reached: RenderText with a text style whose leading is zero.
#ifndef SWG_CLIENT_UI_UITEXTSTYLE_H
#define SWG_CLIENT_UI_UITEXTSTYLE_H

#include "UIStyle.h"

#include <map>
#include <vector>

class UICanvas;
class UIFontCharacter;
class UIRectangleStyle;

class UITextStyle : public UIStyle
{
public:
    static const char *const TypeName;   // "TextStyle"

    struct PropertyName
    {
        static const UILowerString Leading;
        static const UILowerString DropShadowsEnabled;
        static const UILowerString DropShadowDepth;
    };

    // horizontal / vertical alignment values of UIText ("Left", "Center", "Right" / "Top", "Center", "Bottom")
    enum Alignment { A_Left = 0, A_Center = 1, A_Right = 2 };

    // The state of one text line while it is drawn (the 0x4c byte block receives); also used for the selection highlight pass.
    struct LineState
    {
        LineState();
        UICanvas *canvas;            // [0x00]
        int alignment;               // [0x04] A_Left / A_Center / A_Right
        const char16_t *begin;       // [0x08] first character of the line
        const char16_t *end;         // [0x0c] one past the last character
        int x;                       // [0x10] left edge of the text box
        int y;                       // [0x14] top of the line
        int boxWidth;                // [0x18] width of the text box
        int lineWidth;               // [0x1c] measured width of this line
        bool truncate;               // [0x20] replace what does not fit by "..."
        int selectionStart;          // [0x24] character index range highlighted in the selection pass
        int selectionEnd;            // [0x28]
        bool selectionPass;          // [0x2c] fill the glyph cells of the selection instead of drawing glyphs
        int maxCharacters;           // [0x30] stop after this many characters (<= 0: no limit); the running count is `drawn`
        UIColor baseColor;           // [0x34] colour "\\#." restores
        int anchorX;                 // [0x38] minimum x set by "\\>nnn"
        bool escapeActive;           // [0x3c] a backslash was seen
        int *hitIndexOut;            // [0x40] when set: find the character index at x instead of drawing
        int drawn;                   // [0x44] characters drawn so far
        bool shadowPass;             // [0x48] drawing the drop shadow
    };

    UITextStyle();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void CopyPropertiesFrom(const UIBaseObject &);
    virtual bool AddChild(UIBaseObject *);
    virtual bool RemoveChild(UIBaseObject *);
    virtual UIBaseObject *GetChild(const char *name) const;
    virtual void GetChildren(UIObjectList &) const;
    virtual unsigned long GetChildCount() const;

    // the glyph for `code`; the glyph of code 0 when the style has none for it (may be null for an empty style)
    const UIFontCharacter *GetCharacter(unsigned short code) const;
    long GetLeading() const { return mLeading; }
    void SetLeading(long leading) { mLeading = leading; }
    bool GetDropShadowsEnabled() const { return mDropShadowsEnabled; }
    const UIPoint &GetDropShadowDepth() const;
    void SetDropShadowDepth(const UIPoint &depth);
    const UIString &GetFontName() const { return mFontName; }
    void SetFontName(const UIString &name) { mFontName = name; }

    // width of the glyph run `text` (escapes honoured when `escapes`); out[0] = width, out[1] = leading
    void GetTextExtent(const UIString &text, int &width, int &leading, bool lastGlyphAdvance, bool escapes) const;

    // Wraps `text` to `maxWidth` (0 = unlimited; at most `maxLines` lines, <= 0 for any number) and reports the widest line and the total height.
    // lineStarts receives one pointer per line plus the end pointer, lineWidths one width per line plus a terminating 0 (either may be null).
    // keepTrailingSpace keeps the whitespace that ends a line in its width; escapes enables the backslash escapes; forceDefaultWrap disables the
    // Japanese line break rules that are otherwise active in the "ja" locale.
    void LayoutText(const UIString &text, int maxLines, int maxWidth, int &outWidth, int &outHeight, std::vector<const char16_t *> *lineStarts,
                    std::vector<int> *lineWidths, bool keepTrailingSpace, bool escapes, bool forceDefaultWrap) const;
    void GetTextSize(const UIString &text, int maxWidth, int &outWidth, int &outHeight, bool keepTrailingSpace, bool escapes) const;

    // Draws one line; returns the x after the last glyph. `background` is the "RStyleText" rectangle style drawn behind every glyph.
    int RenderLine(LineState &state, const UIRectangleStyle *background) const;

    // Draws the lines of a laid-out text. `lineStarts` / `lineWidths` come from LayoutText.
    void RenderText(int alignment, const std::vector<const char16_t *> &lineStarts, const std::vector<int> &lineWidths, UICanvas &canvas, const UIPoint &origin,
                    const UISize &boxSize, int maxLines, bool truncate, int maxCharacters, const UIRectangleStyle *background) const;
    // lays `text` out (at most `maxLines` lines; the width limit is *wrapWidth unless a single truncated line is wanted), clips the box to the
    // canvas clip rectangle and draws it with RenderText.  Nothing happens while text drawing is disabled.
    void RenderText(int alignment, const UIString &text, UICanvas &canvas, const UIPoint &origin, const int *wrapWidth, int maxLines, bool truncate,
                    bool forceDefaultWrap) const;
    // the position (left edge x, top y) of the character at `index` of a laid out text drawn at `origin` in a box `boxWidth` wide
    UIPoint GetCharacterPosition(int alignment, const std::vector<const char16_t *> &lineStarts, const std::vector<int> &lineWidths, const UIPoint &origin,
                                 int boxWidth, int index) const;
    // the index of the character under `point` (0 for an empty text or a point above the first line)
    int GetCharacterAtPoint(int alignment, const std::vector<const char16_t *> &lineStarts, const std::vector<int> &lineWidths, const UIPoint &origin,
                            int boxWidth, int maxLines, const UIPoint &point) const;
    // The highlight of the characters [selectionStart, selectionEnd).
    void RenderSelection(int alignment, const std::vector<const char16_t *> &lineStarts, const std::vector<int> &lineWidths, UICanvas &canvas,
                         const UIPoint &origin, const UISize &boxSize, int maxLines, int selectionStart, int selectionEnd) const;

    // parse / format helpers of the alignment names; the parse accepts any non-empty case-insensitive prefix of a name
    static bool ParseHorizontalAlignment(const UIString &value, int &out);
    static void FormatHorizontalAlignment(UIString &out, int alignment);

    // "\\#..." colour escape: `cur` points at the '#'; returns the first character after the escape
    static const char16_t *ParseColorEscape(const char16_t *cur, const char16_t *end, const UIColor &defaultColor, UIColor &outColor);
    // skips / evaluates the other escapes; `cur` points at the backslash
    static const char16_t *ParseEscape(const char16_t *cur, const char16_t *end, bool &literalBackslash, int *tabX, int *anchorX);

protected:
    virtual ~UITextStyle();

private:
    UITextStyle(const UITextStyle &);
    UITextStyle &operator=(const UITextStyle &);

    // The glyphs >= 256. The original keeps them in an STLport hash_map<unsigned short, UIFontCharacter *> (identity hash, 100 initial buckets rounded
    // to the next prime); GetChildren lists them in bucket order, so the table reproduces the STLport insertion / growth rules.
    class GlyphTable
    {
    public:
        GlyphTable();
        ~GlyphTable();
        UIFontCharacter *find(unsigned short key) const;
        UIFontCharacter *replace(unsigned short key, UIFontCharacter *glyph);   // returns the previous glyph (null when the key was new)
        UIFontCharacter *erase(unsigned short key);                             // returns the removed glyph
        size_t size() const { return mCount; }
        void collect(std::vector<UIFontCharacter *> &out) const;                // iteration order of the original
    private:
        struct Node { Node *next; unsigned short key; UIFontCharacter *glyph; };
        GlyphTable(const GlyphTable &);
        GlyphTable &operator=(const GlyphTable &);
        std::vector<Node *> mBuckets;
        size_t mCount;
    };

    UIFontCharacter *mCharacters[256];
    GlyphTable mMoreCharacters;
    long mLeading;
    float mUnused;
    bool mDropShadowsEnabled;
    UIPoint *mDropShadowDepth;
    UIString mFontName;
};

#endif
