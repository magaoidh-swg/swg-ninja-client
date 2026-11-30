// SwgCuiOptBase.cpp -- see SwgCuiOptBase.h.
#include "SwgCuiOptBase.h"

#include "CuiMediator.h"
#include "CuiMessageBox.h"
#include "CuiStringIdsOptions.h"
#include "CuiStringVariablesManager.h"
#include "Fatal.h"
#include "StringId.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIComboBox.h"
#include "UISliderbar.h"
#include "UIUtils.h"
#include "X87Precision.h"

#include <cmath>
#include <cstdint>

namespace
{
    // __ftol: truncation to an integer; the low 32 bits of the 64 bit result of fistp (0x80000000 low part for an invalid operand)
    long ftolTrunc(double v)
    {
        if (!(v > -9.2233720368547758e18 && v < 9.2233720368547758e18))
            return 0;
        return static_cast<long>(static_cast<int32_t>(static_cast<int64_t>(v)));
    }

    // the property that names the page in the "confirm reset" question (UILowerString "PageName")
    const UILowerString &pageNameProperty()
    {
        static const UILowerString s_property("PageName");
        return s_property;
    }
}

// =================================================================================================================================================================
// ControlDataBase: the record behind one registered widget

class SwgCuiOptBase::ControlDataBase
{
public:
    ControlDataBase() : m_ignoreNotification(false) {}
    virtual ~ControlDataBase() {}
    virtual void updateControl(bool storeDefault) = 0;     // slot 0: widget := value (or, with storeDefault, revert data := value)
    virtual void updateFromControl() = 0;                  // slot 1: value := widget
    virtual void revert() = 0;                             // slot 2
    virtual void resetDefault() = 0;                       // slot 3

    bool m_ignoreNotification;                             // +4
};

// =================================================================================================================================================================
// SliderData

class SwgCuiOptBase::SliderData : public ControlDataBase, public UIEventCallback
{
public:
    // The two value records of the original (the int one at +0x0c, the float one at +0x30); only the one that was registered has `ok` set.
    struct ValueInt
    {
        bool ok;
        int start, endAllowed, end;
        StaticSetterInt setter;
        StaticGetterInt getter;
        StaticGetterInt getterDefault;
        SliderFuncInt func;
        int revertData;
        ValueInt() : ok(false), start(0), endAllowed(0), end(0), setter(nullptr), getter(nullptr), getterDefault(nullptr), func(nullptr), revertData(0) {}
    };
    struct ValueFloat
    {
        bool ok;
        float start, endAllowed, end;
        StaticSetterFloat setter;
        StaticGetterFloat getter;
        StaticGetterFloat getterDefault;
        SliderFuncFloat func;
        float revertData;
        ValueFloat() : ok(false), start(0.0f), endAllowed(0.0f), end(0.0f), setter(nullptr), getter(nullptr), getterDefault(nullptr), func(nullptr), revertData(0.0f) {}
    };

    ValueInt valueInt;                  // +0x0c
    ValueFloat valueFloat;              // +0x30
    SliderFuncRaw funcRaw;              // +0x54
    UISliderbar *slider;                // +0x58
    SwgCuiOptBase *base;                // +0x5c

    SliderData(SwgCuiOptBase &_base, UISliderbar &_slider, StaticSetterInt setter, StaticGetterInt getter, StaticGetterInt getterDefault, int start, int endAllowed, int end,
               SliderFuncInt func, SliderFuncRaw _funcRaw)
        : funcRaw(_funcRaw), slider(&_slider), base(&_base)
    {
        valueInt.ok = true;
        valueInt.start = start;
        valueInt.endAllowed = endAllowed;
        valueInt.end = end;
        valueInt.setter = setter;
        valueInt.getter = getter;
        valueInt.getterDefault = getterDefault;
        valueInt.func = func;
        valueInt.revertData = start;
        if (!getterDefault)
            Warning("SwgCuiOptBase no default [%s]", slider->GetFullPath().c_str());
        slider->Attach(nullptr);
        slider->AddCallback(this);
        slider->SetLowerLimit(start, true);
        slider->SetUpperLimit(end, true);
        slider->SetLowerLimit(start, true);
        if (endAllowed < end)
        {
            slider->SetUpperLimitAllowedEnabled(true);
            slider->SetUpperLimitAllowed(endAllowed, true);
        }
        else
            slider->SetUpperLimitAllowedEnabled(false);
    }

