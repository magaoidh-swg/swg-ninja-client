// SwgCuiOptPanes2.cpp -- the AFK, alarm and chat colors panes.  See SwgCuiOptPanes.h.
#include "SwgCuiOptPanes.h"

#include "AlarmManager.h"
#include "AwayFromKeyBoardManager.h"
#include "Audio.h"
#include "ClientTextManager.h"
#include "CrcStrings.h"
#include "CuiColorPicker.h"
#include "CuiMessageBox.h"
#include "PaletteArgb.h"
#include "PaletteArgbList.h"
#include "TextIterator.h"
#include "CuiStringIdsAlarm.h"
#include "CuiStringVariablesManager.h"
#include "CuiUtils.h"
#include "SwgCuiOptExternals.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIComboBox.h"
#include "UIList.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITextbox.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <cstdlib>
#include <set>

namespace
{
    Unicode::String wide(const std::string &narrow) { return Unicode::narrowToWide(narrow); }

    std::string formatInt(const char *format, int value)
    {
        char buffer[256];
        std::snprintf(buffer, sizeof(buffer), format, value);
        return buffer;
    }

    Unicode::String localize(const StringId &id)
    {
        Unicode::String result;
        id.localize(result);
        return result;
    }

    void showInfoBox(const StringId &id) { CuiMessageBox::createInfoBox(localize(id)); }
}

#define OPT_CHECK(var, name) UICheckbox *var = nullptr; getCodeDataObject(TUICheckbox, var, name, false)

// =================================================================================================================================================================================
// SwgCuiOptAfk
// =================================================================================================================================================================================

SwgCuiOptAfk::SwgCuiOptAfk(UIPage &page)
    : SwgCuiOptBase("SwgCuiOptAfk", page), m_textResponse(nullptr), m_checkAutoAfk(nullptr), m_comboAfk(nullptr)
{
    getCodeDataObject(TUICheckbox, m_checkAutoAfk, "checkAutoAfk", false);
    registerMediatorObject(*m_checkAutoAfk, true);
    getCodeDataObject(TUIText, m_textResponse, "textAfkAutomaticResponse", false);
    registerMediatorObject(*m_textResponse, true);
    getCodeDataObject(TUIComboBox, m_comboAfk, "comboAfk", false);
    registerMediatorObject(*m_comboAfk, true);
    m_comboAfk->SetEnabled(true);
    m_comboAfk->Clear();
    for (int minutes = AwayFromKeyBoardManager::getAutomaticAwayFromKeyBoardMinutesMin(); minutes <= AwayFromKeyBoardManager::getAutomaticAwayFromKeyBoardMinutesMax(); ++minutes)
    {
        const std::string text = formatInt("%d", minutes);
        m_comboAfk->AddItem(wide(text), text);
    }
}

void SwgCuiOptAfk::queryWidgetValues()
{
    SwgCuiOptBase::queryWidgetValues();
    m_textResponse->SetLocalText(AwayFromKeyBoardManager::getAutomaticResponseMessage());
    m_checkAutoAfk->SetChecked(AwayFromKeyBoardManager::isAutoAwayFromKeyBoardEnabled(), true);
    const int count = m_comboAfk->GetItemCount();
    for (int i = 0; i < count; ++i)
    {
        UINarrowString name;
        if (m_comboAfk->GetIndexName(i, name) && std::atoi(name.c_str()) == AwayFromKeyBoardManager::getAutomaticAwayFromKeyBoardMinutes())
        {
            m_comboAfk->SetSelectedIndex(i, true);
            return;
        }
    }
}

