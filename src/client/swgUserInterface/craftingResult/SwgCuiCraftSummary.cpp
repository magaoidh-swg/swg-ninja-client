// SwgCuiCraftSummary.cpp -- see SwgCuiCraftSummary.h.
#include "SwgCuiCraftSummary.h"

#include "ClientObject.h"
#include "CraftResultMessages.h"
#include "CraftResultHost.h"
#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "DraftSchematicInfo.h"
#include "DraftSchematicManager.h"
#include "Fatal.h"
#include "Ftol.h"
#include "StringId.h"
#include "SwgCuiInventoryInfo.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIClock.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UILowerString.h"
#include "UIPage.h"
#include "UITable.h"
#include "UITableModelDefault.h"
#include "UIText.h"
#include "UIUtils.h"
#include "UIWidget.h"
#include "UnicodeUtils.h"
#include "X87Precision.h"

#include <cstdio>

const char *const SwgCuiCraftSummary::MediatorName = "WS_CraftSummary";
const char *const SwgCuiCraftSummary::PagePath = "/Craft.Summary";

namespace
{
    const char *const cs_mediatorOption = "WS_CraftOption";
    const char *const cs_mediatorCustomize = "WS_CraftCustomize";
}

SwgCuiCraftSummary::SwgCuiCraftSummary(UIPage &page)
: CuiMediator("SwgCuiCraftSummary", page),
  UIEventCallback(),
  UINotification(),
  m_buttonNext(nullptr),
  m_transition(false),
  m_mediatorInfo(nullptr),
  m_table(nullptr),
  m_pageSampleBar(nullptr),
  m_bars(new std::vector<UIPage *>),
  m_callback(new MessageDispatch::Callback),
  m_textSuccess(nullptr),
  m_sessionEnded(false)
{
    getCodeDataObject(TUIButton, m_buttonNext, "buttonNext", false);
    getCodeDataObject(TUITable, m_table, "table", false);
    getCodeDataObject(TUIPage, m_pageSampleBar, "pageSampleBar", false);
    getCodeDataObject(TUIText, m_textSuccess, "textSuccess", false);                 // type 0x23 (FATAL without it)

    m_textSuccess->SetPreLocalized(true);
    m_textSuccess->SetLocalText(UIString());                                         // UIText::Clear (pre localized: SetLocalText of the empty string)

    UIPage *pageMediatorInfo = nullptr;
    getCodeDataObject(TUIPage, pageMediatorInfo, "pageMediatorInfo", false);
    m_mediatorInfo = new SwgCuiInventoryInfo(*pageMediatorInfo, false);
    m_mediatorInfo->fetch();

    m_pageSampleBar->SetVisible(false);                                              // vtable +0xb4

    setState(MS_closeable);                                                          // states |= 4
}

SwgCuiCraftSummary::~SwgCuiCraftSummary()
{
    delete m_callback;
    m_callback = nullptr;

    delete m_bars;
    m_bars = nullptr;

    m_mediatorInfo->release();
    m_mediatorInfo = nullptr;

    m_buttonNext = nullptr;
    m_table = nullptr;
}

