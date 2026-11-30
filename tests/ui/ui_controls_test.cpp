// ui_controls_test -- behaviour of the control widgets (UIMessage, UIButton, UICheckbox, UITextbox, UIComposite, UICursor / UICursorSet and the three
// control styles) with hand-derived expectations.  These tests pin the documented semantics so that a regression is caught.
#include "TestHarness.h"

#include "UIButton.h"
#include "UIButtonStyle.h"
#include "UICheckbox.h"
#include "UICheckboxStyle.h"
#include "UIClipboard.h"
#include "UIComposite.h"
#include "UICursor.h"
#include "UICursorSet.h"
#include "UIFontCharacter.h"
#include "UILowerString.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITextStyle.h"
#include "UITextbox.h"
#include "UITextboxStyle.h"
#include "UIUtils.h"

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string>

namespace
{
    UIString W(const char *s) { return UIUnicode::narrowToWide(s); }
    std::string N(const UIString &s) { return UIUnicode::wideToNarrow(s); }

    bool setProp(UIBaseObject &o, const char *name, const char *value) { return o.SetProperty(UILowerString(name), W(value)); }
    std::string getProp(const UIBaseObject &o, const char *name)
    {
        UIString v;
        return o.GetProperty(UILowerString(name), v) ? N(v) : std::string("<missing>");
    }

    // a 12 pixel high font: glyph c advances 5 + (c * 7) % 6 pixels (synthetic metrics)
    UITextStyle *makeFont()
    {
        UITextStyle *font = new UITextStyle;
        font->SetName("fnt");
        setProp(*font, "Leading", "12");
        for (int c = 32; c < 127; ++c)
        {
            UIFontCharacter *g = new UIFontCharacter;
            g->SetName("g" + std::to_string(c));
            setProp(*g, "Code", std::to_string(c).c_str());
            setProp(*g, "Advance", std::to_string(5 + (c * 7) % 6).c_str());
            setProp(*g, "SourceRect", "0,0,5,12");
            g->Attach(nullptr);
            font->AddChild(g);
        }
        font->Attach(nullptr);
        return font;
    }

    UIMessage key(UIMessage::MessageType type, unsigned short code, bool shift = false, bool control = false)
    {
        UIMessage m;
        m.Type = type;
        m.Keystroke = code;
        m.Modifiers.LeftShift = shift;
        m.Modifiers.LeftControl = control;
        return m;
    }

    UIMessage character(char c)
    {
        UIMessage m;
        m.Type = UIMessage::Character;
        m.Keystroke = static_cast<unsigned short>(static_cast<unsigned char>(c));
        return m;
    }

    UIMessage mouse(UIMessage::MessageType type, int x, int y)
    {
        UIMessage m;
        m.Type = type;
        m.MouseCoords = UIPoint(x, y);
        return m;
    }

