// SwgCuiNewMacro.cpp -- see SwgCuiNewMacro.h.
#include "SwgCuiNewMacro.h"

#include "CuiDialogsUtil.h"
#include "CuiMediator.h"
#include "CuiMessageBox.h"
#include "ClientMacroManager.h"
#include "Fatal.h"
#include "StringId.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIImage.h"
#include "UIImageFragment.h"
#include "UIImageStyle.h"
#include "UIManager.h"
#include "UINamespace.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIVolumePage.h"
#include "UnicodeUtils.h"

#include <cctype>
#include <set>

namespace
{
    // the "ui" table StringIds the editor shows (macro_badcommand1 0x...: macro_badcommand2, macro_nospaces, macro_selecticon)
    Unicode::String uiText(const char *text) { return StringId("ui", text).localize(); }

    typedef SwgCuiNewMacro::IconKey IconKey;

    struct IconKeyLess
    {
        bool operator()(const IconKey &a, const IconKey &b) const { return SwgCuiNewMacro::iconKeyLess(a, b); }
    };

    // UIImageStyle::GetSourceCanvas / GetSourceRect (not part of the UIImageStyle header): the style's own fragment when it is ready to render, else the
    // fragment of the first animation frame; nothing -> canvas 0 and the empty rectangle (the statics)
    const UIImageFragment *sourceFragment(const UIImageStyle &style)
    {
        const UIImageFragment *const own = style.GetFragmentSelf();
        if (own && own->GetCanvas() && own->IsReadyToRender())
            return own;
        UIBaseObject::UIObjectList frames;
        style.GetChildren(frames);
        if (!frames.empty())
            return dynamic_cast<const UIImageFragment *>(frames.front());
        return nullptr;
    }

    IconKey keyOf(const UIImageStyle &style)
    {
        IconKey key = { 0, 0, 0, 0, 0 };
        const UIImageFragment *const fragment = sourceFragment(style);
        if (!fragment)
            return key;
        key.canvas = static_cast<unsigned>(reinterpret_cast<uintptr_t>(fragment->GetCanvas()));
        const UIRect rect = fragment->GetSourceRect();
        key.left = rect.left;
        key.top = rect.top;
        key.right = rect.right;
        key.bottom = rect.bottom;
        return key;
    }

    std::vector<std::string> &iconSources()
    {
        static std::vector<std::string> s_sources;
        return s_sources;
    }

    void showInfoBox(const Unicode::String &text) { CuiMessageBox::createInfoBox(text, nullptr, true); }

    // the CRT tolower as the original calls it: the whole value (a wide character is passed unmasked, a narrow one sign extended), C locale: only 'A'..'Z'
    // change; the caller keeps the low byte
    char crtToLowerByte(int c) { return static_cast<char>((c > 0x40 && c < 0x5b) ? c + 0x20 : c); }
}

const char *const SwgCuiNewMacro::PagePath = "/skill.newmacro";
const char *const SwgCuiNewMacro::IconStyleProperty = "ImageStyleName";    // the UILowerString (string)

// the 5 words (canvas, left, top, right, bottom) are compared canvas first (unsigned), then left, right, top, bottom
bool SwgCuiNewMacro::iconKeyLess(const IconKey &a, const IconKey &b)
{
    if (a.canvas != b.canvas)
        return a.canvas < b.canvas;
    if (a.left != b.left)
        return a.left < b.left;
    if (a.right != b.right)
        return a.right < b.right;
    if (a.top != b.top)
        return a.top < b.top;
    return a.bottom < b.bottom;
}