void SwgCuiOptAfk::performDeactivate()
{
    SwgCuiOptBase::performDeactivate();
    AwayFromKeyBoardManager::setAutoAwayFromKeyBoardEnabled(m_checkAutoAfk->IsChecked());
    const Unicode::String defaultMessage = AwayFromKeyBoardManager::getAutomaticResponseMessageDefault();
    if (m_textResponse->GetLocalText() == defaultMessage)
        AwayFromKeyBoardManager::setAutomaticResponseMessage(Unicode::String());
    else
        AwayFromKeyBoardManager::setAutomaticResponseMessage(Unicode::getTrim(m_textResponse->GetLocalText(), Unicode::whitespace));
    const long selected = m_comboAfk->GetSelectedIndex();
    if (selected >= 0)
    {
        UINarrowString name;
        if (m_comboAfk->GetIndexName(static_cast<int>(selected), name))
            AwayFromKeyBoardManager::setAutomaticAwayFromKeyBoardMinutes(std::atoi(name.c_str()));
    }
}

void SwgCuiOptAfk::resetDefaults(bool confirmed)
{
    SwgCuiOptBase::resetDefaults(confirmed);
    if (confirmed)
    {
        AwayFromKeyBoardManager::setAutoAwayFromKeyBoardEnabled(AwayFromKeyBoardManager::isAutoAwayFromKeyBoardEnabledDefault());
        AwayFromKeyBoardManager::setAutomaticAwayFromKeyBoardMinutes(AwayFromKeyBoardManager::getAutomaticAwayFromKeyBoardMinutesDefault());
        AwayFromKeyBoardManager::setAutomaticResponseMessage(Unicode::String());
        queryWidgetValues();
    }
}

void SwgCuiOptAfk::OnCheckboxSet(UIWidget *context)
{
    if (context == m_checkAutoAfk)
        m_comboAfk->SetEnabled(true);
}

void SwgCuiOptAfk::OnCheckboxUnset(UIWidget *context)
{
    if (context == m_checkAutoAfk)
        m_comboAfk->SetEnabled(false);
}

// =================================================================================================================================================================================
// SwgCuiOptAlarm
// =================================================================================================================================================================================