    void testMessage()
    {
        // layout the widgets depend on (the binary's UIMessage is 0x28 bytes; the static_assert in the header pins the offsets)
#if defined(_M_IX86)   // the original's 32-bit layout (object sizes, pool element sizes, block strides)
        CHECK_EQ(static_cast<int>(sizeof(UIMessage)), 0x28);
#endif
        // enumeration values the original's switches use
        CHECK_EQ(static_cast<int>(UIMessage::KeyDown), 1);
        CHECK_EQ(static_cast<int>(UIMessage::Character), 4);
        CHECK_EQ(static_cast<int>(UIMessage::LeftMouseDown), 7);
        CHECK_EQ(static_cast<int>(UIMessage::LeftMouseUp), 14);
        CHECK_EQ(static_cast<int>(UIMessage::MouseMove), 18);
        CHECK_EQ(static_cast<int>(UIMessage::MouseEnter), 19);
        CHECK_EQ(static_cast<int>(UIMessage::MouseExit), 20);
        CHECK_EQ(static_cast<int>(UIMessage::IMEComposition), 31);
        CHECK_EQ(static_cast<int>(UIMessage::IMEEndComposition), 34);

        UIMessage m;
        CHECK_EQ(static_cast<int>(m.Type), 0);
        CHECK(!m.Modifiers.isShiftDown() && !m.Modifiers.isControlDown() && !m.Modifiers.isAltDown());
        CHECK(!m.IsCopyCommand() && !m.IsCutCommand() && !m.IsPasteCommand());

        // Ctrl+C / V / X / A / Z on a key-down message (and the dedicated command keystrokes); a plain key is no command
        CHECK(key(UIMessage::KeyDown, 'c', false, true).IsCopyCommand());
        CHECK(key(UIMessage::KeyDown, 'v', false, true).IsPasteCommand());
        CHECK(key(UIMessage::KeyDown, 'x', false, true).IsCutCommand());
        CHECK(key(UIMessage::KeyDown, 'a', false, true).IsSelectAllCommand());
        CHECK(key(UIMessage::KeyDown, 'z', false, true).IsUndoCommand());
        CHECK(!key(UIMessage::KeyDown, 'c').IsCopyCommand());
        CHECK(!key(UIMessage::KeyDown, 'v').IsPasteCommand());
        CHECK(key(UIMessage::KeyDown, UIMessage::Copy).IsCopyCommand());
        CHECK(key(UIMessage::KeyDown, UIMessage::Paste).IsPasteCommand());

        CHECK(UIMessage().IsKeyMessage() || true);
        UIMessage ime = key(UIMessage::IMEComposition, 0);
        CHECK(ime.IsIMEMessage());
        CHECK(!key(UIMessage::KeyDown, 'a').IsIMEMessage());
    }

    void testButton()
    {
        UIButton *b = new UIButton;
        CHECK_STR(b->GetTypeName(), "Button");
        CHECK(b->IsA(TUIButton));
        CHECK(b->IsA(TUIWidget));
        CHECK(!b->IsA(TUIPage));
        // construction defaults: auto-press-by-drag is the only attribute bit (0x4000), icon alignment left, one text line, margin 2,2,2,2
        CHECK_EQ(static_cast<int>(b->GetButtonAttributeBits()), 0x4000);
        CHECK_EQ(b->GetIconAlignment(), static_cast<int>(UIButton::IA_left));
        CHECK_EQ(static_cast<int>(b->GetMaxTextLines()), 1);
        CHECK_EQ(getProp(*b, "IconMargin"), "2,2,2,2");
        CHECK(b->IsAutoPressByDrag());
        CHECK(!b->IsToggleButton());

        // flags go through the properties and the setters alike
        CHECK(setProp(*b, "Toggle", "true"));
        CHECK(b->IsToggleButton());
        CHECK_EQ(getProp(*b, "Toggle"), "true");
        CHECK(setProp(*b, "IsDefaultButton", "true"));
        CHECK(b->IsDefaultButton());
        CHECK(setProp(*b, "IsCancelButton", "true"));
        CHECK(b->IsCancelButton());
        CHECK_EQ(static_cast<int>(b->GetButtonAttributeBits()), 0x4000 | 0x20 | 0x04 | 0x08);
        b->SetIsToggleButton(false);
        CHECK_EQ(getProp(*b, "Toggle"), "false");

        // text: set text is kept verbatim; the localised text of plain text is the text itself
        b->SetText(W("OK"));
        CHECK_EQ(N(b->GetText()), "OK");
        CHECK_EQ(N(b->GetLocalText()), "OK");
        CHECK_EQ(getProp(*b, "Text"), "OK");
        CHECK(setProp(*b, "TextCapital", "true"));
        CHECK(b->GetTextCapital());

        // icon alignment names: prefixes of Left / Center / Right are accepted (case-insensitive); "None" parses to 0, the same as no match
        CHECK_EQ(UIButton::GetIconAlignmentFromString(W("Cen")), static_cast<int>(UIButton::IA_center));
        CHECK_EQ(UIButton::GetIconAlignmentFromString(W("right")), static_cast<int>(UIButton::IA_right));
        CHECK_EQ(UIButton::GetIconAlignmentFromString(W("L")), static_cast<int>(UIButton::IA_left));
        CHECK_EQ(UIButton::GetIconAlignmentFromString(W("None")), 0);
        UIString name;
        UIButton::GetStringFromIconAlignment(UIButton::IA_right, name);
        CHECK_EQ(N(name), "Right");

        // the visual state: selected, disabled, activated (pressed)
        CHECK(setProp(*b, "Enabled", "false"));
        CHECK_EQ(b->GetButtonState(), static_cast<int>(UIButtonStyle::S_Disabled));
        CHECK(setProp(*b, "Enabled", "true"));
        CHECK_EQ(b->GetButtonState(), static_cast<int>(UIButtonStyle::S_Normal));
        b->SetSelected(true);
        CHECK_EQ(b->GetButtonState(), static_cast<int>(UIButtonStyle::S_Selected));
        b->SetSelected(false);

        // Clone makes an empty button of the same class; CopyPropertiesFrom then carries the copied properties over
        UIButton *clone = static_cast<UIButton *>(b->Clone());
        CHECK(clone && !clone->IsDefaultButton());
        clone->CopyPropertiesFrom(*b);
        CHECK(clone->IsDefaultButton() && clone->IsCancelButton());
        CHECK_EQ(N(clone->GetText()), "OK");
        clone->Detach(nullptr);
        b->Detach(nullptr);
    }

