// w8_17_options_unit_test -- the options window controls (SwgCuiOptBase), the settings seam (SwgCuiOptExternals) and the AFK / alarm panes, with hand-derived expectations.
//
// The panes are built on synthetic pages (UILoader documents) whose CodeData names the widgets, exactly like the pages of the client.
// Slider arithmetic is derived by hand from the original's x87 sequences (SwgCuiOptBase.cpp):
//   raw = ftol((v - start) * (100 / (end - start)))        value = ((end - start) / 100) * raw + start       allowed limit = ftol((endAllowed - start) / (end - start) * 100)
#include "TestHarness.h"

#include "AlarmManager.h"
#include "AwayFromKeyBoardManager.h"
#include "Callback.h"
#include "ConfigClientUserInterfaceChat.h"
#include "ConfigFile.h"
#include "GroundScene.h"
#include "Game.h"
#include "LocalizationManager.h"
#include "TreeFileFactory.h"
#include "CuiMediator.h"
#include "CuiStringIdsAlarm.h"
#include "CuiStringIdsOptions.h"
#include "UIList.h"
#include "SwgCuiOptBase.h"
#include "SwgCuiOptExternals.h"
#include "SwgCuiOptPanes.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIComboBox.h"
#include "UIData.h"
#include "UIDataLoaders.h"
#include "UILoader.h"
#include "UIMenuSetup.h"
#include "UIPage.h"
#include "UISliderbar.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UIUtils.h"
#include "UnicodeUtils.h"
#include "MemoryBlockManager.h"
#include "PerThreadData.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    typedef Unicode::String US;
    US W(const char *s) { return Unicode::narrowToWide(std::string(s)); }
    std::string N(const US &s) { return Unicode::wideToNarrow(s); }

    UIPage *loadPage(const std::string &doc, const char *pageName)
    {
        UILoader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        UIBaseObject *root = tops.front();
        return root ? dynamic_cast<UIPage *>(root->GetObjectFromPath(pageName)) : nullptr;
    }


    void put32(std::vector<uint8_t> &v, uint32_t x)
    {
        for (int i = 0; i < 4; ++i)
            v.push_back(static_cast<uint8_t>(x >> (8 * i)));
    }
    struct Entry { uint32_t id; std::string text; std::string name; };
    std::vector<uint8_t> makeStf(const std::vector<Entry> &entries)
    {
        std::vector<uint8_t> v;
        put32(v, 0xabcd);
        v.push_back(1);
        put32(v, 100);
        put32(v, static_cast<uint32_t>(entries.size()));
        for (size_t i = 0; i < entries.size(); ++i)
        {
            put32(v, entries[i].id);
            put32(v, 0);
            put32(v, static_cast<uint32_t>(entries[i].text.size()));
            for (size_t k = 0; k < entries[i].text.size(); ++k)
            {
                v.push_back(static_cast<uint8_t>(entries[i].text[k]));
                v.push_back(0);
            }
        }
        for (size_t i = 0; i < entries.size(); ++i)
        {
            put32(v, entries[i].id);
            put32(v, static_cast<uint32_t>(entries[i].name.size()));
            for (size_t k = 0; k < entries[i].name.size(); ++k)
                v.push_back(static_cast<uint8_t>(entries[i].name[k]));
        }
        return v;
    }

    // the string tables the panes ask for, in memory
    void installLocalization()
    {
        MemoryFileFactory *f = new MemoryFileFactory;
        std::vector<Entry> opt;
        opt.push_back({ 1, "Never", "away_from_keyboard_never" });
        opt.push_back({ 2, "Reset the page %TT?", "confirm_reset_defaults_prose" });
        f->add("string/en/ui_opt.stf", makeStf(opt));
        std::vector<Entry> alarm;
        alarm.push_back({ 1, "Midnight", "alarm_midnight" });
        alarm.push_back({ 2, "Noon", "alarm_noon" });
        alarm.push_back({ 3, "am", "alarm_am" });
        alarm.push_back({ 4, "pm", "alarm_pm" });
        alarm.push_back({ 5, "No alarms", "alarm_none" });
        f->add("string/en/ui_alarm.stf", makeStf(alarm));
        std::vector<Entry> afk;
        afk.push_back({ 1, "I am away", "away_from_keyboard_default_message" });
        f->add("string/en/ui_afk.stf", makeStf(afk));
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back("en");
        LocalizationManager::install(f, locales, false);
    }

    // a pane that exposes the registration functions
    class TestPane : public SwgCuiOptBase
    {
    public:
        explicit TestPane(UIPage &page) : SwgCuiOptBase("TestPane", page) {}
        using SwgCuiOptBase::registerSlider;
        using SwgCuiOptBase::registerCheckbox;
        using SwgCuiOptBase::registerComboBox;
    protected:
        virtual ~TestPane() {}
    };

    // the settings the test panes edit
    float g_float = 1.0f;
    int g_int = 0;
    bool g_bool = false;
    int g_combo = 0;
    std::vector<std::string> g_calls;

    void setFloat(float v) { g_float = v; g_calls.push_back("setFloat"); }
    float getFloat() { return g_float; }
    float getFloatDefault() { return 0.25f; }
    void setInt(int v) { g_int = v; }
    int getInt() { return g_int; }
    int getIntDefault() { return 77; }
    void setBool(bool v) { g_bool = v; g_calls.push_back(v ? "set1" : "set0"); }
    bool getBool() { return g_bool; }
    bool getBoolDefault() { return true; }
    void setCombo(const SwgCuiOptBase &, const UIComboBox &, int index) { g_combo = index; g_calls.push_back("combo" + std::to_string(index)); }
    int getCombo(const SwgCuiOptBase &, const UIComboBox &) { return g_combo; }
    int getComboDefault(const SwgCuiOptBase &, const UIComboBox &) { return 2; }

    const char *const kDoc =
        "<Page Name='top' Size='800,600'><Page Name='pane' Size='400,300'>"
        "<Data Name='CodeData' PageName='ui_opt:away_from_keyboard_never' sl='sl' sl2='sl2' sl3='sl3' ck='ck' cb='cb'/>"
        "<Sliderbar Name='sl'/><Sliderbar Name='sl2'/><Sliderbar Name='sl3'/><Checkbox Name='ck'/><DataSource Name='dsCb'/><ComboBox Name='cb' DataSource='dsCb'/>"
        "</Page></Page>";

    template <class T> T *widget(CuiMediator &m, UITypeID id, const char *name)
    {
        T *w = nullptr;
        m.getCodeDataObject(id, w, name, false);
        return w;
    }

    void testFloatSlider()
    {
        std::printf("-- float slider\n");
        UIPage *page = loadPage(kDoc, "pane");
        CHECK(page != nullptr);
        if (!page)
            return;
        TestPane *pane = new TestPane(*page);
        pane->fetch();
        UISliderbar *slider = widget<UISliderbar>(*pane, TUISliderbar, "sl");
        pane->registerSlider(*slider, &setFloat, &getFloat, &getFloatDefault, 0.0f, 2.0f);
        // 0 .. 100 whatever the value range is; no allowed part when endAllowed is not given
        CHECK_EQ(slider->GetLowerLimit(), 0L);
        CHECK_EQ(slider->GetUpperLimit(), 100L);
        CHECK(!slider->GetUpperLimitAllowedEnabled());

        g_float = 1.0f;
        pane->activate();
        CHECK(pane->isActive());
        CHECK_EQ(slider->GetValue(), 50L);                                      // ftol((1 - 0) * (100 / 2))
        g_float = 0.5f;
        pane->storeRevertData();
        g_calls.clear();
        slider->SetValue(75, true);                                             // the user drags the thumb
        CHECK(std::fabs(g_float - 1.5f) < 1e-6f);                               // (2 / 100) * 75
        CHECK(!g_calls.empty());
        g_calls.clear();
        pane->revert();
        CHECK(std::fabs(g_float - 0.5f) < 1e-6f);
        CHECK_EQ(slider->GetValue(), 25L);                                      // the thumb follows
        pane->resetDefaults(true);
        CHECK(std::fabs(g_float - 0.25f) < 1e-6f);
        CHECK_EQ(slider->GetValue(), 12L);                                      // ftol(0.25 * 50) = 12 (truncation, not rounding)
        // a pane that is not active does not write
        pane->deactivate();
        g_float = 3.0f;
        slider->SetValue(10, true);
        CHECK(std::fabs(g_float - 3.0f) < 1e-6f);
        pane->release();
        page->Detach(nullptr);
    }

    void testFloatSliderAllowed()
    {
        std::printf("-- float slider with an allowed end\n");
        UIPage *page = loadPage(kDoc, "pane");
        if (!page)
            return;
        TestPane *pane = new TestPane(*page);
        pane->fetch();
        UISliderbar *slider = widget<UISliderbar>(*pane, TUISliderbar, "sl");
        // start 1, allowed end 7, end 21: range 20, allowed 6 -> ftol(6 / 20 * 100) = 30
        pane->registerSlider(*slider, &setFloat, &getFloat, &getFloatDefault, 1.0f, 7.0f, 21.0f);
        CHECK(slider->GetUpperLimitAllowedEnabled());
        CHECK_EQ(slider->GetUpperLimitAllowed(), 30L);
        g_float = 4.0f;
        pane->activate();
        CHECK_EQ(slider->GetValue(), 15L);                                      // ftol((4 - 1) * (100 / 20))
        g_float = 11.0f;                                                        // beyond the allowed end 7: the slider stops at the allowed limit (30)
        pane->deactivate();
        pane->activate();
        CHECK_EQ(slider->GetValue(), 30L);
        pane->release();

        // an allowed end that is not below the end leaves the whole track allowed
        UIPage *page2 = loadPage(kDoc, "pane");
        TestPane *pane2 = new TestPane(*page2);
        pane2->fetch();
        UISliderbar *slider2 = widget<UISliderbar>(*pane2, TUISliderbar, "sl");
        pane2->registerSlider(*slider2, &setFloat, &getFloat, &getFloatDefault, 1.0f, 21.0f, 21.0f);
        CHECK(!slider2->GetUpperLimitAllowedEnabled());
        pane2->release();
    }

    void testIntSlider()
    {
        std::printf("-- int slider\n");
        UIPage *page = loadPage(kDoc, "pane");
        TestPane *pane = new TestPane(*page);
        pane->fetch();
        UISliderbar *slider = widget<UISliderbar>(*pane, TUISliderbar, "sl2");
        pane->registerSlider(*slider, &setInt, &getInt, &getIntDefault, 1, 100);     // the screen shot quality
        CHECK_EQ(slider->GetLowerLimit(), 1L);
        CHECK_EQ(slider->GetUpperLimit(), 100L);
        g_int = 33;
        pane->activate();
        CHECK_EQ(slider->GetValue(), 33L);
        slider->SetValue(90, true);
        CHECK_EQ(g_int, 90);
        pane->resetDefaults(true);
        CHECK_EQ(g_int, 77);
        CHECK_EQ(slider->GetValue(), 77L);
        pane->release();

        // with an allowed end
        UIPage *page2 = loadPage(kDoc, "pane");
        TestPane *pane2 = new TestPane(*page2);
        pane2->fetch();
        UISliderbar *slider2 = widget<UISliderbar>(*pane2, TUISliderbar, "sl2");
        pane2->registerSlider(*slider2, &setInt, &getInt, &getIntDefault, 0, 40, 100);
        CHECK(slider2->GetUpperLimitAllowedEnabled());
        CHECK_EQ(slider2->GetUpperLimitAllowed(), 40L);
        pane2->release();
    }

    void testCheckboxAndCombo()
    {
        std::printf("-- check box and combo box\n");
        UIPage *page = loadPage(kDoc, "pane");
        TestPane *pane = new TestPane(*page);
        pane->fetch();
        UICheckbox *check = widget<UICheckbox>(*pane, TUICheckbox, "ck");
        UIComboBox *combo = widget<UIComboBox>(*pane, TUIComboBox, "cb");
        pane->registerCheckbox(*check, &setBool, &getBool, &getBoolDefault);
        for (int i = 0; i < 4; ++i)
            combo->AddItem(W(std::to_string(i).c_str()), std::to_string(i));
        pane->registerComboBox(*combo, &setCombo, &getCombo, &getComboDefault);

        g_bool = true;
        g_combo = 3;
        g_calls.clear();
        pane->activate();
        CHECK(check->IsChecked());                                              // the check box shows the value without writing it back
        CHECK_EQ(combo->GetSelectedIndex(), 3L);
        for (size_t i = 0; i < g_calls.size(); ++i)
            CHECK(g_calls[i].compare(0, 3, "set") != 0);                         // showing the check box value does not write it back
        CHECK(g_bool);

        pane->storeRevertData();
        g_calls.clear();
        check->SetChecked(false, true);
        CHECK(!g_bool);
        CHECK(g_calls.size() == 1 && g_calls[0] == "set0");
        combo->SetSelectedIndex(1, true);
        CHECK_EQ(g_combo, 1);
        pane->revert();
        CHECK(g_bool);
        CHECK(check->IsChecked());
        CHECK_EQ(g_combo, 3);
        CHECK_EQ(combo->GetSelectedIndex(), 3L);
        pane->resetDefaults(true);
        CHECK(g_bool);                                                          // the default of the box is true
        CHECK_EQ(g_combo, 2);
        CHECK_EQ(combo->GetSelectedIndex(), 2L);
        pane->release();
    }

    void testExternals()
    {
        std::printf("-- the settings seam\n");
        using namespace SwgCuiOptExternals;
        resetSlots();
        // Graphics sliders must mutate the same values that GroundScene applies to cameras,
        // even while no scene exists (the next scene will use the saved value).
        const float savedFov = GroundScene::getFieldOfViewDegrees();
        const float savedFar = GroundScene::getFarPlane();
        Game::setSpace(false);
        CHECK(slot(EO_fieldOfView).bound);
        CHECK(slot(EO_farPlane).bound);
        slot(EO_fieldOfView).setFloat(95.0f);
        slot(EO_farPlane).setFloat(1536.0f);
        CHECK(GroundScene::getFieldOfViewDegrees() == 95.0f);
        CHECK(GroundScene::getFarPlane() == 1536.0f);
        slot(EO_fieldOfView).setFloat(savedFov);
        slot(EO_farPlane).setFloat(savedFar);
        // the default getters of the original
        CHECK(getTrue() && !getFalse() && getOne() == 1.0f);
        // a stand-in remembers what it was given and says so (once per distinct text)
        // the damage number slots are bound to CuiCombatManager now; the profanity filter is still a stand-in
        Slot &damage = slot(EO_profanity);
        CHECK(!damage.bound);
        damage.setBool(false);
        CHECK(!damage.getBool());
        damage.setBool(true);
        CHECK(damage.getBool());
        // the trampolines are plain function pointers that go through the slot
        float (*get)() = &SwgCuiOptExternals::getFloat<SwgCuiOptExternals::EO_nebulaDensity>;
        slot(EO_nebulaDensity).getFloat = []() { return 42.0f; };
        CHECK(get() == 42.0f);
        resetSlots();
        CHECK(get() != 42.0f);
        // the "options changed" hook: the Game keeps the function, the options window installs queryWidgetValues of its visible pane
        static int calls = 0;
        calls = 0;
        hooks().setOptionsChangedCallback(+[]() { ++calls; });
        CHECK(getOptionsChangedCallback() != nullptr);
        invokeOptionsChangedCallback();
        CHECK_EQ(calls, 1);
        hooks().setOptionsChangedCallback(nullptr);
        invokeOptionsChangedCallback();
        CHECK_EQ(calls, 1);
        // brightness / contrast / gamma are in step: 0.5 .. 1.5 slider range
        CHECK(std::strcmp(getName(EO_brightness), "brightness") == 0);
        // the chat pane's defaults are the [ClientUserInterface] chat keys, not literals
        ConfigFile cfg;
        cfg.loadString("[ClientUserInterface]\n\tchatWindowFontSizeDefaultIndex=3\n\tchatBoxKeyClick=0\n\tchatTimestampEnabled=1\n", ".");
        ConfigClientUserInterfaceChat::install(cfg);
        resetSlots();
        CHECK_EQ(slot(EO_chatBoxFontSizeDefault).getDefaultInt(), 3);
        CHECK(!slot(EO_chatBoxKeyClick).getDefaultBool());
        CHECK(slot(EO_chatTimestamp).getDefaultBool());
        ConfigClientUserInterfaceChat::installDefaults();
        CHECK_EQ(slot(EO_chatBoxFontSizeDefault).getDefaultInt(), 0);
        CHECK(slot(EO_chatBoxKeyClick).getDefaultBool() && !slot(EO_chatTimestamp).getDefaultBool());
        resetSlots();
    }

    const char *const kAfkDoc =
        "<Page Name='top' Size='800,600'><Page Name='pane' Size='400,300'>"
        "<Data Name='CodeData' PageName='ui_opt:away_from_keyboard_never' checkAutoAfk='checkAutoAfk' textAfkAutomaticResponse='text' comboAfk='comboAfk'/>"
        "<Checkbox Name='checkAutoAfk'/><Text Name='text'/><DataSource Name='dsAfk'/><ComboBox Name='comboAfk' DataSource='dsAfk'/>"
        "</Page></Page>";

    void testAfk()
    {
        std::printf("-- SwgCuiOptAfk\n");
        AwayFromKeyBoardManager::resetForTest();
        UIPage *page = loadPage(kAfkDoc, "pane");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiOptAfk *pane = new SwgCuiOptAfk(*page);
        pane->fetch();
        UIComboBox *combo = widget<UIComboBox>(*pane, TUIComboBox, "comboAfk");
        UICheckbox *check = widget<UICheckbox>(*pane, TUICheckbox, "checkAutoAfk");
        UIText *text = widget<UIText>(*pane, TUIText, "textAfkAutomaticResponse");
        // one entry per minute of the allowed range 1 .. 30
        CHECK_EQ(combo->GetItemCount(), 30);
        UINarrowString name;
        CHECK(combo->GetIndexName(0, name) && name == "1");
        CHECK(combo->GetIndexName(29, name) && name == "30");

        AwayFromKeyBoardManager::setAutomaticAwayFromKeyBoardMinutes(7);
        AwayFromKeyBoardManager::setAutoAwayFromKeyBoardEnabled(false);
        AwayFromKeyBoardManager::setAutomaticResponseMessage(W("gone fishing"));
        pane->activate();
        CHECK_EQ(combo->GetSelectedIndex(), 6L);                                // the item named "7"
        CHECK(!check->IsChecked());
        CHECK(N(text->GetLocalText()) == "gone fishing");
        check->SetChecked(true, true);
        CHECK(combo->IsEnabled());                                              // OnCheckboxSet enables the minutes combo
        check->SetChecked(false, true);
        CHECK(!combo->IsEnabled());                                             // OnCheckboxUnset disables it
        check->SetChecked(true, true);
        combo->SetSelectedIndex(11, true);                                      // "12"
        text->SetLocalText(W("  back later \n"));
        pane->deactivate();                                                     // performDeactivate writes the values back, trimmed
        CHECK(AwayFromKeyBoardManager::isAutoAwayFromKeyBoardEnabled());
        CHECK_EQ(AwayFromKeyBoardManager::getAutomaticAwayFromKeyBoardMinutes(), 12);
        CHECK(N(AwayFromKeyBoardManager::getAutomaticResponseMessage()) == "back later");

        // the text that equals the default message is stored as "no message"
        pane->activate();
        text->SetLocalText(AwayFromKeyBoardManager::getAutomaticResponseMessageDefault());
        pane->deactivate();
        CHECK(AwayFromKeyBoardManager::getAutomaticResponseMessage() == AwayFromKeyBoardManager::getAutomaticResponseMessageDefault());   // getter shows the default again

        // reset defaults (confirmed): enabled by default, 10 minutes, no message
        AwayFromKeyBoardManager::setAutomaticAwayFromKeyBoardMinutes(3);
        AwayFromKeyBoardManager::setAutoAwayFromKeyBoardEnabled(false);
        pane->activate();
        pane->resetDefaults(true);
        CHECK(AwayFromKeyBoardManager::isAutoAwayFromKeyBoardEnabled());
        CHECK_EQ(AwayFromKeyBoardManager::getAutomaticAwayFromKeyBoardMinutes(), 10);
        CHECK_EQ(combo->GetSelectedIndex(), 9L);
        pane->deactivate();
        pane->release();
    }

    struct AlarmHost : AlarmManager::Host
    {
        uint32_t now = 3 * 86400 + 5 * 3600;
        std::vector<std::string> messages;
        uint32_t getSystemSeconds() override { return now; }
        int getTimeZoneDifferenceFromUTC() override { return 0; }
        US formatDate(uint32_t s) override { return W(("D" + std::to_string(s)).c_str()); }
        US formatTimeDuration(int s, bool, bool, bool, bool, bool) override { return W(("T" + std::to_string(s)).c_str()); }
        US localize(const StringId &id) override { return W(("loc:" + id.getText()).c_str()); }
        US process(const StringId &id, const AlarmManager::StringVariables &v) override { return W((id.getText() + "(" + std::to_string(v.digit_i) + ")").c_str()); }
        void sendSystemMessage(const US &t) override { messages.push_back(N(t)); }
        void playSound(const std::string &) override {}
        void gameOptionChanged() override {}
    };

    const char *const kAlarmDoc =
        "<Page Name='top' Size='800,600'><Page Name='pane' Size='400,300'>"
        "<Data Name='CodeData' PageName='ui_opt:away_from_keyboard_never' timeEarth='timeEarth' textHours='textHours' textMinutes='textMinutes' comboHours='comboHours'"
        " comboMinutes='comboMinutes' comboSound='comboSound' buttonTest='buttonTest' checkRecurring='checkRecurring' textMessage='textMessage' buttonAdd='buttonAdd'"
        " buttonRemove='buttonRemove' listAlarms='listAlarms' checkAlarmAt='checkAlarmAt' checkAlarmIn='checkAlarmIn'/>"
        "<Text Name='timeEarth'/><Textbox Name='textHours'/><Textbox Name='textMinutes'/><DataSource Name='dsH'/><DataSource Name='dsM'/><DataSource Name='dsS'/><DataSource Name='dsL'/><ComboBox Name='comboHours' DataSource='dsH'/><ComboBox Name='comboMinutes' DataSource='dsM'/><ComboBox Name='comboSound' DataSource='dsS'/>"
        "<Button Name='buttonTest'/><Checkbox Name='checkRecurring'/><Textbox Name='textMessage'/><Button Name='buttonAdd'/><Button Name='buttonRemove'/><ListStyle Name='lsAlarms' CellHeight='12'/><List Name='listAlarms' DataSource='dsL' Style='lsAlarms'/>"
        "<Checkbox Name='checkAlarmAt'/><Checkbox Name='checkAlarmIn'/>"
        "</Page></Page>";

    void testAlarm()
    {
        std::printf("-- SwgCuiOptAlarm\n");
        AlarmHost host;
        AlarmManager::setHost(&host);
        AlarmManager::install();
        UIPage *page = loadPage(kAlarmDoc, "pane");
        CHECK(page != nullptr);
        if (!page)
            return;
        SwgCuiOptAlarm *pane = new SwgCuiOptAlarm(*page);
        pane->fetch();
        UIComboBox *hours = widget<UIComboBox>(*pane, TUIComboBox, "comboHours");
        UIComboBox *minutes = widget<UIComboBox>(*pane, TUIComboBox, "comboMinutes");
        UIComboBox *sounds = widget<UIComboBox>(*pane, TUIComboBox, "comboSound");
        UICheckbox *at = widget<UICheckbox>(*pane, TUICheckbox, "checkAlarmAt");
        UICheckbox *in = widget<UICheckbox>(*pane, TUICheckbox, "checkAlarmIn");
        UITextbox *textHours = widget<UITextbox>(*pane, TUITextbox, "textHours");
        UITextbox *textMinutes = widget<UITextbox>(*pane, TUITextbox, "textMinutes");
        UITextbox *message = widget<UITextbox>(*pane, TUITextbox, "textMessage");
        UIList *list = widget<UIList>(*pane, TUIList, "listAlarms");

        CHECK_EQ(hours->GetItemCount(), 24);
        CHECK_EQ(minutes->GetItemCount(), 60);
        CHECK_EQ(sounds->GetItemCount(), AlarmManager::getSoundCount());
        UINarrowString name;
        CHECK(hours->GetIndexName(13, name) && name == "13");
        CHECK(minutes->GetIndexName(7, name) && name == "07");                  // "%02d"
        UIString shown;
        const US midnight = W("Midnight"), noon = W("Noon"), am = W("am"), pm = W("pm");
        CHECK(hours->GetIndexLocalText(0, shown) && shown == midnight);
        CHECK(hours->GetIndexLocalText(12, shown) && shown == noon);
        CHECK(hours->GetIndexLocalText(5, shown) && shown == W("5 ") + am);
        CHECK(hours->GetIndexLocalText(15, shown) && shown == W("3 ") + pm);       // 15:00 shows as "3 pm"
        // the start state: "in 2 hours 0 minutes", not recurring
        CHECK(in->IsChecked() && !at->IsChecked());
        CHECK(N(textHours->GetLocalText()) == "2" && N(textMinutes->GetLocalText()) == "0");
        CHECK_EQ(hours->GetSelectedIndex(), 2L);

        // add "in 1 h 30 min" with the message "tea": the list shows it and selects the new row
        pane->activate();
        CHECK_EQ(list->GetRowCount(), 0);                                       // the pane's own performActivate does not fill the list
        pane->queryWidgetValues();                                              // the "options changed" hook of the Game does
        CHECK_EQ(list->GetRowCount(), 1);                                       // the "no alarms" row
        textHours->SetLocalText(W("1"));
        textMinutes->SetLocalText(W("30"));
        message->SetLocalText(W("tea"));
        CHECK(pane->addAlarm());
        CHECK_EQ(AlarmManager::getAlarmCount(), 1);
        CHECK_EQ(list->GetRowCount(), 1);
        UINarrowString rowName;
        CHECK(list->GetText(0, rowName) && rowName == "0");
        CHECK_EQ(list->GetLastSelectedRow(), 0L);
        UIString rowText;
        CHECK(list->GetLocalText(0, rowText) && N(rowText).find("tea") != std::string::npos);
        CHECK(N(rowText).compare(0, 3, " 1 ") == 0);                            // "%2d " of the 1-based row counter, not the alarm id (0)

        // the "at" mode: 14:05
        at->SetChecked(true, true);
        CHECK(!in->IsChecked());                                                // the two boxes exclude each other
        hours->SetSelectedIndex(14, true);
        minutes->SetSelectedIndex(5, true);
        message->SetLocalText(W("meeting"));
        CHECK(pane->addAlarm());
        CHECK_EQ(AlarmManager::getAlarmCount(), 2);
        CHECK_EQ(list->GetRowCount(), 2);
        CHECK(list->GetLocalText(1, rowText) && N(rowText).compare(0, 3, " 2 ") == 0);   // the second row counts 2 whatever its alarm id

        // remove the selected row
        list->SelectRow(0);
        pane->removeSelectedAlarms();
        CHECK_EQ(AlarmManager::getAlarmCount(), 1);
        pane->deactivate();
        pane->release();
        AlarmManager::remove();
        AlarmManager::setHost(nullptr);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    MemoryBlockManager::install(false);
    Callback::install();
    installLocalization();
    UIDataLoaders::registerAll();
    UIMenuSetup::install();

    testFloatSlider();
    testFloatSliderAllowed();
    testIntSlider();
    testCheckboxAndCombo();
    testExternals();
    testAfk();
    testAlarm();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
