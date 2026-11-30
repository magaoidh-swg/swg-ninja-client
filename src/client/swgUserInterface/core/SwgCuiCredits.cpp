// SwgCuiCredits.cpp -- see SwgCuiCredits.h.
#include "SwgCuiCredits.h"

#include "SwgCuiCreditsData.h"
#include "SwgCuiHudFactory.h"
#include "UIComposite.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITypes.h"
#include "Fatal.h"

const char *const SwgCuiCredits::MediatorName = "Credits";
const char *const SwgCuiCredits::PagePath = "/Credits";

namespace
{
    const float kLinesPerSecond = 60.0f;     // pixels scrolled per second
    const long kUnbounded = 0x4000;

    template <typename T> T *duplicate(const T *sample) { return sample ? static_cast<T *>(sample->DuplicateObject()) : nullptr; }   // vtable +0x6c
}

SwgCuiCredits::SwgCuiCredits(UIPage &page)
: CuiMediator("SwgCuiCredits", page),
  UIEventCallback(),
  m_composite(nullptr),
  m_sampleHeader(nullptr),
  m_sampleNames(nullptr),
  m_sampleMain(nullptr),
  m_sampleCompany(nullptr),
  m_sampleTitle(nullptr),
  m_sampleText(nullptr),
  m_sampleSpacer(nullptr),
  m_scrollTime(0.0f)
{
    getCodeDataObject(TUIComposite, m_composite, "comp", false);
    getCodeDataObject(TUIText, m_sampleHeader, "sampleHeader", false);
    getCodeDataObject(TUIText, m_sampleNames, "SampleNames", false);
    getCodeDataObject(TUIText, m_sampleMain, "SampleMain", false);
    getCodeDataObject(TUIText, m_sampleCompany, "SampleCompany", false);
    getCodeDataObject(TUIText, m_sampleTitle, "SampleTitle", false);
    getCodeDataObject(TUIText, m_sampleText, "SampleText", false);
    getCodeDataObject(TUIPage, m_sampleSpacer, "sampleSpacer", false);

    UIText *const texts[] = { m_sampleCompany, m_sampleHeader, m_sampleMain, m_sampleNames, m_sampleText, m_sampleTitle };
    // the samples are held (vtable +0x10, Attach) so that the composite's Clear below does not destroy them, hidden and moved to the mediator's page
    for (UIText *text : texts)
        text->Attach(nullptr);
    m_sampleSpacer->Attach(nullptr);
    for (UIText *text : texts)
        text->SetVisible(false);                                                  // vtable +0xb4
    m_sampleSpacer->SetVisible(false);
    for (UIText *text : texts)
        text->SetPreLocalized(true);
    m_composite->Clear();                                                         // vtable +0xf0
    registerMediatorObject(getPage(), true);
    for (UIText *text : texts)
        getPage().AddChild(text);                                                 // vtable +0x40
    getPage().AddChild(m_sampleSpacer);
}

SwgCuiCredits::~SwgCuiCredits()
{
    m_sampleCompany->Detach(nullptr);                                             // vtable +0x14
    m_sampleHeader->Detach(nullptr);
    m_sampleMain->Detach(nullptr);
    m_sampleNames->Detach(nullptr);
    m_sampleText->Detach(nullptr);
    m_sampleTitle->Detach(nullptr);
    m_sampleSpacer->Detach(nullptr);
}

void SwgCuiCredits::performActivate()
{
    setPointerInputActive(true);
    setKeyboardInputActive(true);
    setInputToggleActive(false);
    SwgCuiCreditsData::load();
    build();
    setIsUpdating(true);
}

void SwgCuiCredits::performDeactivate()
{
    setPointerInputActive(false);
    setKeyboardInputActive(true);
    setInputToggleActive(true);
    m_composite->Clear();
    setIsUpdating(false);
    SwgCuiCreditsData::clear();
}

// the UIEventCallback sub-object at +0x84: a key press closes the screen and brings the HUD back
bool SwgCuiCredits::OnMessage(UIWidget *, const UIMessage &msg)
{
    if (msg.Type == UIMessage::KeyDown)
    {
        deactivate();
        SwgCuiHudFactory::setHudActive(true);
        return false;
    }
    return true;
}