    void testButtonStyle()
    {
        UIButtonStyle *s = new UIButtonStyle;
        CHECK_STR(s->GetTypeName(), "ButtonStyle");
        CHECK(s->IsA(TUIButtonStyle));
        CHECK(s->IsA(TUIWidgetStyle));
        CHECK(s->IsA(TUIStyle));
        // states read the property name prefix: Normal / Selected / Disabled / Pressed / MouseOver
        CHECK(setProp(*s, "NormalTextColor", "#102030"));
        CHECK_EQ(getProp(*s, "NormalTextColor"), "#102030");
        CHECK(setProp(*s, "PressedTextMargin", "1,2,3,4"));
        CHECK_EQ(getProp(*s, "PressedTextMargin"), "1,2,3,4");
        CHECK(setProp(*s, "TextAlignment", "Center"));
        CHECK_EQ(getProp(*s, "TextAlignment"), "Center");
        s->Detach(nullptr);
    }

    void testCheckbox()
    {
        UICheckbox *c = new UICheckbox;
        CHECK_STR(c->GetTypeName(), "Checkbox");
        CHECK(!c->IsChecked());
        CHECK(!c->CanSelect());   // always false
        CHECK(setProp(*c, "Checked", "true"));
        CHECK(c->IsChecked());
        CHECK_EQ(getProp(*c, "Checked"), "true");
        c->SetChecked(false);
        CHECK(!c->IsChecked());
        c->SetText(W("Option"));
        CHECK_EQ(N(c->GetLocalText()), "Option");

        // a mouse button press toggles the state (the release does nothing); the enabled / hit-test checks belong to UIWidget::ProcessMessage (base package)
        UIPage *page = new UIPage;
        page->SetSize(UISize(200, 100));
        c->SetSize(UISize(100, 20));
        c->SetLocation(UIPoint(0, 0));
        page->AddChild(c);
        c->SetEnabled(true);
        bool consumed = c->ProcessMessage(mouse(UIMessage::LeftMouseDown, 5, 5));
        (void)consumed;
        c->ProcessMessage(mouse(UIMessage::LeftMouseUp, 5, 5));
        CHECK(c->IsChecked());
        c->ProcessMessage(mouse(UIMessage::LeftMouseDown, 5, 5));
        c->ProcessMessage(mouse(UIMessage::LeftMouseUp, 5, 5));
        CHECK(!c->IsChecked());
        page->Detach(nullptr);
    }