SwgCuiOptAlarm::SwgCuiOptAlarm(UIPage &page)
    : SwgCuiOptBase("SwgCuiOptAlarm", page), m_textClock(nullptr), m_textHours(nullptr), m_textMinutes(nullptr), m_comboHours(nullptr), m_comboMinutes(nullptr), m_comboSound(nullptr),
      m_buttonTest(nullptr), m_checkRecurring(nullptr), m_textMessage(nullptr), m_buttonAdd(nullptr), m_buttonRemove(nullptr), m_listAlarms(nullptr), m_checkAlarmAt(nullptr),
      m_checkAlarmIn(nullptr), m_testSound()
{
    getCodeDataObject(TUIText, m_textClock, "timeEarth", false);
    getCodeDataObject(TUITextbox, m_textHours, "textHours", false);
    getCodeDataObject(TUITextbox, m_textMinutes, "textMinutes", false);
    getCodeDataObject(TUIComboBox, m_comboHours, "comboHours", false);
    getCodeDataObject(TUIComboBox, m_comboMinutes, "comboMinutes", false);
    getCodeDataObject(TUIComboBox, m_comboSound, "comboSound", false);
    getCodeDataObject(TUIButton, m_buttonTest, "buttonTest", false);
    getCodeDataObject(TUICheckbox, m_checkRecurring, "checkRecurring", false);
    getCodeDataObject(TUITextbox, m_textMessage, "textMessage", false);
    getCodeDataObject(TUIButton, m_buttonAdd, "buttonAdd", false);
    getCodeDataObject(TUIButton, m_buttonRemove, "buttonRemove", false);
    getCodeDataObject(TUIList, m_listAlarms, "listAlarms", false);
    getCodeDataObject(TUICheckbox, m_checkAlarmAt, "checkAlarmAt", false);
    getCodeDataObject(TUICheckbox, m_checkAlarmIn, "checkAlarmIn", false);

    m_textHours->SetNumericInteger(true);
    m_textHours->SetNumericInteger(true);      // the original calls it twice on the hours box (and never on the minutes box)

    registerMediatorObject(*m_checkAlarmIn, true);
    registerMediatorObject(*m_checkAlarmAt, true);
    registerMediatorObject(*m_listAlarms, true);
    registerMediatorObject(*m_buttonRemove, true);
    registerMediatorObject(*m_buttonAdd, true);
    registerMediatorObject(*m_textMessage, true);
    registerMediatorObject(*m_checkRecurring, true);
    registerMediatorObject(*m_buttonTest, true);
    registerMediatorObject(*m_comboSound, true);
    registerMediatorObject(*m_comboMinutes, true);
    registerMediatorObject(*m_comboHours, true);
    registerMediatorObject(*m_textHours, true);
    registerMediatorObject(*m_textClock, true);

    m_comboHours->Clear();
    for (int hour = 0; hour < 24; ++hour)
    {
        Unicode::String text;
        if (hour == 0)
            text = localize(CuiStringIdsAlarm::alarm_midnight());
        else if (hour == 12)
            text = localize(CuiStringIdsAlarm::alarm_noon());
        else if (hour < 12)
        {
            text = wide(formatInt("%d", hour));
            text.push_back(L' ');
            text += localize(CuiStringIdsAlarm::alarm_am());
        }
        else
        {
            text = wide(formatInt("%d", hour - 12));
            text.push_back(L' ');
            text += localize(CuiStringIdsAlarm::alarm_pm());
        }
        m_comboHours->AddItem(text, formatInt("%d", hour));
        m_comboHours->SetSelectedIndex(0, true);
    }

    m_comboMinutes->Clear();
    for (int minute = 0; minute < 60; ++minute)
    {
        const std::string name = formatInt("%02d", minute);
        m_comboMinutes->AddItem(wide(name), name);
        m_comboMinutes->SetSelectedIndex(0, true);
    }

    m_comboSound->Clear();
    const int soundCount = static_cast<int>(AlarmManager::getAlarmSounds().size());
    for (int i = 1; i <= soundCount; ++i)
    {
        Unicode::String text;
        CuiStringVariablesManager::process(CuiStringIdsAlarm::alarm_number(), Unicode::String(), Unicode::String(), Unicode::String(), i, 0.0f, text);
        m_comboSound->AddItem(text, std::string());
    }
    m_comboSound->SetSelectedIndex(0, true);

    m_checkAlarmAt->SetChecked(false, true);
    m_checkAlarmIn->SetChecked(true, true);
    m_textHours->SetLocalText(wide("2"));
    m_textMinutes->SetLocalText(wide("0"));
    m_comboHours->SetSelectedIndex(2, true);
    m_comboMinutes->SetSelectedIndex(0, true);
    m_checkRecurring->SetChecked(false, true);
}

void SwgCuiOptAlarm::performActivate() { setIsUpdating(true); }

void SwgCuiOptAlarm::performDeactivate() { setIsUpdating(false); }

void SwgCuiOptAlarm::update(float deltaTimeSecs)
{
    SwgCuiOptBase::update(deltaTimeSecs);
    Unicode::String text;
    CuiUtils::FormatDate(text, CuiUtils::GetSystemSeconds());
    m_textClock->SetLocalText(text);
}

void SwgCuiOptAlarm::queryWidgetValues()
{
    SwgCuiOptBase::queryWidgetValues();
    refreshAlarmList();
}

void SwgCuiOptAlarm::refreshAlarmList()
{
    std::vector<int> alarms;
    AlarmManager::getAlarms(alarms);
    m_listAlarms->Clear();
    if (alarms.empty())
    {
        m_listAlarms->AddRow(localize(CuiStringIdsAlarm::alarm_none()), "-1");
        m_buttonRemove->SetEnabled(false);
        return;
    }
    // the row text is "%2d " of a 1-based row counter (ebx = 1 before the loop, inc ebx per alarm) followed by the expire time string; the row NAME is the alarm id ("%d")
    int number = 1;
    for (std::vector<int>::const_iterator it = alarms.begin(); it != alarms.end(); ++it, ++number)
    {
        Unicode::String expire;
        AlarmManager::getAlarmExpireTimeString(*it, expire);
        Unicode::String text = wide(formatInt("%2d ", number));
        text += expire;
        m_listAlarms->AddRow(text, formatInt("%d", *it));
    }
    m_buttonRemove->SetEnabled(true);
}

