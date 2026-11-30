// SwgCuiResourceExtraction_Hopper.cpp -- see SwgCuiResourceExtraction_Hopper.h.
#include "SwgCuiResourceExtraction_Hopper.h"

#include "ClientInstallationSynchronizedUi.h"
#include "CuiIconManager.h"
#include "CuiIconViewer.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "CuiResourceManager.h"
#include "Fatal.h"
#include "InstallationObject.h"
#include "ResourceIconManager.h"
#include "SwgCuiResourceStringIds.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITable.h"
#include "UIWidget.h"

#include <cmath>
#include <cstdio>

#include "SwgCuiResourceExtraction_Quantity.h"

namespace
{
    const char *const c_quantityName = "WS_ResourceExtraction_Quantity";
    const float c_maxRange = 32.0f;                                                      // 0x42000000
    const float c_maxRetrievable = 100000.0f;

    const char *const c_nameText = "InnerPage.NameText";
    const char *const c_efficiencyText = "InnerPage.ResourceBar.EfficiencyText";
    const char *const c_barHolster = "InnerPage.ResourceBar.EfficiencyHolster";
    const char *const c_efficiencyBar = "InnerPage.ResourceBar.EfficiencyHolster.Bar";
}

SwgCuiResourceExtraction_Hopper::SwgCuiResourceExtraction_Hopper(UIPage &page)
: CuiMediator("SwgCuiResourceExtraction_Hopper", page),
  UIEventCallback(),
  m_buttonOk(nullptr),
  m_buttonDiscard(nullptr),
  m_buttonRetrieve(nullptr),
  m_buttonDumpAll(nullptr),
  m_textDisplay(nullptr),
  m_hopperTable(nullptr),
  m_mediatorQuantity(nullptr),
  m_sampleResource(nullptr),
  m_hopperContents(new HopperContentsVector),
  m_resourceTableModel(nullptr),
  m_resourceIcons(),
  m_resources(),
  m_resourceHoppers(),
  m_callback(new MessageDispatch::Callback)
{
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);
    getCodeDataObject(TUIButton, m_buttonDiscard, "buttonDump", false);
    getCodeDataObject(TUIButton, m_buttonRetrieve, "buttonRetrieve", false);
    getCodeDataObject(TUIText, m_textDisplay, "textDisplay", false);
    getCodeDataObject(TUITable, m_hopperTable, "hopperTable", false);
    getCodeDataObject(TUIButton, m_buttonDumpAll, "buttonDumpAll", false);

    m_resourceTableModel = new TableModel(*this);
    m_resourceTableModel->Attach(nullptr);                                            // vtable +0x10
    m_resourceTableModel->SetName("HopperTableModel");
    getPage().AddChild(m_resourceTableModel);                                         // vtable +0x40 on the mediator's page
    m_hopperTable->SetTableModel(m_resourceTableModel);
    m_resourceTableModel->updateTableColumnSizes(*m_hopperTable);
    m_hopperTable->SetCellHeight(0x30);
    m_resourceTableModel->fireDataChanged();
    m_resourceTableModel->fireColumnsChanged();

    setState(MS_closeable);
    setState(MS_closeDeactivates);
}

SwgCuiResourceExtraction_Hopper::~SwgCuiResourceExtraction_Hopper()
{
    delete m_callback;
    m_callback = nullptr;

    delete m_hopperContents;
    m_hopperContents = nullptr;

    if (m_resourceTableModel)
        m_resourceTableModel->Detach(nullptr);                                        // vtable +0x14
    m_resourceTableModel = nullptr;

    m_buttonOk = nullptr;
    m_buttonDiscard = nullptr;
    m_buttonDumpAll = nullptr;
    m_buttonRetrieve = nullptr;
    m_textDisplay = nullptr;
    m_hopperTable = nullptr;
    m_sampleResource = nullptr;
}

void SwgCuiResourceExtraction_Hopper::performActivate()
{
    update();
    CuiResourceManager::requestResourceData();
    CuiMediatorFactory::deactivateInWorkspace(c_quantityName);

    m_hopperTable->AddCallback(this);
    getPage().SetFocus();
    m_buttonOk->AddCallback(this);
    m_buttonDiscard->AddCallback(this);
    m_buttonRetrieve->AddCallback(this);
    m_buttonDumpAll->AddCallback(this);
    m_resourceTableModel->fireDataChanged();
    m_resourceTableModel->fireColumnsChanged();

    InstallationObject *const harvester = CuiResourceManager::getHarvesterInstallation();
    if (harvester)
    {
        setAssociatedObjectId(harvester->getNetworkId());
        setMaxRangeFromObject(c_maxRange);
        m_callback->connect(*this, &SwgCuiResourceExtraction_Hopper::onEmptyCompleted, static_cast<CuiResourceManager::Messages::EmptyCompleted *>(nullptr));
    }
}