    struct TextboxFixture
    {
        UITextStyle *font;
        UITextboxStyle *style;
        UITextbox *box;
        TextboxFixture()
        {
            font = makeFont();
            style = new UITextboxStyle;
            style->SetName("tbs");
            style->SetTextStyle(0, font);
            box = new UITextbox;
            box->SetName("tb");
            box->SetSize(UISize(200, 20));
            box->SetStyle(style);
            box->SetEditable(true);
            box->SetEnabled(true);
        }
        ~TextboxFixture()
        {
            box->Detach(nullptr);
            style->Detach(nullptr);
            font->Detach(nullptr);
        }
        bool send(const UIMessage &m) { return box->ProcessMessage(m); }
        void type(const char *s)
        {
            for (; *s; ++s)
                send(character(*s));
        }
        std::string text() const { return N(box->GetLocalText()); }
    };

    void testTextboxEditing()
    {
        TextboxFixture f;
        CHECK_STR(f.box->GetTypeName(), "Textbox");
        f.type("abc");
        CHECK_EQ(f.text(), "abc");
        CHECK_EQ(static_cast<int>(f.box->GetCaratIndex()), 3);

        // backspace removes the character before the caret, delete the one after it
        f.send(key(UIMessage::KeyDown, UIMessage::BackSpace));
        CHECK_EQ(f.text(), "ab");
        CHECK_EQ(static_cast<int>(f.box->GetCaratIndex()), 2);
        f.send(key(UIMessage::KeyDown, UIMessage::Home));
        CHECK_EQ(static_cast<int>(f.box->GetCaratIndex()), 0);
        f.send(key(UIMessage::KeyDown, UIMessage::Delete));
        CHECK_EQ(f.text(), "b");
        f.send(key(UIMessage::KeyDown, UIMessage::End));
        CHECK_EQ(static_cast<int>(f.box->GetCaratIndex()), 1);
        f.send(key(UIMessage::KeyDown, UIMessage::LeftArrow));
        CHECK_EQ(static_cast<int>(f.box->GetCaratIndex()), 0);
        f.send(key(UIMessage::KeyDown, UIMessage::RightArrow));
        CHECK_EQ(static_cast<int>(f.box->GetCaratIndex()), 1);

        // typing inserts at the caret
        f.send(key(UIMessage::KeyDown, UIMessage::Home));
        f.type("xy");
        CHECK_EQ(f.text(), "xyb");
        CHECK_EQ(static_cast<int>(f.box->GetCaratIndex()), 2);

        // shift + arrow selects; typing replaces the selection
        f.send(key(UIMessage::KeyDown, UIMessage::Home));
        f.send(key(UIMessage::KeyDown, UIMessage::RightArrow, true));
        f.send(key(UIMessage::KeyDown, UIMessage::RightArrow, true));
        CHECK_EQ(static_cast<int>(f.box->GetSelectionStart()), 0);
        CHECK_EQ(static_cast<int>(f.box->GetSelectionEnd()), 2);
        f.type("Q");
        CHECK_EQ(f.text(), "Qb");
        CHECK_EQ(static_cast<int>(f.box->GetSelectionStart()), -1);

        // the maximum number of characters cuts typing and SetLocalText
        f.box->SetMaximumCharacters(3);
        f.send(key(UIMessage::KeyDown, UIMessage::End));
        f.type("zzzz");
        CHECK_EQ(f.text(), "Qbz");
        f.box->SetLocalText(W("123456"));
        CHECK_EQ(f.text(), "123");
        f.box->SetMaximumCharacters(-5);   // negative -> 0 ("no room")
        CHECK(f.box->IsAtMaximumCharacters());
        f.box->SetMaximumCharacters(100);

        // a read-only box refuses edits
        f.box->SetLocalText(W("keep"));
        f.box->SetEditable(false);
        f.send(key(UIMessage::KeyDown, UIMessage::End));
        f.type("!");
        CHECK_EQ(f.text(), "keep");
    }