    SliderData(SwgCuiOptBase &_base, UISliderbar &_slider, StaticSetterFloat setter, StaticGetterFloat getter, StaticGetterFloat getterDefault, float start, float endAllowed,
               float end, SliderFuncFloat func, SliderFuncRaw _funcRaw)
        : funcRaw(_funcRaw), slider(&_slider), base(&_base)
    {
        valueFloat.ok = true;
        valueFloat.start = start;
        valueFloat.endAllowed = endAllowed;
        valueFloat.end = end;
        valueFloat.setter = setter;
        valueFloat.getter = getter;
        valueFloat.getterDefault = getterDefault;
        valueFloat.func = func;
        valueFloat.revertData = start;
        if (!getterDefault)
            Warning("SwgCuiOptBase no default [%s]", slider->GetFullPath().c_str());
        slider->Attach(nullptr);
        slider->AddCallback(this);
        slider->SetLowerLimit(0, true);
        slider->SetUpperLimit(100, true);
        slider->SetLowerLimit(0, true);
        X87::Rounder q;
        const double range = q(static_cast<double>(end) - static_cast<double>(start));      // fst: the range is also stored as a float
        const float rangeFloat = static_cast<float>(range);
        if (range > 0.0 && endAllowed < end)                                                   // test ah,0x41 (range <= 0 or NaN: no allowed part) and test ah,5 (endAllowed >= end or NaN: none)
        {
            const float allowedRange = static_cast<float>(q(static_cast<double>(endAllowed) - static_cast<double>(start)));   // fstp dword
            slider->SetUpperLimitAllowedEnabled(true);
            const double fraction = q(static_cast<double>(allowedRange) / static_cast<double>(rangeFloat));
            slider->SetUpperLimitAllowed(ftolTrunc(q(fraction * 100.0)), true);
        }
        else
            slider->SetUpperLimitAllowedEnabled(false);
    }

    virtual ~SliderData()
    {
        slider->RemoveCallback(this);
        slider->Detach(nullptr);
    }

    // value <-> raw slider position
    long convertToRaw(float v) const
    {
        X87::Rounder q;
        const double range = q(static_cast<double>(valueFloat.end) - static_cast<double>(valueFloat.start));
        if (range == 0.0)
            return 0;
        const double scale = q(100.0 / range);
        const double difference = q(static_cast<double>(v) - static_cast<double>(valueFloat.start));
        return ftolTrunc(q(difference * scale));
    }

    float convertFromRaw(long raw) const
    {
        X87::Rounder q;
        const double range = q(static_cast<double>(valueFloat.end) - static_cast<double>(valueFloat.start));
        if (range == 0.0)
            return 0.0f;
        const double part = q(range / 100.0);
        const double scaled = q(part * static_cast<double>(raw));
        return static_cast<float>(q(scaled + static_cast<double>(valueFloat.start)));
    }

    static void setTooltip(UISliderbar &slider, int value)
    {
        UIString text;
        UIUtils::FormatInteger(text, value);
        slider.SetLocalTooltip(text);
    }

    static void setTooltip(UISliderbar &slider, float value)
    {
        UIString text;
        UIUtils::FormatFloat(text, value);
        slider.SetLocalTooltip(text);
    }

    virtual void updateControl(bool storeDefault)
    {
        if (valueInt.ok)
        {
            if (valueInt.getter)
            {
                const int value = valueInt.getter();
                if (storeDefault)
                    valueInt.revertData = value;
                else
                {
                    slider->SetValue(value, false);
                    setTooltip(*slider, value);
                }
            }
        }
        else if (valueFloat.ok && valueFloat.getter)
        {
            const float value = valueFloat.getter();
            if (storeDefault)
                valueFloat.revertData = value;
            else
            {
                slider->SetValue(convertToRaw(value), false);
                setTooltip(*slider, value);
            }
        }
    }

    virtual void updateFromControl()
    {
        const long raw = slider->GetValue();
        if (valueInt.ok)
        {
            if (valueInt.setter)
            {
                const int value = static_cast<int>(raw);
                valueInt.setter(value);
                setTooltip(*slider, value);
            }
        }
        else if (valueFloat.ok && valueFloat.setter)
        {
            const float value = convertFromRaw(raw);
            valueFloat.setter(value);
            setTooltip(*slider, value);
            if (valueFloat.func)
                valueFloat.func(*base, *slider, value);
        }
        if (funcRaw)
            funcRaw(*base, *slider);
    }