bool SwgCuiOptAlarm::addAlarm()
{
    const int soundIndex = static_cast<int>(m_comboSound->GetSelectedIndex());
    const Unicode::String &message = m_textMessage->GetLocalText();
    const bool recurring = m_checkRecurring->IsChecked();
    int id = AlarmManager::invalidAlarmId;
    if (m_checkAlarmIn->IsChecked())
    {
        const int hours = std::atoi(Unicode::wideToNarrow(m_textHours->GetLocalText()).c_str());
        const int minutes = std::atoi(Unicode::wideToNarrow(m_textMinutes->GetLocalText()).c_str());
        id = AlarmManager::addAlarmIn(hours, minutes, message, soundIndex, recurring);
        if (id == AlarmManager::invalidAlarmId)
        {
            showInfoBox(CuiStringIdsAlarm::alarm_in_invalid());
            return false;
        }
    }
    else if (m_checkAlarmAt->IsChecked())
    {
        id = AlarmManager::addAlarmAt(static_cast<int>(m_comboHours->GetSelectedIndex()), static_cast<int>(m_comboMinutes->GetSelectedIndex()), message, soundIndex, recurring);
        if (id == AlarmManager::invalidAlarmId)
        {
            showInfoBox(CuiStringIdsAlarm::alarm_at_invalid());
            return false;
        }
    }
    else
        return false;

    refreshAlarmList();
    const int last = AlarmManager::getAlarmCount() - 1;
    if (last >= 0)
    {
        m_listAlarms->SelectRow(last);
        m_listAlarms->ScrollToRow(last);
    }
    return true;
}

void SwgCuiOptAlarm::removeSelectedAlarms()
{
    std::set<int> ids;
    const int rows = m_listAlarms->GetRowCount();
    for (int row = 0; row < rows; ++row)
    {
        if (!m_listAlarms->IsRowSelected(row))
            continue;
        UINarrowString name;
        if (m_listAlarms->GetText(row, name))
            ids.insert(std::atoi(name.c_str()));
    }
    for (std::set<int>::const_iterator it = ids.begin(); it != ids.end(); ++it)
        AlarmManager::removeAlarm(*it);
    refreshAlarmList();
}

void SwgCuiOptAlarm::OnButtonPressed(UIWidget *context)
{
    SwgCuiOptBase::OnButtonPressed(context);
    if (context == m_buttonTest)
    {
        const std::vector<std::string> &sounds = AlarmManager::getAlarmSounds();
        const long selected = m_comboSound->GetSelectedIndex();
        if (!sounds.empty() && m_comboSound->GetItemCount() > 0 && selected >= 0 && selected < static_cast<long>(sounds.size()))
        {
            Audio::stopSound(m_testSound, 0.0f);
            m_testSound = Audio::playSound(sounds[static_cast<size_t>(selected)].c_str());
        }
    }
    else if (context == m_buttonAdd)
        addAlarm();
    else if (context == m_buttonRemove)
        removeSelectedAlarms();
}

void SwgCuiOptAlarm::OnCheckboxSet(UIWidget *context)
{
    SwgCuiOptBase::OnCheckboxSet(context);
    if (context == m_checkAlarmAt)
    {
        m_checkAlarmIn->SetChecked(false, true);
        m_textHours->SetEnabled(false);
        m_textMinutes->SetEnabled(false);
        m_comboHours->SetEnabled(true);
        m_comboMinutes->SetEnabled(true);
    }
    else if (context == m_checkAlarmIn)
    {
        m_checkAlarmAt->SetChecked(false, true);
        m_comboHours->SetEnabled(false);
        m_comboMinutes->SetEnabled(false);
        m_textHours->SetEnabled(true);
        m_textMinutes->SetEnabled(true);
    }
}

