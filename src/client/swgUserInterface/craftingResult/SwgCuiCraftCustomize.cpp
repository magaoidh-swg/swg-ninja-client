// SwgCuiCraftCustomize.cpp -- see SwgCuiCraftCustomize.h.
#include "SwgCuiCraftCustomize.h"

#include "ClientObject.h"
#include "CraftResultMessages.h"
#include "CuiManager.h"
#include "CuiStringIdsCraft.h"
#include "CuiStringIdsOverlays.h"
#include "Fatal.h"
#include "SwgCuiInventoryInfo.h"
#include "TangibleObject.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIComboBox.h"
#include "UIComposite.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIPage.h"
#include "UISliderbar.h"
#include "UITextbox.h"
#include "UIUtils.h"
#include "UIWidget.h"
#include "UnicodeUtils.h"

#include <cstdio>

const char *const SwgCuiCraftCustomize::MediatorName = "WS_CraftCustomize";
const char *const SwgCuiCraftCustomize::PagePath = "/Craft.Customize";

namespace
{
    const int cs_manufactureLimit = 1000;                                            // the largest number of items of a manufacture schematic (0x3e8)
}

SwgCuiCraftCustomize::SwgCuiCraftCustomize(UIPage &page)
: CuiMediator("SwgCuiCraftCustomize", page),
  UIEventCallback(),
  m_buttonNext(nullptr),
  m_buttonPractice(nullptr),
  m_buttonCancel(nullptr),
  m_buttonReset(nullptr),
  m_transition(false),
  m_callback(new MessageDispatch::Callback),
  m_textboxName(nullptr),
  m_textboxLimit(nullptr),
  m_wasPrototype(false),
  m_comboAppearance(nullptr),
  m_sliderLimit(nullptr),
  m_compositeColor(nullptr),
  m_pageCustom(nullptr),
  m_viewer(nullptr),
  m_checkPractice(nullptr),
  m_objects(new std::vector<Watcher<TangibleObject> >),
  m_ignoreTextboxLimit(false),
  m_practice(false),
  m_info(nullptr),
  m_sessionEnded(false)
{
    for (int i = 0; i < NumColorPickers; ++i)
        m_colorPicker[i] = nullptr;

    getCodeDataObject(TUIButton, m_buttonNext, "buttonNext", false);
    getCodeDataObject(TUIButton, m_buttonPractice, "buttonPractice", false);
    getCodeDataObject(TUITextbox, m_textboxName, "textboxName", false);
    getCodeDataObject(TUITextbox, m_textboxLimit, "textboxLimit", false);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    getCodeDataObject(TUIButton, m_buttonReset, "buttonReset", false);
    getCodeDataObject(TUIComboBox, m_comboAppearance, "comboAppearance", false);
    getCodeDataObject(TUISliderbar, m_sliderLimit, "sliderLimit", false);
    getCodeDataObject(TUIComposite, m_compositeColor, "compositeColor", false);
    getCodeDataObject(TUICheckbox, m_checkPractice, "checkPractice", false);
    getCodeDataObject(TUIPage, m_pageCustom, "pageCustom", false);

    for (int i = 0; i < NumColorPickers; ++i)
    {
        char name[128];
        std::snprintf(name, sizeof(name), "colorPicker%d", i);
        UIPage *pickerPage = nullptr;
        getCodeDataObject(TUIPage, pickerPage, name, false);
        m_colorPicker[i] = CraftResultHost::host().createColorPicker(*pickerPage);
        if (m_colorPicker[i])
            m_colorPicker[i]->fetch();
    }

    UIWidget *viewerWidget = nullptr;
    getCodeDataObject(TUIWidget, viewerWidget, "viewer", false);
    m_viewer = dynamic_cast<CraftResultHost::ObjectListViewer *>(viewerWidget);      // __RTDynamicCast to CuiWidget3dObjectListViewer
    if (m_viewer)
    {
        m_viewer->widget().SetLocalTooltip(CuiStringIdsAvatarUi::tooltip_viewer_3d_controls().localize());
        m_viewer->setAutoZoomOutOnly(false);
        m_viewer->setCameraZoomInWhileTurn(false);
        m_viewer->setCameraForceTarget(false);
        m_viewer->setCameraLodBias(3.0f);
        m_viewer->setCameraLodBiasOverride(true);
    }

    UIPage *infoPage = nullptr;
    getCodeDataObject(TUIPage, infoPage, "info", false);
    m_info = new SwgCuiInventoryInfo(*infoPage, false);
    m_info->fetch();

    registerMediatorObject(*m_buttonNext, true);
    registerMediatorObject(*m_buttonPractice, true);
    registerMediatorObject(*m_comboAppearance, true);
    registerMediatorObject(*m_sliderLimit, true);
    registerMediatorObject(*m_textboxLimit, true);

    m_textboxLimit->SetNumericInteger(true);
    m_textboxLimit->SetNumericNegative(true);

    setState(MS_closeable);                                                          // states |= 4
}