    virtual void revert()
    {
        if (valueInt.ok)
        {
            if (valueInt.setter)
            {
                const int value = valueInt.revertData;
                valueInt.setter(value);
                setTooltip(*slider, value);
                const bool old = m_ignoreNotification;
                m_ignoreNotification = true;
                slider->SetValue(value, true);
                m_ignoreNotification = old;
            }
        }
        else if (valueFloat.ok && valueFloat.setter)
        {
            const float value = valueFloat.revertData;
            const long raw = convertToRaw(value);
            valueFloat.setter(value);
            setTooltip(*slider, value);
            const bool old = m_ignoreNotification;
            m_ignoreNotification = true;
            slider->SetValue(raw, true);
            m_ignoreNotification = old;
            if (valueFloat.func)
                valueFloat.func(*base, *slider, value);
        }
        if (funcRaw)
            funcRaw(*base, *slider);
    }

    virtual void resetDefault()
    {
        if (valueInt.ok)
        {
            if (valueInt.setter && valueInt.getterDefault)
                valueInt.setter(valueInt.getterDefault());
        }
        else if (valueFloat.ok && valueFloat.setter && valueFloat.getterDefault)
            valueFloat.setter(valueFloat.getterDefault());
        updateControl(false);
    }

    virtual void OnSliderbarChanged(UIWidget *context)
    {
        if (base && base->isActive() && context == slider && !m_ignoreNotification)
            updateFromControl();
    }
};

// =================================================================================================================================================================
// CheckboxData

class SwgCuiOptBase::CheckboxData : public ControlDataBase, public UIEventCallback
{
public:
    StaticSetterBool setter;            // +0x0c
    StaticGetterBool getter;            // +0x10
    StaticGetterBool getterDefault;     // +0x14
    CheckboxFunc func;                  // +0x18
    UICheckbox *checkbox;               // +0x1c
    SwgCuiOptBase *base;                // +0x20
    bool revertData;                    // +0x24

    CheckboxData(SwgCuiOptBase &_base, UICheckbox &_checkbox, StaticSetterBool _setter, StaticGetterBool _getter, StaticGetterBool _getterDefault, CheckboxFunc _func)
        : setter(_setter), getter(_getter), getterDefault(_getterDefault), func(_func), checkbox(&_checkbox), base(&_base), revertData(false)
    {
        if (!getterDefault)
            Warning("SwgCuiOptBase no default [%s]", checkbox->GetFullPath().c_str());
        checkbox->Attach(nullptr);
        checkbox->AddCallback(this);
    }

    virtual ~CheckboxData()
    {
        checkbox->RemoveCallback(this);
        checkbox->Detach(nullptr);
    }

    virtual void updateControl(bool storeDefault)
    {
        if (getter)
        {
            const bool value = getter();
            const bool old = m_ignoreNotification;
            m_ignoreNotification = true;
            checkbox->SetChecked(value, true);
            m_ignoreNotification = old;
            if (storeDefault)
                revertData = value;
        }
    }

    virtual void updateFromControl()
    {
        const bool value = checkbox->IsChecked();
        if (setter)
            setter(value);
        if (func)
            func(*base, *checkbox, value);
    }

    virtual void revert()
    {
        const bool value = revertData;
        if (setter)
            setter(value);
        const bool old = m_ignoreNotification;
        m_ignoreNotification = true;
        checkbox->SetChecked(value, true);
        m_ignoreNotification = old;
        if (func)
            func(*base, *checkbox, value);
    }

    virtual void resetDefault()
    {
        if (setter && getterDefault)
            setter(getterDefault());
        updateControl(false);
    }

    virtual void OnCheckboxSet(UIWidget *context)
    {
        if (base->isActive() && context == checkbox && !m_ignoreNotification)
            updateFromControl();
    }

    virtual void OnCheckboxUnset(UIWidget *context)
    {
        if (base && base->isActive() && context == checkbox && !m_ignoreNotification)
            updateFromControl();
    }
};

// =================================================================================================================================================================
// ComboBoxData