bool SwgCuiOptAlarm::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (!SwgCuiOptBase::OnMessage(context, msg))
        return false;
    if (msg.Type != UIMessage::KeyDown)
        return true;
    if (msg.Keystroke == UIMessage::Enter)
    {
        if (context != m_textMessage)
            return true;
        addAlarm();
        return false;
    }
    if (msg.Keystroke == UIMessage::Delete)
    {
        if (context != m_listAlarms)
            return true;
        removeSelectedAlarms();
    }
    return false;
}

// =================================================================================================================================================================================
// SwgCuiOptChatColors
// =================================================================================================================================================================================

SwgCuiOptChatColors::SwgCuiOptChatColors(UIPage &page)
    : SwgCuiOptBase("SwgCuiOptChatColors", page), m_buttonHighlightWord(nullptr), m_buttonHighlightSentence(nullptr), m_buttonHighlightRemove(nullptr), m_listFight(nullptr),
      m_listWords(nullptr), m_listSentences(nullptr), m_textHighlight(nullptr), m_palette(nullptr), m_colorPickerPage(nullptr), m_colorPicker(nullptr)
{
    getCodeDataObject(TUIList, m_listFight, "listFight", false);
    registerMediatorObject(*m_listFight, true);
    getCodeDataObject(TUIButton, m_buttonHighlightWord, "buttonHighlightWord", false);
    registerMediatorObject(*m_buttonHighlightWord, true);
    getCodeDataObject(TUIButton, m_buttonHighlightSentence, "buttonHighlightSentence", false);
    registerMediatorObject(*m_buttonHighlightSentence, true);
    getCodeDataObject(TUIButton, m_buttonHighlightRemove, "buttonHighlightRemove", false);
    registerMediatorObject(*m_buttonHighlightRemove, true);
    m_buttonHighlightRemove->SetEnabled(false);
    getCodeDataObject(TUIList, m_listWords, "listWords", false);
    registerMediatorObject(*m_listWords, true);
    m_listWords->Clear();
    getCodeDataObject(TUIList, m_listSentences, "listSentences", false);
    registerMediatorObject(*m_listSentences, true);
    m_listSentences->Clear();
    getCodeDataObject(TUITextbox, m_textHighlight, "texthighlight", false);
    registerMediatorObject(*m_textHighlight, true);
    getCodeDataObject(TUIPage, m_colorPickerPage, "colorPicker", false);
    registerMediatorObject(*m_colorPickerPage, true);

    // the colour picker over "colorPicker" (its cells size themselves: "AutoSizePaletteCells" = "true"), the palette "palette/ui.pal" (+0xc0)
    // an empty caption (with the empty string) and 16 columns
    m_colorPickerPage->SetProperty(UILowerString("AutoSizePaletteCells"), UIUnicode::narrowToWide("true"));     // vtable +0x2c
    // (the original's list is always installed; a test process without it gets no palette instead of the null map access)
    if (PaletteArgbList::isInstalled())
        m_palette = PaletteArgbList::fetch(TemporaryCrcString("palette/ui.pal", true));
    m_colorPicker = new CuiColorPicker(*m_colorPickerPage);                                  // operator new(0xdc)
    m_colorPicker->fetch();
    m_colorPicker->setText(Unicode::String());
    {
        // the original picker takes the PaletteArgb; this picker takes its entries as colours
        std::shared_ptr<CuiColorPicker::Palette> colors(new CuiColorPicker::Palette);
        if (m_palette)
            for (int i = 0; i < m_palette->getEntryCount(); ++i)
            {
                const PackedArgb &entry = m_palette->getEntry(i);
                colors->push_back(UIColor(entry.getR(), entry.getG(), entry.getB(), entry.getA()));
            }
        else
            SwgCuiOptExternals::unimplemented("SwgCuiOptChatColors: palette/ui.pal could not be loaded (PaletteArgbList::fetch): the colour picker is empty");
        m_colorPicker->setPalette(colors);
    }
    m_colorPicker->setColumns(0x10);

    // the three lists: the game text colours, the words, the sentences, one row each with an empty name
    m_listFight->Clear();
    ClientTextManager::UnicodeStringList entries;
    ClientTextManager::getColoredGameText(entries);
    for (size_t i = 0; i < entries.size(); ++i)
        m_listFight->AddRow(UIString(entries[i].begin(), entries[i].end()), UINarrowString());
    m_listWords->Clear();
    entries.clear();
    ClientTextManager::getColoredWords(entries);
    for (size_t i = 0; i < entries.size(); ++i)
        m_listWords->AddRow(UIString(entries[i].begin(), entries[i].end()), UINarrowString());
    m_listSentences->Clear();
    entries.clear();
    ClientTextManager::getColoredSentences(entries);
    for (size_t i = 0; i < entries.size(); ++i)
        m_listSentences->AddRow(UIString(entries[i].begin(), entries[i].end()), UINarrowString());
}