SwgCuiCraftCustomize::~SwgCuiCraftCustomize()
{
    m_textboxName = nullptr;
    m_textboxLimit = nullptr;
    m_buttonNext = nullptr;
    m_buttonPractice = nullptr;
    m_buttonCancel = nullptr;
    m_buttonReset = nullptr;
    m_comboAppearance = nullptr;
    m_sliderLimit = nullptr;
    m_compositeColor = nullptr;

    for (int i = 0; i < NumColorPickers; ++i)
    {
        if (m_colorPicker[i])
            m_colorPicker[i]->release();
        m_colorPicker[i] = nullptr;
    }

    m_info->release();
    m_info = nullptr;

    m_pageCustom = nullptr;
    m_viewer = nullptr;

    delete m_callback;
    m_callback = nullptr;

    delete m_objects;                                                                // the watchers only; the objects were deleted by performDeactivate
    m_objects = nullptr;
}

void SwgCuiCraftCustomize::performActivate()
{
    CraftResultHost::Host &host = CraftResultHost::host();

    m_sessionEnded = false;

    if (host.findCurrentStage() == 0 && !host.getSinglePlayer())
    {
        onSessionEnded(true);
        return;
    }

    CuiManager::requestPointer(true);

    m_buttonPractice->SetEnabled(true);
    m_buttonNext->SetEnabled(true);

    const int finalState = host.getFinalState();
    m_textboxLimit->SetVisible(finalState == CraftResultHost::FS_schem);             // vtable +0xb4

    m_checkPractice->SetChecked(!m_practice, true);
    m_checkPractice->SetChecked(m_practice, true);

    m_checkPractice->SetVisible(finalState == CraftResultHost::FS_proto);
    if (finalState == CraftResultHost::FS_schem)
    {
        m_buttonNext->SetVisible(true);
        m_buttonPractice->SetVisible(false);
    }

    UIString limitText;
    UIUtils::FormatLong(limitText, cs_manufactureLimit);
    m_textboxLimit->SetLocalText(limitText);
    m_sliderLimit->SetLowerLimit(0, true);
    m_sliderLimit->SetUpperLimit(cs_manufactureLimit, true);
    m_sliderLimit->SetValue(cs_manufactureLimit, false);

    m_transition = false;

    m_info->activate();

    setupCustomizations();

    m_callback->connect(*this, &SwgCuiCraftCustomize::onComplete, static_cast<CraftMessages::Complete *>(nullptr));
    m_callback->connect(*this, &SwgCuiCraftCustomize::onSessionEnded, static_cast<CraftMessages::SessionEnded *>(nullptr));
}

void SwgCuiCraftCustomize::performDeactivate()
{
    m_practice = m_checkPractice->IsChecked();                                       // the byte at +0x108

    CuiManager::requestPointer(false);

    for (std::vector<Watcher<TangibleObject> >::iterator it = m_objects->begin(); it != m_objects->end(); ++it)
    {
        Object *const object = it->getPointer();
        if (object)
            delete object;                                                           // the scalar deleting destructor, vtable slot 0
    }
    m_objects->clear();

    if (m_viewer)
    {
        m_viewer->clearObjects();
        m_viewer->setPaused(true);
    }

    setIsUpdating(false);

    m_callback->disconnect(*this, &SwgCuiCraftCustomize::onComplete, static_cast<CraftMessages::Complete *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiCraftCustomize::onSessionEnded, static_cast<CraftMessages::SessionEnded *>(nullptr));
}

void SwgCuiCraftCustomize::OnButtonPressed(UIWidget *context)
{
    if (context != m_buttonPractice && context != m_buttonNext)
        return;

    const bool practice = context == m_buttonPractice;

    const int limit = m_textboxLimit->GetNumericIntegerValue();
    if (limit < 1 || cs_manufactureLimit < limit)
    {
        CraftResultHost::host().createInfoBox(CuiStringIdsCraft::err_cust_bad_limit().localize());
        return;
    }

    storeCustomizationInfo(m_textboxName->GetLocalText(), limit);
    CraftResultHost::host().complete(false, practice);
}