void SwgCuiCraftSummary::performActivate()
{
    CraftResultHost::Host &host = CraftResultHost::host();

    m_sessionEnded = false;

    if (!CraftResultHost::isCrafting())
    {
        onSessionEnded(true);
        return;
    }

    m_textSuccess->SetLocalText(host.getLocalizedAssemblyResult());
    CuiManager::requestPointer(true);
    m_mediatorInfo->activate();
    m_transition = false;
    m_buttonNext->AddCallback(static_cast<UIEventCallback *>(this));

    UITableModelDefault *const model = dynamic_cast<UITableModelDefault *>(m_table->GetTableModel());
    if (model)
    {
        model->ClearData();
        UIString tooltip;

        if (host.hasManufactureSchematic())
        {
            const DraftSchematicInfo *const dsi = DraftSchematicManager::findDraftSchematic(host.getCurrentDraftSchematicCrc());
            UIDataSource *const nameColumn = model->GetColumnDataSource(0);
            UIDataSource *const percentColumn = model->GetColumnDataSource(1);
            UIDataSource *const barColumn = model->GetColumnDataSource(2);

            const bool singlePlayer = host.getSinglePlayer();
            int attributeCount = host.getExperimentAttribCount();
            if (singlePlayer)
                attributeCount = 5;

            m_table->SetVisible(attributeCount > 0);

            m_bars->reserve(static_cast<size_t>(attributeCount > 0 ? attributeCount : 0));

            for (int i = 0; i < attributeCount; ++i)
            {
                const X87::Rounder r;

                StringId id;
                float minValue = 0.0f, maxValue = 0.0f, curValue = 0.0f, resourceMaxValue = 0.0f;
                if (singlePlayer)
                {
                    char buffer[32];
                    std::snprintf(buffer, sizeof(buffer), "string_%d", i);
                    id = StringId("client_test_table", buffer);
                    minValue = 10.0f;
                    maxValue = 120.0f;
                    resourceMaxValue = 90.0f;
                    if (i == 0)
                        curValue = minValue;
                    else
                        curValue = static_cast<float>(r(r.mul(static_cast<double>(host.randomDraw()), static_cast<double>(3.7252903e-08f)) + 10.0));
                }
                else
                    CraftResultHost::findManufactureSchematicAttributeValues(i, id, minValue, maxValue, curValue, resourceMaxValue);

                tooltip.clear();
                if (dsi)
                    host.formatDraftAttribWeights(*dsi, tooltip, id.localize());

                // the percent of the range, (100 / (max - min)) * (cur - min), each operation rounded at the x87 precision of the process
                const double range = r(static_cast<double>(maxValue) - static_cast<double>(minValue));
                float percent = 0.0f;
                if (range != 0.0)
                    percent = static_cast<float>(r(r(static_cast<double>(curValue) - static_cast<double>(minValue)) * r(100.0 / range)));
                const int percentInt = SharedMath::ftolLow32(static_cast<double>(percent));

                const std::string debugString = id.getDebugString();

                {
                    UIData *const data = new UIData;
                    // the attribute names may contain upper case characters
                    const StringId lowerId(id.getTable(), Unicode::toLower(id.getText()));
                    UIString name;
                    lowerId.localize(name);
                    data->SetProperty(UITableModelDefault::DataProperties::Value, name);
                    data->SetProperty(UITableModelDefault::DataProperties::LocalTooltip, tooltip);
                    nameColumn->AddChild(data);                                      // vtable +0x40
                }

                {
                    UIData *const data = new UIData;
                    UIString text;
                    UIUtils::FormatLong(text, percentInt);
                    data->SetProperty(UITableModelDefault::DataProperties::Value, text);
                    data->SetProperty(UITableModelDefault::DataProperties::LocalTooltip, tooltip);
                    percentColumn->AddChild(data);
                }

                {
                    UIData *const data = new UIData;

                    UIPage *bar = nullptr;
                    if (i < static_cast<int>(m_bars->size()))
                        bar = (*m_bars)[static_cast<size_t>(i)];
                    else
                    {
                        bar = dynamic_cast<UIPage *>(m_pageSampleBar->DuplicateObject());   // vtable +0x6c
                        bar->SetVisible(false);
                        bar->Attach(nullptr);                                        // vtable +0x10
                        m_bars->push_back(bar);
                        getPage().AddChild(bar);                                     // vtable +0x40
                        bar->Link();                                                 // vtable +0x68
                    }

                    bar->SetName(debugString);
                    UIWidget *const valueWidget = dynamic_cast<UIWidget *>(bar->GetObjectFromPath("value", TUIWidget));   // 0x18..fac "value"
                    bar->SetWidth(valueWidget->GetLocation().x * 2 + 100);           // vtable +0x7c
                    bar->SetLocation(UIPoint::zero, false);
                    // always show a little of the bar, even at 0%
                    valueWidget->SetWidth(5 - SharedMath::ftolLow32(r(static_cast<double>(percent) * static_cast<double>(-0.95f))));
                    barColumn->AddChild(data);

                    UIString path;
                    m_table->GetPathTo(path, bar);
                    data->SetProperty(UITableModelDefault::DataProperties::Value, path);
                    data->SetProperty(UITableModelDefault::DataProperties::LocalTooltip, tooltip);
                    bar->SetPropertyInteger(UITableModel::DataProperties::WidgetValue, percentInt);
                }
            }
        }

        model->fireColumnsChanged();
        model->fireDataChanged();
    }

    m_mediatorInfo->setObject(host.getSchematicPrototype(), true);

    m_callback->connect(*this, &SwgCuiCraftSummary::onSessionEnded, static_cast<CraftMessages::SessionEnded *>(nullptr));
}

void SwgCuiCraftSummary::performDeactivate()
{
    CuiManager::requestPointer(false);

    m_callback->disconnect(*this, &SwgCuiCraftSummary::onSessionEnded, static_cast<CraftMessages::SessionEnded *>(nullptr));

    UIClock::gUIClock().StopListening(static_cast<UINotification *>(this));
    m_buttonNext->RemoveCallback(static_cast<UIEventCallback *>(this));

    m_mediatorInfo->deactivate();

    for (std::vector<UIPage *>::iterator it = m_bars->begin(); it != m_bars->end(); ++it)
    {
        getPage().RemoveChild(*it);                                                  // vtable +0x44
        (*it)->Detach(nullptr);                                                      // vtable +0x14
    }
    m_bars->clear();
}

void SwgCuiCraftSummary::OnButtonPressed(UIWidget *context)
{
    if (context != m_buttonNext)
        return;

    deactivate();

    CraftResultHost::Host &host = CraftResultHost::host();
    if (host.findCraftingLevel() > 1)
    {
        if (host.canManufacture() || CraftResultHost::canExperiment())
        {
            CuiMediatorFactory::activateInWorkspace(cs_mediatorOption, false, true);
            return;
        }
    }

    host.setFinalState(CraftResultHost::FS_proto);
    CuiMediatorFactory::activateInWorkspace(cs_mediatorCustomize, false, true);
}

void SwgCuiCraftSummary::Notify(UINotificationServer *, UIBaseObject *, Code)
{
    if (m_transition)
    {
        UIClock::gUIClock().StopListening(static_cast<UINotification *>(this));
        m_transition = false;
        deactivate();
    }
}

void SwgCuiCraftSummary::onSessionEnded(const bool &)
{
    m_sessionEnded = true;
    closeNextFrame();
}

bool SwgCuiCraftSummary::close()
{
    CraftResultHost::host().stopCrafting(m_sessionEnded, false);
    return true;
}
