// SwgCuiOptBase.h -- the base class of the options panes: it binds sliders, check boxes and combo boxes of a page to the getter / setter functions of the preference it edits,
// remembers the values for "cancel" (revert), resets them to their defaults after a confirmation, and keeps the widgets and the values in step.
//
//
// Original layout (sizeof 0xa4+): CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 UIButton *buttonResetDefaults | +0x8c map<UIWidget *, ControlDataBase *> * | +0x90 MessageDispatch::Callback *
//   | +0x94 CuiMessageBox *messageBoxConfirmResetDefaults | +0x98 Unicode::String pageName.
// Differences: the control records are C++ objects owned through unique pointers (the original allocates them with operator new and deletes them in the destructor);
// the registration of a widget that is already registered is a Fatal in the original (DEBUG_FATAL compiled out in the retail build) and leaves the first record here.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_OPTIONS_SWGCUIOPTBASE_H
#define SWG_CLIENT_SWGUSERINTERFACE_OPTIONS_SWGCUIOPTBASE_H

#include "CuiMediator.h"
#include "UIEventCallback.h"
#include "Unicode.h"

#include <map>

class CuiMessageBox;
class UIButton;
class UICheckbox;
class UIComboBox;
class UISliderbar;

namespace MessageDispatch
{
    class Callback;
}

class SwgCuiOptBase : public CuiMediator, public UIEventCallback
{
public:
    SwgCuiOptBase(const char *const name, UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);

    virtual void revert();                                                 // slot 12: every control puts back the value it had when the pane was opened
    virtual void storeRevertData();                                        // slot 13: every control remembers its current value
    virtual void resetDefaults(bool confirmed);                            // slot 14: false asks the question, true resets every control
    void onConfirmResetDefaultsClosed(const CuiMessageBox &box);
    virtual void queryWidgetValues();                                      // slot 15 (empty): the derived panes read their own widgets here

    typedef void (*CheckboxFunc)(const SwgCuiOptBase &base, const UICheckbox &box, bool value);
    typedef void (*SliderFuncRaw)(const SwgCuiOptBase &base, const UISliderbar &slider);
    typedef void (*SliderFuncFloat)(const SwgCuiOptBase &base, const UISliderbar &slider, float value);
    typedef void (*SliderFuncInt)(const SwgCuiOptBase &base, const UISliderbar &slider, int value);
    typedef void (*ComboSetterFunc)(const SwgCuiOptBase &base, const UIComboBox &combo, int index);
    typedef int (*ComboGetterFunc)(const SwgCuiOptBase &base, const UIComboBox &combo);

    typedef void (*StaticSetterInt)(int);
    typedef void (*StaticSetterFloat)(float);
    typedef void (*StaticSetterBool)(bool);
    typedef int (*StaticGetterInt)();
    typedef float (*StaticGetterFloat)();
    typedef bool (*StaticGetterBool)();

protected:
    virtual ~SwgCuiOptBase();
    virtual void performActivate();                                        // slot 9: every control shows its current value, then queryWidgetValues
    virtual void performDeactivate();

    // registerSlider: the widget goes 0 .. 100, the value start .. end; `endAllowed` < `end` limits the thumb ("allowed" part of the track)
    void registerSlider(UISliderbar &slider, StaticSetterInt setter, StaticGetterInt getter, StaticGetterInt getterDefault, int start, int endAllowed, int end,
                        SliderFuncInt memberFunc = nullptr, SliderFuncRaw memberFuncRaw = nullptr);
    void registerSlider(UISliderbar &slider, StaticSetterFloat setter, StaticGetterFloat getter, StaticGetterFloat getterDefault, float start, float endAllowed, float end,
                        SliderFuncFloat memberFunc = nullptr, SliderFuncRaw memberFuncRaw = nullptr);
    void registerSlider(UISliderbar &slider, StaticSetterInt setter, StaticGetterInt getter, StaticGetterInt getterDefault, int start, int end,
                        SliderFuncInt memberFunc = nullptr, SliderFuncRaw memberFuncRaw = nullptr);
    void registerSlider(UISliderbar &slider, StaticSetterFloat setter, StaticGetterFloat getter, StaticGetterFloat getterDefault, float start, float end,
                        SliderFuncFloat memberFunc = nullptr, SliderFuncRaw memberFuncRaw = nullptr);
    void registerCheckbox(UICheckbox &checkbox, StaticSetterBool setter, StaticGetterBool getter, StaticGetterBool getterDefault, CheckboxFunc memberFunc = nullptr);
    void registerComboBox(UIComboBox &combo, ComboSetterFunc setter, ComboGetterFunc getter, ComboGetterFunc getterDefault);

    class ControlDataBase;
    class SliderData;
    class CheckboxData;
    class ComboBoxData;

    UIButton *m_buttonResetDefaults;                                       // +0x88 "buttonDefaults" (optional)
    std::map<UIWidget *, ControlDataBase *> *m_controlDataBaseMap;         // +0x8c
    MessageDispatch::Callback *m_callback;                                 // +0x90
    CuiMessageBox *m_messageBoxConfirmResetDefaults;                       // +0x94
    Unicode::String m_pageName;                                            // +0x98 the localized "PageName" property of the CodeData

private:
    SwgCuiOptBase();
    SwgCuiOptBase(const SwgCuiOptBase &);
    SwgCuiOptBase &operator=(const SwgCuiOptBase &);

    template <class Data> void insertControl(UIWidget &widget, Data *data);
};

#endif