void SwgCuiResourceExtraction_Hopper::performDeactivate()
{
    m_callback->disconnect(*this, &SwgCuiResourceExtraction_Hopper::onEmptyCompleted, static_cast<CuiResourceManager::Messages::EmptyCompleted *>(nullptr));

    m_hopperTable->RemoveCallback(this);
    m_buttonOk->RemoveCallback(this);
    m_buttonDiscard->RemoveCallback(this);
    m_buttonRetrieve->RemoveCallback(this);
    m_buttonDumpAll->RemoveCallback(this);
    CuiMediatorFactory::deactivateInWorkspace(c_quantityName);
    clearResources();
    setIsUpdating(false);
}

void SwgCuiResourceExtraction_Hopper::onEmptyCompleted(const bool &)
{
    update();
    CuiResourceManager::requestResourceData();
}

void SwgCuiResourceExtraction_Hopper::onDumpAllBoxCompleted(const CuiMessageBox &box)
{
    if (box.getCompletedButtonType() == CuiMessageBox::GBT_Yes || box.getCompletedButtonType() == CuiMessageBox::GBT_Ok)       // +0x2c == 4 || == 1
        CuiResourceManager::dumpAll();
}

bool SwgCuiResourceExtraction_Hopper::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (msg.Type == UIMessage::LeftMouseDoubleClick && context == m_hopperTable)
        m_buttonRetrieve->Press();
    return true;
}

void SwgCuiResourceExtraction_Hopper::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonOk)
    {
        deactivate();
        return;
    }

    if (context == m_buttonDiscard || context == m_buttonRetrieve)
    {
        const bool discard = (context == m_buttonDiscard);
        const int row = static_cast<int>(m_hopperTable->GetLastSelectedRow());
        if (row < 0 || row >= static_cast<int>(m_hopperContents->size()))
        {
            CuiMessageBox::createInfoBox(SwgCuiResourceStringIds::res_pleaseselectresource().localize(), nullptr, true);
            return;
        }

        const HopperContentElement &elem = (*m_hopperContents)[static_cast<size_t>(row)];
        float amount = elem.second;
        if (!discard)
        {
            int retrievable = static_cast<int>(c_maxRetrievable);                     // 100000
            if (elem.second < c_maxRetrievable)
                retrievable = static_cast<int>(std::floor(static_cast<double>(elem.second)));    // __ftol
            amount = static_cast<float>(retrievable);
        }

        m_mediatorQuantity = static_cast<SwgCuiResourceExtraction_Quantity *>(CuiMediatorFactory::activateInWorkspace(c_quantityName, false, true));
        if (m_mediatorQuantity)
            m_mediatorQuantity->setInfo(elem.first, amount, discard);
        m_resourceTableModel->fireDataChanged();
        m_resourceTableModel->fireColumnsChanged();
        m_hopperTable->RemoveRowSelection(row);
        return;
    }

    if (context == m_buttonDumpAll)
        CuiMessageBox::createYesNoBox(SwgCuiResourceStringIds::res_confirm_dumpall_hopper().localize(), &SwgCuiResourceExtraction_Hopper::onDumpAllBoxCompleted, true);
}