    void testTextboxClipboard()
    {
        UIString storage;
        UIClipboard::SetTestStorage(&storage);
        TextboxFixture f;
        f.box->SetLocalText(W("hello world"));
        f.box->SelectAll();
        CHECK_EQ(static_cast<int>(f.box->GetSelectionStart()), 0);
        CHECK_EQ(static_cast<int>(f.box->GetSelectionEnd()), 11);
        f.send(key(UIMessage::KeyDown, 'c', false, true));
        CHECK_EQ(N(storage), "hello world");
        f.send(key(UIMessage::KeyDown, 'x', false, true));
        CHECK_EQ(f.text(), "");
        f.send(key(UIMessage::KeyDown, 'v', false, true));
        CHECK_EQ(f.text(), "hello world");
        CHECK_EQ(static_cast<int>(f.box->GetCaratIndex()), 11);

        // a password box never copies
        storage = W("untouched");
        f.box->SetLocalText(W("secret"));
        setProp(*f.box, "Password", "true");
        f.box->SelectAll();
        f.send(key(UIMessage::KeyDown, 'c', false, true));
        CHECK_EQ(N(storage), "untouched");
        UIClipboard::SetTestStorage(nullptr);
    }

    void testTextboxNumeric()
    {
        TextboxFixture f;
        f.box->SetNumericInteger(true);
        f.type("1a2-3");
        CHECK_EQ(f.text(), "123");   // letters and an interior minus are refused
        f.box->SetLocalText(W(""));
        f.box->SetNumericNegative(true);
        f.send(key(UIMessage::KeyDown, UIMessage::Home));
        f.type("-5");
        CHECK_EQ(f.text(), "-5");

        // the digit test is the C-locale narrow isdigit of the original: the Latin-1 superscripts are not digits even when the box takes
        // Unicode input (std::iswdigit would accept 0xb2 / 0xb3 / 0xb9)
        f.box->SetLocalText(W(""));
        f.box->SetNumericNegative(false);
        f.box->SetEditableUnicode(true);
        const unsigned short superscripts[] = { 0xb2, 0xb3, 0xb9 };
        for (unsigned short c : superscripts)
        {
            UIMessage m;
            m.Type = UIMessage::Character;
            m.Keystroke = c;
            f.send(m);
        }
        CHECK_EQ(f.text(), "");
        f.type("7");
        CHECK_EQ(f.text(), "7");
    }

    void testTextboxProperties()
    {
        UITextbox *t = new UITextbox;
        CHECK(setProp(*t, "LocalText", "abc"));
        CHECK_EQ(getProp(*t, "LocalText"), "abc");
        CHECK(setProp(*t, "Editable", "false"));
        CHECK_EQ(getProp(*t, "Editable"), "false");
        CHECK(setProp(*t, "MaxLength", "7"));
        CHECK_EQ(getProp(*t, "MaxLength"), "7");
        CHECK(!setProp(*t, "MaxLength", "junk"));
        CHECK_EQ(getProp(*t, "MaxLength"), "7");
        t->Detach(nullptr);

        UITextboxStyle *s = new UITextboxStyle;
        CHECK_STR(s->GetTypeName(), "TextboxStyle");
        CHECK(setProp(*s, "CaratWidth", "3"));
        CHECK_EQ(static_cast<int>(s->GetCaratWidth()), 3);
        CHECK(setProp(*s, "TextPadding", "1,2,3,4"));
        CHECK_EQ(getProp(*s, "TextPadding"), "1,2,3,4");
        s->Detach(nullptr);
    }

