// SwgCuiOptPanes.h -- the eleven panes of the options window (one tab each).  Every pane is a SwgCuiOptBase whose constructor looks up its widgets in the page's CodeData and
// registers each one with the (setter, getter, default getter) of the setting it edits (registerSlider / registerCheckbox / registerComboBox); the registration order, the ranges
// and the default getters are those of the original constructors.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_OPTIONS_SWGCUIOPTPANES_H
#define SWG_CLIENT_SWGUSERINTERFACE_OPTIONS_SWGCUIOPTPANES_H

#include "AudioTypes.h"
#include "Colors.h"
#include "SwgCuiOptBase.h"
#include "Unicode.h"

#include <string>

struct UIMessage;

class CuiColorPicker;
class PaletteArgb;
class UICheckbox;
class UIComboBox;
class UIList;
class UIPage;
class UISliderbar;
class UIText;
class UITextbox;
class UIButton;

class SwgCuiOptUi : public SwgCuiOptBase
{
public:
    explicit SwgCuiOptUi(UIPage &page);

    // the index of a palette name in CuiPreferences::getPaletteNames(true) (a Warning and 0 for an unknown name)
    static int getIndexForPalette(const std::string &name);
    static void fillPaletteCombo(UIComboBox &combo);                       // the combo shows the palette names, in order

protected:
    virtual void performActivate();
private:
    UIComboBox *m_comboPalette;                                            // +0xa4
};

class SwgCuiOptTerrain : public SwgCuiOptBase
{
public:
    explicit SwgCuiOptTerrain(UIPage &page);
};

class SwgCuiOptSound : public SwgCuiOptBase
{
public:
    explicit SwgCuiOptSound(UIPage &page);
    static int getSimulatedSoundCount();
    static int getSimulatedSoundValue(int index);
    static int getSimulatedSoundIndex();                                   // the index of the current maximum number of samples (0 when it is not in the table)
    static void setSimulatedSoundIndex(int index);
};

class SwgCuiOptMisc : public SwgCuiOptBase
{
public:
    explicit SwgCuiOptMisc(UIPage &page);
    void onWaypointMonitorChanged();                                       // the pane is shown again so that its check boxes read the new value
protected:
    virtual ~SwgCuiOptMisc();
private:
    class WaypointReceiver;
    WaypointReceiver *m_receiver;                                          // +0xa4
};

class SwgCuiOptGraphics : public SwgCuiOptBase
{
public:
    explicit SwgCuiOptGraphics(UIPage &page);
protected:
    virtual void performActivate();                                        // brightness / contrast / gamma are only editable in a full screen mode
private:
    UISliderbar *m_sliderBrightness;                                       // +0xa4
    UISliderbar *m_sliderContrast;                                         // +0xa8
    UISliderbar *m_sliderGamma;                                            // +0xac
};

class SwgCuiOptControls : public SwgCuiOptBase
{
public:
    explicit SwgCuiOptControls(UIPage &page);
};

class SwgCuiOptCombat : public SwgCuiOptBase
{
public:
    explicit SwgCuiOptCombat(UIPage &page);
};

class SwgCuiOptChat : public SwgCuiOptBase
{
public:
    explicit SwgCuiOptChat(UIPage &page);
};

class SwgCuiOptAfk : public SwgCuiOptBase
{
public:
    explicit SwgCuiOptAfk(UIPage &page);

    virtual void OnCheckboxSet(UIWidget *context);
    virtual void OnCheckboxUnset(UIWidget *context);
    virtual void resetDefaults(bool confirmed);
    virtual void queryWidgetValues();
protected:
    virtual void performDeactivate();
private:
    UIText *m_textResponse;                                                // +0xa4 "textAfkAutomaticResponse" (a UIText: the original asks for type 0x23)
    UICheckbox *m_checkAutoAfk;                                            // +0xa8 "checkAutoAfk"
    UIComboBox *m_comboAfk;                                                // +0xac "comboAfk" (the minutes)
};

class SwgCuiOptAlarm : public SwgCuiOptBase
{
public:
    explicit SwgCuiOptAlarm(UIPage &page);