class SwgCuiOptBase::ComboBoxData : public ControlDataBase, public UIEventCallback
{
public:
    ComboSetterFunc setter;             // +0x0c
    ComboGetterFunc getter;             // +0x10
    ComboGetterFunc getterDefault;      // +0x14
    UIComboBox *combo;                  // +0x18
    SwgCuiOptBase *base;                // +0x1c
    int revertData;                     // +0x20

    ComboBoxData(SwgCuiOptBase &_base, UIComboBox &_combo, ComboSetterFunc _setter, ComboGetterFunc _getter, ComboGetterFunc _getterDefault)
        : setter(_setter), getter(_getter), getterDefault(_getterDefault), combo(&_combo), base(&_base), revertData(0)
    {
        if (!getterDefault)
            Warning("SwgCuiOptBase no default [%s]", combo->GetFullPath().c_str());
        combo->Attach(nullptr);
        combo->AddCallback(this);
    }

    virtual ~ComboBoxData()
    {
        combo->RemoveCallback(this);
        combo->Detach(nullptr);
    }

    virtual void updateControl(bool storeDefault)
    {
        if (getter)
        {
            const int value = getter(*base, *combo);
            combo->SetSelectedIndex(value, true);
            if (storeDefault)
                revertData = value;
        }
    }

    virtual void updateFromControl()
    {
        if (setter)
            setter(*base, *combo, static_cast<int>(combo->GetSelectedIndex()));
    }

    virtual void revert()
    {
        const int value = revertData;
        combo->SetSelectedIndex(value, true);
        if (setter)
            setter(*base, *combo, value);
    }

    virtual void resetDefault()
    {
        if (setter && getterDefault)
            setter(*base, *combo, getterDefault(*base, *combo));
        updateControl(false);
    }

    virtual void OnGenericSelectionChanged(UIWidget *context)
    {
        if (base->isActive() && context == combo && !m_ignoreNotification)
            updateFromControl();
    }
};

// =================================================================================================================================================================
// SwgCuiOptBase

SwgCuiOptBase::SwgCuiOptBase(const char *const name, UIPage &page)
    : CuiMediator(name, page), UIEventCallback(), m_buttonResetDefaults(nullptr), m_controlDataBaseMap(new std::map<UIWidget *, ControlDataBase *>), m_callback(new MessageDispatch::Callback),
      m_messageBoxConfirmResetDefaults(nullptr), m_pageName()
{
    getCodeDataObject(TUIButton, m_buttonResetDefaults, "buttonDefaults", true);
    if (m_buttonResetDefaults)
        registerMediatorObject(*m_buttonResetDefaults, true);

    UINarrowString encodedPageName;
    if (!getCodeData() || !getCodeData()->GetPropertyNarrow(pageNameProperty(), encodedPageName))
        Warning("SwgCuiOptBase no such property %s", pageNameProperty().c_str());
    else
        StringId(encodedPageName).localize(m_pageName);
}

SwgCuiOptBase::~SwgCuiOptBase()
{
    for (std::map<UIWidget *, ControlDataBase *>::iterator it = m_controlDataBaseMap->begin(); it != m_controlDataBaseMap->end(); ++it)
        delete it->second;
    delete m_controlDataBaseMap;
    delete m_callback;
    m_callback = nullptr;
    m_controlDataBaseMap = nullptr;
}

void SwgCuiOptBase::performActivate()
{
    for (std::map<UIWidget *, ControlDataBase *>::iterator it = m_controlDataBaseMap->begin(); it != m_controlDataBaseMap->end(); ++it)
        it->second->updateControl(false);
    queryWidgetValues();
}

void SwgCuiOptBase::performDeactivate() {}

void SwgCuiOptBase::revert()
{
    for (std::map<UIWidget *, ControlDataBase *>::iterator it = m_controlDataBaseMap->begin(); it != m_controlDataBaseMap->end(); ++it)
        it->second->revert();
}

void SwgCuiOptBase::storeRevertData()
{
    for (std::map<UIWidget *, ControlDataBase *>::iterator it = m_controlDataBaseMap->begin(); it != m_controlDataBaseMap->end(); ++it)
        it->second->updateControl(true);
}