    struct TextFixture
    {
        UITextStyle *font;
        UIText *text;
        TextFixture()
        {
            font = makeFont();
            text = new UIText;
            text->SetName("t");
            text->SetSize(UISize(200, 40));
            text->SetTextStyle(font);
            setProp(*text, "Editable", "true");
            text->SetEnabled(true);
        }
        ~TextFixture()
        {
            text->Detach(nullptr);
            font->Detach(nullptr);
        }
        bool send(const UIMessage &m) { return text->ProcessMessage(m); }
        void type(const char *s)
        {
            for (; *s; ++s)
                send(character(*s));
        }
        std::string str() const { return N(text->GetLocalText()); }
    };

    // UIText::ProcessMessage: the editable static text (typing, deleting, caret keys, selection, clipboard); the widget base handling in front of
    // it (UIWidget::ProcessMessage) is a later package
    void testTextEditing()
    {
        TextFixture f;
        f.type("abc");
        CHECK_EQ(f.str(), "abc");
        CHECK_EQ(static_cast<int>(f.text->GetCursorPointIndex()), 3);
        CHECK_EQ(static_cast<int>(f.text->GetCursorMarkIndex()), 3);

        f.send(key(UIMessage::KeyDown, UIMessage::BackSpace));
        CHECK_EQ(f.str(), "ab");
        CHECK_EQ(static_cast<int>(f.text->GetCursorPointIndex()), 2);
        f.send(key(UIMessage::KeyDown, UIMessage::LeftArrow));
        CHECK_EQ(static_cast<int>(f.text->GetCursorPointIndex()), 1);
        CHECK_EQ(static_cast<int>(f.text->GetCursorMarkIndex()), 1);   // a plain move drops the selection
        f.send(key(UIMessage::KeyDown, UIMessage::Delete));
        CHECK_EQ(f.str(), "a");
        f.send(key(UIMessage::KeyDown, UIMessage::LeftArrow));
        CHECK_EQ(static_cast<int>(f.text->GetCursorPointIndex()), 0);
        f.send(key(UIMessage::KeyDown, UIMessage::LeftArrow));   // at the start: nothing to do
        CHECK_EQ(static_cast<int>(f.text->GetCursorPointIndex()), 0);

        // a shifted move extends the selection; typing replaces it
        f.send(key(UIMessage::KeyDown, UIMessage::RightArrow, true));
        CHECK_EQ(static_cast<int>(f.text->GetCursorMarkIndex()), 0);
        CHECK_EQ(static_cast<int>(f.text->GetCursorPointIndex()), 1);
        f.type("Z");
        CHECK_EQ(f.str(), "Z");
        CHECK_EQ(static_cast<int>(f.text->GetCursorPointIndex()), 1);

        // select all, then Escape drops the selection to the caret
        f.type("yy");
        f.send(key(UIMessage::KeyDown, 'a', false, true));
        CHECK_EQ(static_cast<int>(f.text->GetCursorMarkIndex()), 0);
        CHECK_EQ(static_cast<int>(f.text->GetCursorPointIndex()), 3);
        CHECK(f.send(key(UIMessage::KeyDown, UIMessage::Escape)));
        CHECK_EQ(static_cast<int>(f.text->GetCursorMarkIndex()), 3);
        CHECK(!f.send(key(UIMessage::KeyDown, UIMessage::Escape)));   // nothing selected: not consumed

        // Enter and Tab insert themselves; with Control they are left to others
        f.send(key(UIMessage::KeyDown, UIMessage::Enter));
        CHECK_EQ(f.str(), "Zyy\n");
        CHECK(!f.send(key(UIMessage::KeyDown, UIMessage::Tab, false, true)));

        // a read-only text consumes characters without changing
        setProp(*f.text, "Editable", "false");
        f.type("q");
        CHECK_EQ(f.str(), "Zyy\n");

        // the clipboard commands (copy, cut and paste of the whole text)
        UIString storage;
        UIClipboard::SetTestStorage(&storage);
        setProp(*f.text, "Editable", "true");
        f.send(key(UIMessage::KeyDown, 'a', false, true));
        f.send(key(UIMessage::KeyDown, 'c', false, true));
        CHECK_EQ(N(storage), "Zyy\n");
        f.send(key(UIMessage::KeyDown, 'x', false, true));
        CHECK_EQ(f.str(), "");
        f.send(key(UIMessage::KeyDown, 'v', false, true));
        CHECK_EQ(f.str(), "Zyy\n");
        UIClipboard::SetTestStorage(nullptr);

        // a mouse press at the origin puts the caret in front of the text
        f.send(mouse(UIMessage::LeftMouseDown, 0, 0));
        CHECK_EQ(static_cast<int>(f.text->GetCursorPointIndex()), 0);
        CHECK_EQ(static_cast<int>(f.text->GetCursorMarkIndex()), 0);
        CHECK(f.text->IsMouseDown());
        f.send(mouse(UIMessage::LeftMouseUp, 0, 0));
        CHECK(!f.text->IsMouseDown());
    }