// the pointer parameter of the original is a UIPage; every caller passes null in this build
void SwgCuiResourceExtraction_Hopper::updateHopperContentBarPage(const std::pair<NetworkId, unsigned short> &elem, float, int maxContents, UIWidget *page) const
{
    if (!page)
        return;

    const CuiResourceManager::ResourceInfo *const info = CuiResourceManager::findResourceInfo(elem.first);

    UIText *const nameText = dynamic_cast<UIText *>(page->GetObjectFromPath(c_nameText, TUIText));                // dynamic_cast
    if (nameText)
        nameText->SetText(info ? info->name : Unicode::String());

    UIText *const efficiencyText = dynamic_cast<UIText *>(page->GetObjectFromPath(c_efficiencyText, TUIText));
    if (efficiencyText)
    {
        char buffer[128];
        std::snprintf(buffer, sizeof(buffer), "%d", static_cast<int>(elem.second));
        efficiencyText->SetText(UIUnicode::narrowToWide(buffer));
    }

    UIWidget *const holster = dynamic_cast<UIWidget *>(page->GetObjectFromPath(c_barHolster, TUIWidget));
    const int totalLength = (holster && holster->IsA(TUIWidget)) ? holster->GetWidth() : 0;

    UIWidget *const bar = dynamic_cast<UIWidget *>(page->GetObjectFromPath(c_efficiencyBar, TUIWidget));
    if (bar)
    {
        if (maxContents != 0)
            bar->SetWidth(static_cast<int>(elem.second) * totalLength / maxContents);  // vtable +0x7c
        else
            bar->SetWidth(0);
    }
}

void SwgCuiResourceExtraction_Hopper::update()
{
    ClientInstallationSynchronizedUi *const sync = CuiResourceManager::getSynchronized();

    clearResources();
    m_hopperContents->clear();                                                         // vec, begin, end

    if (sync)
    {
        const HopperContentsVector &hopper = sync->getHopperContentsVector();
        *m_hopperContents = hopper;                                                    // the vector assignment

        for (HopperContentsVector::const_iterator it = hopper.begin(); it != hopper.end(); ++it)
        {
            Object *const object = static_cast<Object *>(ResourceIconManager::getObjectForType(it->first));
            UIWidget *icon = nullptr;
            if (object)
            {
                CuiIconViewer *const viewer = CuiIconManager::createObjectIcon(*object, nullptr);
                if (viewer)
                {
                    viewer->setAlterObjects(true);
                    viewer->widget().SetDragable(false);
                    viewer->widget().SetContextCapable(false, false);
                    viewer->setRotateSpeed(0.0f);
                    viewer->widget().Attach(nullptr);                                  // vtable +0x10
                    icon = &viewer->widget();
                }
            }
            m_resourceIcons.push_back(icon);
            m_resources.push_back(it->first);

            const std::pair<NetworkId, unsigned short> bar(it->first, static_cast<unsigned short>(static_cast<int>(it->second)));     // __ftol into a uint16
            updateHopperContentBarPage(bar, sync->getHopperContentsCur(), sync->getHopperContentsMax(), nullptr);
        }

        char buffer[128];
        std::snprintf(buffer, sizeof(buffer), "%d/%d", static_cast<int>(std::floor(static_cast<double>(sync->getHopperContentsCur()))), sync->getHopperContentsMax());
        m_textDisplay->SetText(UIUnicode::narrowToWide(buffer));
    }

    m_resourceTableModel->fireColumnsChanged();
    m_resourceTableModel->fireDataChanged();
}

void SwgCuiResourceExtraction_Hopper::clearResources()
{
    m_resources.clear();
    for (std::vector<UIWidget *>::iterator it = m_resourceIcons.begin(); it != m_resourceIcons.end(); ++it)
    {
        if (*it)
            (*it)->Detach(nullptr);                                                    // vtable +0x14
    }
    m_resourceIcons.clear();
    m_resourceHoppers.clear();
}

NetworkId SwgCuiResourceExtraction_Hopper::getResourceAtPosition(int index) const
{
    if (getNumResources() <= index)
        return NetworkId::cms_invalid;
    return m_resources[static_cast<size_t>(index)];
}

UIPage *SwgCuiResourceExtraction_Hopper::getResourceHopperAtPosition(int index) const
{
    if (getNumResources() <= index)
        return nullptr;
    return m_resourceHoppers[static_cast<size_t>(index)];
}

UIWidget *SwgCuiResourceExtraction_Hopper::getResourceIconAtPosition(int index) const
{
    if (getNumResources() <= index)
        return nullptr;
    return m_resourceIcons[static_cast<size_t>(index)];
}

int SwgCuiResourceExtraction_Hopper::getNumResources() const
{
    return static_cast<int>(m_resources.size());
}

float SwgCuiResourceExtraction_Hopper::getHopperSizeForResource(const NetworkId &resource) const
{
    for (HopperContentsVector::const_iterator it = m_hopperContents->begin(); it != m_hopperContents->end(); ++it)
    {
        if (it->first == resource)
            return it->second;
    }
    return 0.0f;
}