void SwgCuiCredits::build()
{
    getPage().ForcePackChildren();
    m_scrollTime = -1.0f;                                                         // 0xbf800000
    m_composite->Clear();

    UIText *const texts[] = { m_sampleCompany, m_sampleHeader, m_sampleMain, m_sampleNames, m_sampleText, m_sampleTitle };
    for (UIText *text : texts)
        text->SetVisible(true);
    m_sampleSpacer->SetVisible(true);

    // a page-high spacer first, so the credits come in from the bottom
    const auto addPageSpacer = [this]() {
        UIPage *const spacer = duplicate(m_sampleSpacer);
        spacer->SetMaximumSize(UISize(kUnbounded, m_composite->GetHeight()));
        spacer->SetMinimumSize(UISize(0, spacer->GetMaximumSize().y));
        m_composite->AddChild(spacer);
    };
    addPageSpacer();

    UIText *names = nullptr;                                                      // the names text that consecutive column-4 rows extend
    const SwgCuiCreditsData::LineVector &lines = SwgCuiCreditsData::getLines();
    for (size_t i = 0; i < lines.size(); ++i)
    {
        const int column = lines[i].first;
        const Unicode::String &line = lines[i].second;
        if (column == SwgCuiCreditsData::EmptyLineColumn)
        {
            m_composite->AddChild(duplicate(m_sampleSpacer));
            names = nullptr;
            continue;
        }

        UIText *text = nullptr;
        UIText *newNames = nullptr;
        switch (column)
        {
        case 0: text = duplicate(m_sampleMain); break;
        case 1: text = duplicate(m_sampleCompany); break;
        case 2: text = duplicate(m_sampleHeader); break;
        case 3: text = duplicate(m_sampleTitle); break;
        case 4:
            if (names)
            {
                UIString joined = names->GetLocalText();
                joined.push_back(u'\n');
                joined += line;
                names->SetLocalText(joined);
                continue;
            }
            text = duplicate(m_sampleNames);
            newNames = text;
            break;
        case 5: text = duplicate(m_sampleText); break;
        default:
            Warning("SwgCuiCredits invalid type [%d]", column);
            continue;
        }
        if (!text)
            continue;
        names = newNames;
        text->SetLocalText(line);
        m_composite->AddChild(text);
        text->Link();                                                             // vtable +0x68
        // a centred single-line title: the width the text needs (with its margins), never wider than the sample, centred in the composite
        if (column != 4 && column != 5 && !(line.size() == 1 && line[0] == u' '))
        {
            const long sampleWidth = text->GetWidth();
            text->SetWidth(kUnbounded);                                           // vtable +0x7c
            const UISize &extent = text->GetTextSize();
            text->SetWidth(text->GetMargin().right + extent.x + text->GetMargin().left);
            const long fitted = text->GetWidth();
            text->SetWidth(sampleWidth <= fitted ? sampleWidth : fitted);
            text->SetLocation(UIPoint((m_composite->GetWidth() - text->GetWidth()) / 2, 0), false);
        }
    }

    addPageSpacer();
    m_composite->Pack();                                                          // vtable +0xec
    for (UIText *text : texts)
        text->SetVisible(false);
    m_sampleSpacer->SetVisible(false);
}

// whole pixels are scrolled (60 a second); at the end of the extent the scroll starts over.  Nothing moves while the user drags the composite.
void SwgCuiCredits::update(float deltaTimeSecs)
{
    if (m_composite->HasAttribute(UIWidget::BF_UserModifying))
        return;
    if (m_scrollTime < 0.0f)
    {
        m_scrollTime = 0.0f;                                                      // the first frame after a build does not scroll
        return;
    }
    m_scrollTime = deltaTimeSecs + m_scrollTime;
    const int pixels = UIFtol(static_cast<double>(kLinesPerSecond) * static_cast<double>(m_scrollTime));   // fld 60.0f; fmul; _ftol
    if (pixels == 0)
        return;
    m_scrollTime = static_cast<float>(static_cast<double>(m_scrollTime) - static_cast<double>(pixels) / static_cast<double>(kLinesPerSecond));
    UIPoint location = m_composite->GetScrollLocation();
    UISize extent(0, 0);
    m_composite->GetScrollExtent(extent);                                         // vtable +0x8c
    location.y += pixels;
    if (extent.y - m_composite->GetHeight() <= location.y)
        location.y = 0;
    m_composite->SetScrollLocation(location);                                     // vtable +0x84
}
