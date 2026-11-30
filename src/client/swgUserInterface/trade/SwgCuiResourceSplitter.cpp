// SwgCuiResourceSplitter.cpp -- see SwgCuiResourceSplitter.h.
#include "SwgCuiResourceSplitter.h"

#include "CachedNetworkId.h"
#include "CuiIconViewer.h"
#include "CuiStringIdsOverlays.h"
#include "Crc.h"
#include "Fatal.h"
#include "SwgCuiTradeHost.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UISliderbar.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UnicodeUtils.h"

#include <cstdio>

namespace
{
    // the "%d" text of the original: sprintf and the narrow-to-wide copy
    Unicode::String numberText(int value)
    {
        char text[256];
        std::snprintf(text, sizeof(text), "%d", value);
        return Unicode::narrowToWide(std::string(text));
    }
}

SwgCuiResourceSplitter::SwgCuiResourceSplitter(UIPage &page)
: CuiMediator("SwgCuiResourceSplitter", page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),
  m_splitAmountTextBox(nullptr),
  m_splitMaxText(nullptr),
  m_splitAmountSlider(nullptr),
  m_okButton(nullptr),
  m_cancelButton(nullptr),
  m_inventoryNetworkId(),
  m_containerNetworkId(),
  m_viewer(nullptr),
  m_splitterViewer(nullptr),
  m_initialize(true),
  m_textName(nullptr)
{
    setState(MS_closeable);                                                       // 0x4
    setState(MS_closeDeactivates);                                                // 0x4000

    m_callback->connect(*this, &SwgCuiResourceSplitter::onSplitContainer, static_cast<CuiInventoryManager::Messages::SplitContainer *>(nullptr));

    getCodeDataObject(TUITextbox, m_splitAmountTextBox, "textboxAmount", false);
    getCodeDataObject(TUIText, m_splitMaxText, "max", false);
    getCodeDataObject(TUISliderbar, m_splitAmountSlider, "slider", false);        // FATAL when missing
    getCodeDataObject(TUIButton, m_okButton, "buttonOk", false);
    getCodeDataObject(TUIButton, m_cancelButton, "buttonCancel", false);
    getCodeDataObject(TUIText, m_textName, "textName", false);

    m_textName->SetPreLocalized(true);

    registerMediatorObject(*m_cancelButton, true);
    registerMediatorObject(*m_okButton, true);
    registerMediatorObject(*m_splitAmountSlider, true);
    registerMediatorObject(*m_splitMaxText, true);
    registerMediatorObject(*m_splitAmountTextBox, true);

    UIWidget *viewerWidget = nullptr;
    getCodeDataObject(TUIWidget, viewerWidget, "viewer", true);
    if (viewerWidget)
    {
        m_viewer = dynamic_cast<CuiIconViewer *>(viewerWidget);                   // RTTI (CuiWidget3dObjectListViewer)
        m_splitterViewer = dynamic_cast<SwgCuiSplitterViewer *>(viewerWidget);
        if (m_viewer)
        {
            m_viewer->setCameraLodBias(2.0f);
            m_viewer->widget().SetLocalTooltip(CuiStringIdsAvatarUi::tooltip_viewer_3d_controls().localize());
            m_viewer->setAutoZoomOutOnly(false);
            if (m_splitterViewer)
                m_splitterViewer->setCameraZoomInWhileTurn(false);
            m_viewer->setAlterObjects(false);
            m_viewer->setCameraLookAtCenter(true);
            m_viewer->setDragYawOk(true);
            m_viewer->setPaused(false);
            m_viewer->widget().SetDragable(false);
            m_viewer->widget().SetContextCapable(true, false);
            m_viewer->setRotateSpeed(1.0f);
            m_viewer->setCameraForceTarget(false);
            m_viewer->setCameraTransformToObj(true);
            m_viewer->setCameraLodBias(3.0f);
            m_viewer->setCameraLodBiasOverride(true);
        }
    }
}

SwgCuiResourceSplitter::~SwgCuiResourceSplitter()
{
    delete m_callback;
    m_callback = nullptr;
    m_splitAmountTextBox = nullptr;
    m_splitMaxText = nullptr;
    m_splitAmountSlider = nullptr;
    m_okButton = nullptr;
    m_cancelButton = nullptr;
    m_viewer = nullptr;
    m_splitterViewer = nullptr;
}