SwgCuiOptChatColors::~SwgCuiOptChatColors()
{
    if (m_palette)
    {
        m_palette->release();
        m_palette = nullptr;
    }
    if (m_colorPicker)
        m_colorPicker->release();
    m_colorPicker = nullptr;
}

void SwgCuiOptChatColors::performActivate()
{
    SwgCuiOptBase::performActivate();
    if (m_colorPicker)
        m_colorPicker->activate();
    setIsUpdating(true);
    OnTextboxChanged(m_textHighlight);                                                       // UIEventCallback +0x50
}

void SwgCuiOptChatColors::performDeactivate()
{
    SwgCuiOptBase::performDeactivate();
    if (m_colorPicker)
        m_colorPicker->deactivate();
    setIsUpdating(false);
    ClientTextManager::saveUserSettings();
}

// a colour the player picked (the picker's +0xce, read and cleared) goes to the selected row; then the picker updates
void SwgCuiOptChatColors::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    if (!m_colorPicker)
        return;
    if (m_colorPicker->checkAndResetUserChanged())                                           // +0xce
        applyPickedColor();
    m_colorPicker->update(deltaTimeSecs);                                                    // vtable +0x10
}

PackedRgb SwgCuiOptChatColors::getPickedColor() const
{
    if (!m_palette || !m_colorPicker || m_palette->getEntryCount() == 0)
        return PackedRgb();
    const PackedArgb &entry = m_palette->getEntry(m_colorPicker->getCurrentIndex());
    return PackedRgb(entry.getR(), entry.getG(), entry.getB());
}

void SwgCuiOptChatColors::applyPickedColor()
{
    const PackedRgb color = getPickedColor();
    struct Target
    {
        UIList *list;
        bool (*store)(const Unicode::String &, const PackedRgb &);
    };
    const Target targets[] = {
        { m_listWords, &ClientTextManager::setColoredWord },
        { m_listSentences, &ClientTextManager::setColoredSentence },
        { m_listFight, &ClientTextManager::setColoredGameText },
    };
    for (size_t t = 0; t < sizeof(targets) / sizeof(targets[0]); ++t)
    {
        UIList &list = *targets[t].list;
        const long row = list.GetLastSelectedRow();
        if (row == -1)
            continue;
        UIString rowText;
        list.GetLocalText(static_cast<int>(row), rowText);
        const Unicode::String printable = TextIterator(Unicode::String(rowText.begin(), rowText.end())).getPrintableText();
        const Unicode::String colored = ClientTextManager::getColorCode(color) + printable;
        list.SetLocalText(static_cast<int>(row), UIString(colored.begin(), colored.end()));
        list.SelectRow(row);
        targets[t].store(printable, color);
        return;
    }
}

void SwgCuiOptChatColors::recolorRow(UIList &list, const Unicode::String &text, const PackedRgb &color)
{
    for (int row = 0; row < list.GetRowCount(); ++row)                                      // the row count of `list`
    {
        UIString rowText;
        m_listWords->GetLocalText(row, rowText);                                             // read from +0xb4, not from `list`
        const Unicode::String printable = TextIterator(Unicode::String(rowText.begin(), rowText.end())).getPrintableText();
        if (printable == text)
        {
            const Unicode::String colored = ClientTextManager::getColorCode(color) + text;
            m_listWords->SetLocalText(row, UIString(colored.begin(), colored.end()));       // written to +0xb4
            m_listWords->SelectRow(row);                                                     // selected in +0xb4
            return;
        }
    }
}