const std::vector<std::string> &SwgCuiNewMacro::getIconSourcePaths() { return iconSources(); }

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiNewMacro::SwgCuiNewMacro(UIPage &page)
: CuiMediator("SwgCuiNewMacro", page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),                              // never connected by this class
  m_buttonOk(nullptr),
  m_buttonCancel(nullptr),
  m_textName(nullptr),
  m_textText(nullptr),
  m_volumeIcon(nullptr),
  m_sampleIcon(nullptr),
  m_macroName()
{
    // "/styles.icon." + { command, social, state, mood, posture, music, ui, faction }; the constructor rebuilds the vector each time
    const char *const prefix = "/styles.icon.";
    const char *const kinds[] = { "command", "social", "state", "mood", "posture", "music", "ui", "faction" };
    iconSources().clear();                                                // 0xfb60a? (erase of the whole range)
    for (size_t i = 0; i < sizeof(kinds) / sizeof(kinds[0]); ++i)
        iconSources().push_back(std::string(prefix) + kinds[i]);

    setState(MS_closeable);                                               // states |= 4
    setState(MS_closeDeactivates);                                        // states |= 0x4000
    removeState(MS_iconifiable);                                          // states &= ~1

    getCodeDataObject(TUIButton, m_buttonOk, "buttonok", false);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttoncancel", false);
    getCodeDataObject(TUIText, m_textName, "textname", false);
    getCodeDataObject(TUIText, m_textText, "texttext", false);
    getCodeDataObject(TUIVolumePage, m_volumeIcon, "volumeicon", false);
    getCodeDataObject(TUIImage, m_sampleIcon, "sampleicon", false);

    registerMediatorObject(*m_buttonOk, true);
    registerMediatorObject(*m_buttonCancel, true);

    fillIconVolume();

    m_volumeIcon->Link();                                                 // vtable +0x68
    m_volumeIcon->Pack();                                                 // vtable +0xec
    CuiDialogsUtil::clearText(*m_textName);
    CuiDialogsUtil::clearText(*m_textText);
    m_volumeIcon->SetSelectionIndex(-1);
}

void SwgCuiNewMacro::fillIconVolume()
{
    m_volumeIcon->Clear();                                                // vtable +0xf0 (UIVolumePage::Clear)
    UIPage *const root = UIManager::gUIManager().GetRootPage();
    if (!root)
        return;

    std::set<IconKey, IconKeyLess> seen;
    const std::vector<std::string> &sources = iconSources();
    for (std::vector<std::string>::const_iterator s = sources.begin(); s != sources.end(); ++s)
    {
        UIBaseObject *const directory = root->GetObjectFromPath(s->c_str());
        if (!directory)
            continue;
        UINamespace *const names = dynamic_cast<UINamespace *>(directory);
        const unsigned long count = directory->GetChildCount();                       // vtable +0x54
        for (unsigned long i = 0; i < count; ++i)
        {
            UIBaseObject *const child = names ? names->GetChildByPositionLinear(static_cast<int>(i)) : nullptr;   // vtable +0x74 (UINamespace)
            UIImageStyle *const style = dynamic_cast<UIImageStyle *>(child);
            if (!style)
                continue;
            if (!seen.insert(keyOf(*style)).second)                                    // the same canvas rectangle was added already
                continue;
            UIImage *const icon = static_cast<UIImage *>(m_sampleIcon->DuplicateObject());   // vtable +0x6c
            icon->SetVisible(true);                                                   // vtable +0xb4
            icon->SetStyle(style);
            // the debug flag (never set in the original) would name the cell: tooltip := directory + "." + style name (SetTooltip)
            icon->SetProperty(UILowerString(IconStyleProperty), Unicode::narrowToWide(style->GetName()));   // vtable +0x2c
            m_volumeIcon->AddChild(icon);                                             // vtable +0x40
        }
    }
}

SwgCuiNewMacro::~SwgCuiNewMacro()
{
    delete m_callback;
    m_callback = nullptr;
    m_buttonOk = nullptr;
    m_buttonCancel = nullptr;
    m_textName = nullptr;
    m_textText = nullptr;
    m_volumeIcon = nullptr;
    m_sampleIcon = nullptr;
}

SwgCuiNewMacro *SwgCuiNewMacro::createInto(UIPage &workspacePage)
{
    UIBaseObject *const found = workspacePage.GetObjectFromPath(PagePath);
    UIPage *const page = dynamic_cast<UIPage *>(found);
    if (!page)
    {
        Fatal("SwgCuiNewMacro: the page %s does not exist below the workspace page", PagePath);
        return nullptr;
    }
    return new SwgCuiNewMacro(*page);
}