void SwgCuiResourceSplitter::performActivate()
{
    if (m_initialize)
        initialize();
    setIsUpdating(true);
}

void SwgCuiResourceSplitter::performDeactivate()
{
    setIsUpdating(false);
}

void SwgCuiResourceSplitter::OnButtonPressed(UIWidget *context)
{
    if (context == m_okButton)
    {
        requestSplit();
        deactivate();
    }
    else if (context == m_cancelButton)
        deactivate();
}

void SwgCuiResourceSplitter::OnSliderbarChanged(UIWidget *context)
{
    if (context == m_splitAmountSlider)
        m_splitAmountTextBox->SetLocalText(numberText(static_cast<int>(m_splitAmountSlider->GetValue())));
}

// Enter in the amount box splits and closes
bool SwgCuiResourceSplitter::OnMessage(UIWidget *context, const UIMessage &message)
{
    if (message.Type == UIMessage::KeyDown && message.Keystroke == UIMessage::Enter && context == m_splitAmountTextBox)
    {
        requestSplit();
        deactivate();
        return false;
    }
    return true;
}

void SwgCuiResourceSplitter::onSplitContainer(const CuiInventoryManager::Messages::SplitContainer::Payload &payload)
{
    m_inventoryNetworkId = payload.first;                                         // +0xa0
    m_containerNetworkId = payload.second;                                        // +0xa8

    SwgCuiTradeHost &host = SwgCuiTradeHost::get();
    const SwgCuiTradeHost::SplitSource source = host.findSplitSource(m_containerNetworkId);   // dynamic_cast

    if (source.kind == SwgCuiTradeHost::SplitSource::K_none || source.quantity < 2)
    {
        deactivate();
        return;
    }

    m_splitAmountSlider->SetLowerLimit(1, true);
    m_splitAmountSlider->SetUpperLimit(source.quantity - 1, true);
    m_splitAmountSlider->SetValue(1, false);

    setAssociatedObjectId(m_containerNetworkId);                                  // the dialog closes when the container is lost

    if (m_splitterViewer)
        m_splitterViewer->setObject(source.object);

    Unicode::String label;
    if (source.kind == SwgCuiTradeHost::SplitSource::K_resourceContainer)
        label = host.getResourceTypeLabel(source.resourceType);
    else
        label = source.hasContained ? source.containedName : source.name;         // else the crate's own name
    m_textName->SetLocalText(label);

    if (isActive())
        initialize();
    else
        m_initialize = true;
}

void SwgCuiResourceSplitter::initialize()
{
    m_splitAmountTextBox->SetLocalText(Unicode::narrowToWide(std::string("1")));
    m_splitAmountTextBox->SelectAll();                                            // vtable +0xe4
    m_splitAmountTextBox->MoveCaratToEndOfLine();

    const SwgCuiTradeHost::SplitSource source = SwgCuiTradeHost::get().findSplitSource(m_containerNetworkId);
    if (source.kind != SwgCuiTradeHost::SplitSource::K_none)
        m_splitMaxText->SetLocalText(numberText(source.quantity - 1));
}

void SwgCuiResourceSplitter::requestSplit()
{
    static const uint32_t resourceContainerHash = Crc::normalizeAndCalculate("resourceContainerSplit");
    static const uint32_t factoryObjectHash = Crc::normalizeAndCalculate("factoryCrateSplit");

    const int requested = Unicode::toInt(m_splitAmountTextBox->GetLocalText());
    if (requested < 0)
        return;
    const int upper = static_cast<int>(m_splitAmountSlider->GetUpperLimit());     // +0x15c
    const int splitAmount = requested > upper ? upper : requested;
    if (splitAmount < 1)
        return;

    char text[1024];
    std::snprintf(text, sizeof(text), "%d %s -1 0 0 0", splitAmount, m_inventoryNetworkId.getValueString().c_str());

    SwgCuiTradeHost &host = SwgCuiTradeHost::get();
    const bool resourceContainer = host.findSplitSource(m_containerNetworkId).kind == SwgCuiTradeHost::SplitSource::K_resourceContainer;
    host.enqueueSplitCommand(resourceContainer ? resourceContainerHash : factoryObjectHash, m_containerNetworkId, Unicode::narrowToWide(std::string(text)));
}