bool SwgCuiOptChatColors::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (msg.Keystroke == UIMessage::Enter && msg.Type == UIMessage::KeyDown)
        return false;
    if (context == m_textHighlight && (msg.Type == UIMessage::LeftMouseDown || msg.Type == UIMessage::MiddleMouseDown || msg.Type == UIMessage::RightMouseDown))
    {
        m_listFight->SelectRow(-1);
        m_listWords->SelectRow(-1);
        m_listSentences->SelectRow(-1);
        m_buttonHighlightRemove->SetEnabled(false);
        return true;
    }
    return SwgCuiOptBase::OnMessage(context, msg);
}

void SwgCuiOptChatColors::OnTextboxChanged(UIWidget *context)
{
    if (context == m_textHighlight)
    {
        const bool hasText = !m_textHighlight->GetLocalText().empty();
        m_buttonHighlightWord->SetEnabled(hasText);
        m_buttonHighlightSentence->SetEnabled(hasText);
    }
}

void SwgCuiOptChatColors::OnGenericSelectionChanged(UIWidget *context)
{
    if (context == m_listWords)
    {
        if (m_listWords->GetLastSelectedRow() == -1)
            return;
        m_buttonHighlightRemove->SetEnabled(true);
        m_listFight->SelectRow(-1);
    }
    else if (context == m_listSentences)
    {
        if (m_listSentences->GetLastSelectedRow() == -1)
            return;
        m_buttonHighlightRemove->SetEnabled(true);
        m_listFight->SelectRow(-1);
        m_listWords->SelectRow(-1);
        return;
    }
    else if (context == m_listFight)
    {
        if (m_listFight->GetLastSelectedRow() == -1)
            return;
        m_buttonHighlightRemove->SetEnabled(false);
        m_listWords->SelectRow(-1);
    }
    else
        return;
    m_listSentences->SelectRow(-1);
}

// a word / sentence of the text box takes the picked colour (a new one gets a row, a known one is recoloured), or the selected word / sentence loses its colour
void SwgCuiOptChatColors::OnButtonPressed(UIWidget *context)
{
    const PackedRgb color = getPickedColor();
    if (context == m_buttonHighlightWord || context == m_buttonHighlightSentence)
    {
        const bool word = context == m_buttonHighlightWord;
        const UIString &boxText = m_textHighlight->GetLocalText();                          // +0x114
        if (boxText.empty())
            return;
        const Unicode::String text(boxText.begin(), boxText.end());
        UIList &list = word ? *m_listWords : *m_listSentences;
        const bool added = word ? ClientTextManager::setColoredWord(text, color) : ClientTextManager::setColoredSentence(text, color);
        if (added)
        {
            const Unicode::String colored = ClientTextManager::getColorCode(color) + text;
            list.AddRow(UIString(colored.begin(), colored.end()), UINarrowString());
        }
        else
            recolorRow(list, text, color);                                                   // this, list, text, color
        m_textHighlight->SetLocalText(UIString());
        OnTextboxChanged(m_textHighlight);                                                   // UIEventCallback +0x50
        return;
    }
    if (context != m_buttonHighlightRemove)
        return;
    UIList *const lists[] = { m_listWords, m_listSentences };
    for (size_t i = 0; i < 2; ++i)
    {
        const long row = lists[i]->GetLastSelectedRow();
        if (row == -1)
            continue;
        UIString rowText;
        lists[i]->GetLocalText(static_cast<int>(row), rowText);
        const Unicode::String printable = TextIterator(Unicode::String(rowText.begin(), rowText.end())).getPrintableText();
        if (i == 0)
            ClientTextManager::removeColoredWord(printable);
        else
            ClientTextManager::removeColoredSentence(printable);
        lists[i]->RemoveRow(lists[i]->GetLastSelectedRow());
        return;
    }
}