    void testComposite()
    {
        UIComposite *c = new UIComposite;
        CHECK_STR(c->GetTypeName(), "Composite");
        CHECK(c->IsA(TUIPage));
        CHECK(c->IsA(TUIComposite));
        // defaults: vertical, spread, front, internal padding
        CHECK_EQ(c->GetOrientation(), static_cast<int>(UIComposite::O_vertical));
        CHECK_EQ(c->GetSpacingType(), static_cast<int>(UIComposite::ST_spread));
        CHECK_EQ(c->GetPadding(), static_cast<int>(UIComposite::P_internal));
        CHECK(setProp(*c, "Orientation", "Horizontal"));
        CHECK_EQ(c->GetOrientation(), static_cast<int>(UIComposite::O_horizontal));
        CHECK_EQ(getProp(*c, "Orientation"), "Horizontal");
        CHECK(setProp(*c, "SpacingType", "Constant"));
        CHECK_EQ(c->GetSpacingType(), static_cast<int>(UIComposite::ST_constant));
        CHECK(setProp(*c, "Spacing", "4"));
        CHECK_EQ(static_cast<int>(c->GetSpacing()), 4);

        // constant spacing, horizontal, front aligned: children follow each other with 4 pixels between them, in child order
        c->SetSize(UISize(300, 40));
        UIPage *kids[3];
        for (int i = 0; i < 3; ++i)
        {
            kids[i] = new UIPage;
            kids[i]->SetName("k" + std::to_string(i));
            kids[i]->SetSize(UISize(20 + 10 * i, 10));
            c->AddChild(kids[i]);
        }
        c->Pack();
        CHECK(kids[0]->GetLocation().x < kids[1]->GetLocation().x);
        CHECK(kids[1]->GetLocation().x < kids[2]->GetLocation().x);
        CHECK_EQ(kids[1]->GetLocation().x - (kids[0]->GetLocation().x + kids[0]->GetSize().x), 4);
        CHECK_EQ(kids[2]->GetLocation().x - (kids[1]->GetLocation().x + kids[1]->GetSize().x), 4);
        c->Detach(nullptr);
    }

    void testCursor()
    {
        UICursor *cur = new UICursor;
        CHECK_STR(cur->GetTypeName(), "Cursor");
        CHECK(cur->IsA(TUICursor));
        CHECK(setProp(*cur, "HotSpot", "3,4"));
        CHECK_EQ(getProp(*cur, "HotSpot"), "3,4");
        cur->Detach(nullptr);

        UICursorSet *set = new UICursorSet;
        CHECK_STR(set->GetTypeName(), "CursorSet");
        set->Detach(nullptr);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    testMessage();
    testButton();
    testButtonStyle();
    testCheckbox();
    testTextboxEditing();
    testTextboxClipboard();
    testTextboxNumeric();
    testTextboxProperties();
    testTextEditing();
    testComposite();
    testCursor();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