void SwgCuiCraftCustomize::OnGenericSelectionChanged(UIWidget *context)
{
    if (context != m_comboAppearance)
        return;

    const int selectedIndex = static_cast<int>(m_comboAppearance->GetSelectedIndex());      // +0x15c
    if (selectedIndex < 0)
    {
        Warning("wtf");
        return;
    }

    if (m_viewer)
        m_viewer->clearObjects();

    if (selectedIndex == 0)
    {
        TangibleObject *const proto = dynamic_cast<TangibleObject *>(CraftResultHost::host().getSchematicPrototype());
        if (!proto)
            Warning("SwgCuiCraftCustomize proto was deleted while craft customizing");
        else if (m_viewer)
            m_viewer->addObject(*proto);
    }
    else
    {
        if (static_cast<int>(m_objects->size()) < selectedIndex)
            Warning("bad index");
        else
        {
            TangibleObject *const object = (*m_objects)[static_cast<size_t>(selectedIndex - 1)].getPointer();
            if (!object)
                Warning("bad obj");
            else
            {
                if (m_viewer)
                    m_viewer->addObject(*object);
                const Unicode::String &name = object->getLocalizedName();
                m_textboxName->SetLocalText(Unicode::isUnicode(name) ? Unicode::String() : name);
            }
        }
    }

    if (m_viewer)
    {
        m_viewer->setViewDirty(true);
        m_viewer->setCameraForceTarget(true);
        m_viewer->recomputeZoom();
        m_viewer->setCameraForceTarget(false);
        m_viewer->setViewDirty(true);
    }
}

void SwgCuiCraftCustomize::OnSliderbarChanged(UIWidget *context)
{
    if (context != m_sliderLimit)
        return;

    m_ignoreTextboxLimit = true;

    UIString text;
    UIUtils::FormatLong(text, m_sliderLimit->GetValue());
    m_textboxLimit->SetLocalText(text);

    m_ignoreTextboxLimit = false;
}

void SwgCuiCraftCustomize::OnTextboxChanged(UIWidget *context)
{
    if (context == m_textboxLimit && !m_ignoreTextboxLimit)
        m_sliderLimit->SetValue(m_textboxLimit->GetNumericIntegerValue(), true);
}

void SwgCuiCraftCustomize::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);

    if (m_transition)
    {
        setIsUpdating(false);
        m_transition = false;
        deactivate();
        CraftResultHost::host().stopCrafting(true, false);
    }
}

void SwgCuiCraftCustomize::onComplete(const bool &wasPrototype)
{
    m_transition = true;
    m_wasPrototype = wasPrototype;
    setIsUpdating(true);
    if (m_viewer)
    {
        m_viewer->clearObjects();
        m_viewer->setPaused(true);
    }
}

