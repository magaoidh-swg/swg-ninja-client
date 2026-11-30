// SwgCuiResourceExtraction_SetResource.cpp -- see SwgCuiResourceExtraction_SetResource.h.
#include "SwgCuiResourceExtraction_SetResource.h"

#include "ClientInstallationSynchronizedUi.h"
#include "CuiIconManager.h"
#include "CuiIconViewer.h"
#include "CuiResourceManager.h"
#include "Game.h"
#include "InstallationObject.h"
#include "ResourceIconManager.h"
#include "UIButton.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UITable.h"
#include "UIWidget.h"

namespace
{
    const float c_maxRange = 32.0f;          // 0x42000000
}

SwgCuiResourceExtraction_SetResource::SwgCuiResourceExtraction_SetResource(UIPage &page)
: CuiMediator("SwgCuiResourceExtraction_SetResource", page),
  UIEventCallback(),
  m_table(nullptr),
  m_hopperContents(new std::vector<std::pair<NetworkId, float> >),
  m_resourceTableModel(nullptr),
  m_buttonOk(nullptr),
  m_buttonCancel(nullptr),
  m_resourceIcons(),
  m_resources(),
  m_resourceNames(),
  m_efficiencies()
{
    getCodeDataObject(TUITable, m_table, "SetResourceTable", false);
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);

    m_resourceTableModel = new TableModel(*this);
    m_resourceTableModel->Attach(nullptr);                                            // vtable +0x10
    m_resourceTableModel->SetName("SetResourceTableModel");
    getPage().AddChild(m_resourceTableModel);                                         // vtable +0x40 on the mediator's page
    m_table->SetTableModel(m_resourceTableModel);
    m_resourceTableModel->updateTableColumnSizes(*m_table);
    m_table->SetCellHeight(0x30);
    m_resourceTableModel->fireDataChanged();
    m_resourceTableModel->fireColumnsChanged();

    setState(MS_closeable);
    setState(MS_closeDeactivates);
}

SwgCuiResourceExtraction_SetResource::~SwgCuiResourceExtraction_SetResource()
{
    delete m_hopperContents;
    m_hopperContents = nullptr;
    if (m_resourceTableModel)
        m_resourceTableModel->Detach(nullptr);                                        // vtable +0x14
    m_resourceTableModel = nullptr;
    m_buttonOk = nullptr;
    m_buttonCancel = nullptr;
    m_table = nullptr;
}

void SwgCuiResourceExtraction_SetResource::performActivate()
{
    update();
    CuiResourceManager::requestResourceData();

    m_table->AddCallback(this);
    m_buttonOk->AddCallback(this);
    m_buttonCancel->AddCallback(this);
    getPage().SetFocus();

    InstallationObject *const harvester = CuiResourceManager::getHarvesterInstallation();
    if (harvester)
    {
        setAssociatedObjectId(harvester->getNetworkId());
        setMaxRangeFromObject(c_maxRange);
        m_resourceTableModel->fireDataChanged();
        m_resourceTableModel->fireColumnsChanged();
    }
}

void SwgCuiResourceExtraction_SetResource::performDeactivate()
{
    m_table->RemoveCallback(this);
    m_buttonOk->RemoveCallback(this);
    m_buttonCancel->RemoveCallback(this);
    clearResources();
    setIsUpdating(false);
}

bool SwgCuiResourceExtraction_SetResource::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (msg.Type == UIMessage::LeftMouseDoubleClick && context == m_table)
        m_buttonOk->Press();
    return true;
}

void SwgCuiResourceExtraction_SetResource::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonOk)
    {
        const int row = static_cast<int>(m_table->GetLastSelectedRow());
        const int logicalRow = m_resourceTableModel->GetLogicalDataRowIndex(row);
        if (logicalRow > -1 && logicalRow < getNumResources())
        {
            const NetworkId id = m_resources[static_cast<size_t>(logicalRow)];
            Object *const player = Game::getPlayer();
            InstallationObject *const harvester = CuiResourceManager::getHarvesterInstallation();
            if (harvester && player)
                harvester->selectHarvesterResource(*player, id);
        }
        deactivate();
    }
    if (context == m_buttonCancel)
        deactivate();
}

void SwgCuiResourceExtraction_SetResource::update()
{
    ClientInstallationSynchronizedUi *const sync = CuiResourceManager::getSynchronized();
    clearResources();
    if (!sync)
        return;                                                                       // the original dereferences the null synchronized ui here

    const std::vector<NetworkId> pools = sync->getResourcePools();                    // the copy
    for (std::vector<NetworkId>::const_iterator it = pools.begin(); it != pools.end(); ++it)
    {
        const CuiResourceManager::ResourceInfo *const info = CuiResourceManager::findResourceInfo(*it);
        if (info)
            addResource(*it, info->name, info->efficiency);
    }

    m_resourceTableModel->fireDataChanged();
    m_resourceTableModel->fireColumnsChanged();

    int selectedRows = 0;
    m_table->GetPropertyInteger(UITable::PropertyName::SelectedRowCount, selectedRows);
    if (selectedRows == 0)
        m_table->SelectRow(0);
}

void SwgCuiResourceExtraction_SetResource::clearResources()
{
    m_resources.clear();
    m_resourceNames.clear();
    for (std::vector<UIWidget *>::iterator it = m_resourceIcons.begin(); it != m_resourceIcons.end(); ++it)
    {
        if (*it)
            (*it)->Detach(nullptr);                                                   // vtable +0x14
    }
    m_resourceIcons.clear();
    m_efficiencies.clear();
}

void SwgCuiResourceExtraction_SetResource::addResource(const NetworkId &id, const Unicode::String &name, int efficiency)
{
    m_resources.push_back(id);
    m_resourceNames.push_back(name);
    m_efficiencies.push_back(efficiency);

    Object *const object = static_cast<Object *>(ResourceIconManager::getObjectForType(id));
    UIWidget *icon = nullptr;
    if (object)
    {
        CuiIconViewer *const viewer = CuiIconManager::createObjectIcon(*object, nullptr);
        if (viewer)
        {
            viewer->widget().SetDragable(false);
            viewer->widget().SetContextCapable(false, false);
            viewer->setRotateSpeed(0.0f);
            viewer->widget().Attach(nullptr);                                         // vtable +0x10
            icon = &viewer->widget();
        }
    }
    m_resourceIcons.push_back(icon);
}

NetworkId SwgCuiResourceExtraction_SetResource::getResourceAtPosition(int index) const
{
    if (getNumResources() <= index)
        return NetworkId::cms_invalid;
    return m_resources[static_cast<size_t>(index)];
}

int SwgCuiResourceExtraction_SetResource::getEfficiencyAtPosition(int index) const
{
    if (getNumResources() <= index)
        return 0;
    return m_efficiencies[static_cast<size_t>(index)];
}

Unicode::String SwgCuiResourceExtraction_SetResource::getNameAtPosition(int index) const
{
    if (index < getNumResources())
        return m_resourceNames[static_cast<size_t>(index)];
    return Unicode::String();
}

UIWidget *SwgCuiResourceExtraction_SetResource::getIconAtPosition(int index) const
{
    if (getNumResources() <= index)
        return nullptr;
    return m_resourceIcons[static_cast<size_t>(index)];
}

int SwgCuiResourceExtraction_SetResource::getNumResources() const
{
    return static_cast<int>(m_resources.size());
}