    virtual void update(float deltaTimeSecs);                              // the clock text
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnCheckboxSet(UIWidget *context);
    virtual void queryWidgetValues();                                      // the list of alarms again

    void refreshAlarmList();                                               // fills the list with the ids of AlarmManager::getAlarms
    bool addAlarm();                                                       // the alarm of the "at" or the "in" fields; false: nothing was added
    void removeSelectedAlarms();

protected:
    virtual void performActivate();                                        // only the update flag: the base's controls do not exist here
    virtual void performDeactivate();
private:
    UIText *m_textClock;                                                   // +0xa4 "timeEarth"
    UITextbox *m_textHours;                                                // +0xa8 "textHours"
    UITextbox *m_textMinutes;                                              // +0xac "textMinutes"
    UIComboBox *m_comboHours;                                              // +0xb0
    UIComboBox *m_comboMinutes;                                            // +0xb4
    UIComboBox *m_comboSound;                                              // +0xb8
    UIButton *m_buttonTest;                                                // +0xbc
    UICheckbox *m_checkRecurring;                                          // +0xc0
    UITextbox *m_textMessage;                                              // +0xc4
    UIButton *m_buttonAdd;                                                 // +0xc8
    UIButton *m_buttonRemove;                                              // +0xcc
    UIList *m_listAlarms;                                                  // +0xd0
    UICheckbox *m_checkAlarmAt;                                            // +0xd4
    UICheckbox *m_checkAlarmIn;                                            // +0xd8
    SoundId m_testSound;                                                   // +0xdc the sound of the "test" button
};

// completed the colour picker and the chat colour tables of this pane: the picker (CuiColorPicker over "colorPicker", palette "palette/ui.pal", 16 columns)
// the three lists filled from ClientTextManager (game text, words, sentences), the colour change of the selected row, the add
// remove buttons (with the row recolour) and the save on deactivation.
class SwgCuiOptChatColors : public SwgCuiOptBase
{
public:
    explicit SwgCuiOptChatColors(UIPage &page);

    virtual void update(float deltaTimeSecs);
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnTextboxChanged(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);

    // the selected row of the words / sentences / game text list takes the picked colour (its colour code in front of the printable text) and the
    // ClientTextManager table keeps it
    void applyPickedColor();
    // the picked colour (the palette entry of CuiColorPicker::getCurrentIndex): r = bits 16..23, g = 8..15, b = 0..7 of the entry
    PackedRgb getPickedColor() const;

    // test support
    CuiColorPicker *getColorPicker() const { return m_colorPicker; }
    UIList *getListFight() const { return m_listFight; }
    UIList *getListWords() const { return m_listWords; }
    UIList *getListSentences() const { return m_listSentences; }
    UITextbox *getTextHighlight() const { return m_textHighlight; }
    UIButton *getButtonHighlightWord() const { return m_buttonHighlightWord; }
    UIButton *getButtonHighlightSentence() const { return m_buttonHighlightSentence; }
    UIButton *getButtonHighlightRemove() const { return m_buttonHighlightRemove; }
protected:
    virtual ~SwgCuiOptChatColors();
    virtual void performActivate();
    virtual void performDeactivate();
private:
    // the row whose printable text is `text` gets `color` and is selected.  The original counts the rows of `list` but reads, writes and selects the rows of
    // the WORDS list (+0xb4) whatever `list` is (a sentence that is highlighted again recolours a word row of the same text, if any) -- kept.
    void recolorRow(UIList &list, const Unicode::String &text, const PackedRgb &color);

    UIButton *m_buttonHighlightWord;                                       // +0xa4
    UIButton *m_buttonHighlightSentence;                                   // +0xa8
    UIButton *m_buttonHighlightRemove;                                     // +0xac
    UIList *m_listFight;                                                   // +0xb0
    UIList *m_listWords;                                                   // +0xb4
    UIList *m_listSentences;                                               // +0xb8
    UITextbox *m_textHighlight;                                            // +0xbc
    const PaletteArgb *m_palette;                                          // 0xc0 "palette/ui.pal" (PaletteArgbList::fetch)
    UIPage *m_colorPickerPage;                                             // +0xc4 "colorPicker"
    CuiColorPicker *m_colorPicker;                                         // +0xc8
};

#endif