void SwgCuiCraftCustomize::setupCustomizations()
{
    CraftResultHost::Host &host = CraftResultHost::host();

    const bool haveSchematic = host.hasManufactureSchematic();
    TangibleObject *const proto = dynamic_cast<TangibleObject *>(host.getSchematicPrototype());     // __RTDynamicCast

    if (m_viewer)
        m_viewer->clearObjects();

    UIDataSource *const dataSource = m_comboAppearance->GetDataSource();
    dataSource->Clear();                                                             // vtable +0x74

    if (!haveSchematic || !proto)
    {
        m_textboxName->SetLocalText(Unicode::String());
        m_pageCustom->SetVisible(false);
        return;
    }

    m_info->setObject(proto, true);

    if (m_viewer)
    {
        m_viewer->addObject(*proto);
        m_viewer->setPaused(false);
        m_viewer->setViewDirty(true);
        m_viewer->setCameraForceTarget(true);
        m_viewer->recomputeZoom();
        m_viewer->setCameraForceTarget(false);
        m_viewer->setViewDirty(true);
    }

    // the name of the prototype, unless it holds characters above 0xff
    {
        const Unicode::String &name = proto->getLocalizedName();
        m_textboxName->SetLocalText(Unicode::isUnicode(name) ? Unicode::String() : name);
    }

    for (int i = 0; i < NumColorPickers; ++i)
    {
        if (m_colorPicker[i])
        {
            m_colorPicker[i]->deactivate();
            m_colorPicker[i]->setLinkedObjects(*m_objects, true);
        }
    }

    // ---- the alternative appearances ---------------------------------------------------------------------------------------------------------
    const int appearanceCount = host.getCustomAppearanceCount();

    if (appearanceCount == 0)
        m_comboAppearance->SetVisible(false);
    else
    {
        {
            UIData *const data = new UIData;
            data->SetProperty(UITextbox::PropertyName::Text, proto->getLocalizedName());
            dataSource->AddChild(data);
        }

        for (int i = 0; i < appearanceCount; ++i)
        {
            std::string appearanceName;
            if (host.getCustomAppearanceName(i, appearanceName))
            {
                UIData *const data = new UIData;

                ClientObject *clientObject = host.createObjectFromTemplateName(appearanceName);
                if (!clientObject)
                {
                    data->SetPropertyNarrow(UITextbox::PropertyName::Text, appearanceName);
                    clientObject = host.createObjectFromTemplateOf(*proto);          // the template of the prototype
                }
                else
                    data->SetProperty(UITextbox::PropertyName::Text, clientObject->getLocalizedName());

                if (clientObject)
                    clientObject->endBaselines();                                    // vtable +0x7c

                m_objects->push_back(Watcher<TangibleObject>(dynamic_cast<TangibleObject *>(clientObject)));
                dataSource->AddChild(data);
            }
        }

        dataSource->Link();                                                          // vtable +0x68
        m_comboAppearance->SetVisible(true);
        m_comboAppearance->SetSelectedIndex(0, true);

        for (int i = 0; i < NumColorPickers; ++i)
            if (m_colorPicker[i] && m_colorPicker[i]->isActive())
                m_colorPicker[i]->setLinkedObjects(*m_objects, true);
    }

    // ---- the colours ---------------------------------------------------------------------------------------------------------------------------
    const int customizationCount = host.getCustomizationCount();
    int colorCount = 0;

    if (customizationCount != 0)
    {
        if (!host.hasCustomizationData(*proto))
            Warning("no cdata");
        else
        {
            for (int i = 0; i < customizationCount && i < NumColorPickers; ++i)
            {
                std::string name;
                int minIndex = 0;
                int index = 0;
                int maxIndex = 0;
                if (host.getCustomizationInfo(i, name, minIndex, index, maxIndex))
                {
                    if (colorCount < NumColorPickers && host.setPaletteVariableValue(*proto, name, index))    // the palette variable's setValue
                    {
                        CraftResultHost::ColorPicker *const picker = m_colorPicker[colorCount];
                        if (picker)
                        {
                            picker->setAutoForceColumns(true);
                            picker->setTarget(proto->getNetworkId(), name, minIndex, maxIndex);
                            picker->activate();
                            picker->setLinkedObjects(*m_objects, true);
                        }
                        ++colorCount;
                    }
                }
            }
        }
    }

    m_pageCustom->ForcePackChildren();

    for (int i = 0; i < NumColorPickers; ++i)
        if (m_colorPicker[i])
            m_colorPicker[i]->updateCellSizes();

    if (m_viewer)
    {
        m_viewer->setViewDirty(true);
        m_viewer->setCameraForceTarget(true);
        m_viewer->recomputeZoom();
        m_viewer->setCameraForceTarget(false);
        m_viewer->setViewDirty(true);
    }

    m_pageCustom->SetVisible(!(colorCount == 0 && appearanceCount < 2));
}

void SwgCuiCraftCustomize::storeCustomizationInfo(const Unicode::String &name, int limit)
{
    CraftResultHost::Host &host = CraftResultHost::host();
    if (!host.hasManufactureSchematic())
    {
        Warning("error, no manf schem");
        return;
    }

    host.setObjectName(name);
    host.setCount(limit);                                                           // the count variable at +0x288

    for (int i = 0; i < NumColorPickers; ++i)
    {
        CraftResultHost::ColorPicker *const picker = m_colorPicker[i];
        if (!picker || !picker->isActive())
            break;
        const std::string &targetVariable = picker->getTargetVariable();            // +0xac
        host.setCustomizationInfo(targetVariable, picker->getValue());
    }

    if (m_comboAppearance->IsVisible())
    {
        // a negative value stands for the default appearance
        host.setCustomizationAppearance(static_cast<int>(m_comboAppearance->GetSelectedIndex()) - 1);
    }
}

void SwgCuiCraftCustomize::onSessionEnded(const bool &)
{
    m_sessionEnded = true;
    closeNextFrame();
}

bool SwgCuiCraftCustomize::close()
{
    CraftResultHost::host().stopCrafting(m_sessionEnded, false);
    return true;
}