void SwgCuiOptBase::resetDefaults(bool confirmed)
{
    if (!confirmed)
    {
        if (m_messageBoxConfirmResetDefaults)
        {
            m_messageBoxConfirmResetDefaults->closeMessageBox();
            m_messageBoxConfirmResetDefaults = nullptr;
        }

        Unicode::String question;
        CuiStringVariablesManager::process(CuiStringIdsOptions::confirm_reset_defaults_prose(), Unicode::String(), m_pageName, Unicode::String(), question);
        m_messageBoxConfirmResetDefaults = CuiMessageBox::createYesNoBox(question, nullptr, true);
        if (m_messageBoxConfirmResetDefaults)
            m_callback->connect(m_messageBoxConfirmResetDefaults->getTransceiverClosed(), *this, &SwgCuiOptBase::onConfirmResetDefaultsClosed);
        return;
    }

    for (std::map<UIWidget *, ControlDataBase *>::iterator it = m_controlDataBaseMap->begin(); it != m_controlDataBaseMap->end(); ++it)
        it->second->resetDefault();
}

void SwgCuiOptBase::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonResetDefaults)
        resetDefaults(false);
}

void SwgCuiOptBase::onConfirmResetDefaultsClosed(const CuiMessageBox &box)
{
    if (&box == m_messageBoxConfirmResetDefaults)
    {
        m_messageBoxConfirmResetDefaults = nullptr;
        if (box.completedAffirmative())
            resetDefaults(true);
    }
}

void SwgCuiOptBase::queryWidgetValues() {}

template <class Data> void SwgCuiOptBase::insertControl(UIWidget &widget, Data *data)
{
    const std::map<UIWidget *, ControlDataBase *>::iterator found = m_controlDataBaseMap->find(&widget);
    if (found != m_controlDataBaseMap->end())
    {
        // the original registers a second record for the same widget only after a DEBUG_FATAL that the retail build compiled out; the first record stays in the map
        // (std::map::insert) and the second one leaks; here it is released
        delete data;
        return;
    }
    (*m_controlDataBaseMap)[&widget] = data;
}

void SwgCuiOptBase::registerSlider(UISliderbar &slider, StaticSetterInt setter, StaticGetterInt getter, StaticGetterInt getterDefault, int start, int endAllowed, int end,
                                   SliderFuncInt memberFunc, SliderFuncRaw memberFuncRaw)
{
    insertControl(slider, new SliderData(*this, slider, setter, getter, getterDefault, start, endAllowed, end, memberFunc, memberFuncRaw));
}

void SwgCuiOptBase::registerSlider(UISliderbar &slider, StaticSetterFloat setter, StaticGetterFloat getter, StaticGetterFloat getterDefault, float start, float endAllowed, float end,
                                   SliderFuncFloat memberFunc, SliderFuncRaw memberFuncRaw)
{
    insertControl(slider, new SliderData(*this, slider, setter, getter, getterDefault, start, endAllowed, end, memberFunc, memberFuncRaw));
}

void SwgCuiOptBase::registerSlider(UISliderbar &slider, StaticSetterInt setter, StaticGetterInt getter, StaticGetterInt getterDefault, int start, int end, SliderFuncInt memberFunc,
                                   SliderFuncRaw memberFuncRaw)
{
    registerSlider(slider, setter, getter, getterDefault, start, end, end, memberFunc, memberFuncRaw);
}

void SwgCuiOptBase::registerSlider(UISliderbar &slider, StaticSetterFloat setter, StaticGetterFloat getter, StaticGetterFloat getterDefault, float start, float end,
                                   SliderFuncFloat memberFunc, SliderFuncRaw memberFuncRaw)
{
    registerSlider(slider, setter, getter, getterDefault, start, end, end, memberFunc, memberFuncRaw);
}

void SwgCuiOptBase::registerCheckbox(UICheckbox &checkbox, StaticSetterBool setter, StaticGetterBool getter, StaticGetterBool getterDefault, CheckboxFunc memberFunc)
{
    insertControl(checkbox, new CheckboxData(*this, checkbox, setter, getter, getterDefault, memberFunc));
}

void SwgCuiOptBase::registerComboBox(UIComboBox &combo, ComboSetterFunc setter, ComboGetterFunc getter, ComboGetterFunc getterDefault)
{
    insertControl(combo, new ComboBoxData(*this, combo, setter, getter, getterDefault));
}
