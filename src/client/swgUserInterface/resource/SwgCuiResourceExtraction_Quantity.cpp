// SwgCuiResourceExtraction_Quantity.cpp -- see SwgCuiResourceExtraction_Quantity.h.
#include "SwgCuiResourceExtraction_Quantity.h"

#include "CuiResourceManager.h"
#include "InstallationObject.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIClock.h"
#include "UISliderbar.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UIUtils.h"

#include <cmath>

namespace
{
    const float c_maxRange = 32.0f;          // 0x42000000
}

SwgCuiResourceExtraction_Quantity::SwgCuiResourceExtraction_Quantity(UIPage &page)
: CuiMediator("SwgCuiResourceExtraction_Quantity", page),
  UIEventCallback(),
  UINotification(),
  m_resource(),
  m_buttonOk(nullptr),
  m_buttonCancel(nullptr),
  m_textbox(nullptr),
  m_slider(nullptr),
  m_textResourceName(nullptr),
  m_textRetrieval(nullptr),
  m_textDiscard(nullptr),
  m_updatingText(false),
  m_discard(false),
  m_closeNextFrame(false),
  m_amount(0.0f),
  m_callback(new MessageDispatch::Callback)
{
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    getCodeDataObject(TUISliderbar, m_slider, "slider", false);
    getCodeDataObject(TUITextbox, m_textbox, "box.textBox", false);                   // TUITextbox is type 0x24
    getCodeDataObject(TUIText, m_textResourceName, "textResourceName", false);        // FATAL "Unable to find CodeData object" when missing
    getCodeDataObject(TUIText, m_textRetrieval, "textRetrieval", false);
    getCodeDataObject(TUIText, m_textDiscard, "textDiscard", false);
}

SwgCuiResourceExtraction_Quantity::~SwgCuiResourceExtraction_Quantity()
{
    delete m_callback;
    m_callback = nullptr;
    m_buttonOk = nullptr;
    m_buttonCancel = nullptr;
    m_textbox = nullptr;
    m_slider = nullptr;
    m_textResourceName = nullptr;
}

void SwgCuiResourceExtraction_Quantity::performActivate()
{
    m_closeNextFrame = false;
    m_buttonOk->AddCallback(this);
    m_buttonCancel->AddCallback(this);
    m_textbox->AddCallback(this);
    m_slider->AddCallback(this);

    InstallationObject *const harvester = CuiResourceManager::getHarvesterInstallation();
    if (harvester)
    {
        setAssociatedObjectId(harvester->getNetworkId());
        setMaxRangeFromObject(c_maxRange);
        m_callback->connect(*this, &SwgCuiResourceExtraction_Quantity::onEmptyCompleted, static_cast<CuiResourceManager::Messages::EmptyCompleted *>(nullptr));
    }
}

void SwgCuiResourceExtraction_Quantity::performDeactivate()
{
    m_callback->disconnect(*this, &SwgCuiResourceExtraction_Quantity::onEmptyCompleted, static_cast<CuiResourceManager::Messages::EmptyCompleted *>(nullptr));
    m_buttonOk->RemoveCallback(this);
    m_buttonCancel->RemoveCallback(this);
    m_textbox->RemoveCallback(this);
    m_slider->RemoveCallback(this);
    setIsUpdating(false);
}

void SwgCuiResourceExtraction_Quantity::OnSliderbarChanged(UIWidget *context)
{
    if (context != m_slider)
        return;

    UIString text;
    UIUtils::FormatLong(text, m_slider->GetValue());
    m_updatingText = true;
    m_textbox->SetText(text);
    m_updatingText = false;
}

void SwgCuiResourceExtraction_Quantity::OnTextboxChanged(UIWidget *context)
{
    if (context == m_textbox && !m_updatingText)
        m_slider->SetValue(m_textbox->GetNumericIntegerValue(), false);
}

void SwgCuiResourceExtraction_Quantity::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonOk)
        CuiResourceManager::emptyHopper(m_resource, m_textbox->GetNumericIntegerValue(), m_discard, false);
    else if (context == m_buttonCancel)
        deactivate();
}

void SwgCuiResourceExtraction_Quantity::setInfo(const NetworkId &resource, float amount, bool discard)
{
    m_resource = resource;
    m_discard = discard;
    m_amount = amount;

    const int whole = static_cast<int>(std::floor(static_cast<double>(amount)));       // __ftol
    m_slider->SetUpperLimit(whole, true);
    m_slider->SetValue(whole, false);
    OnSliderbarChanged(m_slider);                                                      // vtable +0x48
    m_textDiscard->SetVisible(discard);                                                // vtable +0xb4
    m_textRetrieval->SetVisible(!discard);

    m_textResourceName->SetPreLocalized(true);
    const CuiResourceManager::ResourceInfo *const info = CuiResourceManager::findResourceInfo(resource);
    if (info)
        m_textResourceName->SetLocalText(info->name);
    else
        m_textResourceName->SetLocalText(UIString());
    OnSliderbarChanged(m_slider);
}

void SwgCuiResourceExtraction_Quantity::onEmptyCompleted(const bool &)
{
    m_closeNextFrame = true;
    UIClock::gUIClock().ListenPerFrame(static_cast<UINotification *>(this));
}

void SwgCuiResourceExtraction_Quantity::Notify(UINotificationServer *, UIBaseObject *, Code)
{
    if (m_closeNextFrame)
    {
        UIClock::gUIClock().StopListening(static_cast<UINotification *>(this));
        m_closeNextFrame = false;
        deactivate();
    }
}