void SwgCuiNewMacro::performActivate() {}
void SwgCuiNewMacro::performDeactivate() {}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiNewMacro::setMacro(const Unicode::String &macro)
{
    if (macro.empty())
    {
        m_macroName.clear();
        CuiDialogsUtil::clearText(*m_textName);
        CuiDialogsUtil::clearText(*m_textText);
        return;
    }

    Unicode::String tokens[4];
    size_t pos = 0;
    for (int i = 0; i < 4; ++i)
    {
        // the separators are L" \n\r\t": the original passes the same variable as the start and the end position, so a token that ends the string leaves npos
        // in it (no text follows); a failed search leaves it unchanged
        size_t end = pos;
        const bool found = Unicode::getFirstToken(macro, pos, end, tokens[i], Unicode::whitespace);
        pos = end;
        if (!found || pos == Unicode::String::npos)
            break;
        ++pos;
    }
    Unicode::String rest;
    if (pos != Unicode::String::npos)
        rest = macro.substr(pos);
    m_macroName = Unicode::wideToNarrow(tokens[0]);                       // low byte of every character
    m_textName->SetLocalText(tokens[1]);
    m_textText->SetLocalText(rest);

    const long cells = m_volumeIcon->GetWidgetCount();
    for (long i = 0; i < cells; ++i)
    {
        UIWidget *const cell = m_volumeIcon->FindCell(static_cast<int>(i));
        if (!cell)
            continue;
        UIString styleName;
        cell->GetProperty(UILowerString(IconStyleProperty), styleName);            // vtable +0x34
        if (styleName == tokens[2])                                                 // wide string equality
        {
            m_volumeIcon->SetSelectionIndex(static_cast<int>(i));
            break;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiNewMacro::OnButtonPressed(UIWidget *context)
{
    if (context != m_buttonOk)
    {
        if (context == m_buttonCancel)
            deactivate();
        return;
    }

    Unicode::String name = m_textName->GetLocalText();                    // +0x114/+0x118 of the UIText
    const Unicode::String text = m_textText->GetLocalText();
    const Unicode::NarrowString textUtf8 = Unicode::wideToUTF8(text);

    // a macro text must not contain a disallowed command (case insensitive substring)
    const std::vector<std::string> &disallowed = ClientMacroManager::getDisallowedCommands();
    for (std::vector<std::string>::const_iterator c = disallowed.begin(); c != disallowed.end(); ++c)
    {
        std::string lowerText;
        for (Unicode::String::const_iterator t = text.begin(); t != text.end(); ++t)
            lowerText.push_back(crtToLowerByte(static_cast<int>(*t)));                            // movzx of the wide character
        std::string lowerCommand;
        for (std::string::const_iterator d = c->begin(); d != c->end(); ++d)
            lowerCommand.push_back(crtToLowerByte(static_cast<int>(static_cast<signed char>(*d))));   // movsx
        if (lowerText.find(lowerCommand) != std::string::npos)
        {
            Unicode::String message = uiText("macro_badcommand1");
            message += Unicode::narrowToWide(*c);
            message += uiText("macro_badcommand2");
            showInfoBox(message);
            return;
        }
    }

    if (name.find(u' ') != Unicode::String::npos)
    {
        showInfoBox(uiText("macro_nospaces"));
        for (;;)
        {
            const size_t space = name.find(u' ');
            if (space == Unicode::String::npos)
                break;
            name.erase(space, 1);
        }
        m_textName->SetLocalText(name);
        return;
    }

    UIImage *const selected = m_volumeIcon->GetLastSelectedChild() ? dynamic_cast<UIImage *>(m_volumeIcon->GetLastSelectedChild()) : nullptr;   // volume +0x158
    if (!selected)
    {
        showInfoBox(uiText("macro_selecticon"));
        return;
    }
    const UIImageStyle *const style = selected->GetImageStyle();           // UIImage +0x104
    if (style)
    {
        const std::string &icon = style->GetName();                        // UIBaseObject +8
        if (m_macroName.empty())
            ClientMacroManager::createNewMacroData(Unicode::wideToUTF8(name), textUtf8, icon, true);
        else
            ClientMacroManager::modifyMacroData(m_macroName, Unicode::wideToUTF8(name), textUtf8, icon, true, true);
        ClientMacroManager::save();
    }
    deactivate();
}
