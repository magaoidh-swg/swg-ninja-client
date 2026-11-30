// SwgCuiInventoryContainerDetails.cpp -- see SwgCuiInventoryContainerDetails.h.
#include "SwgCuiInventoryContainerDetails.h"

#include "Callback.h"
#include "ClientObject.h"
#include "CuiDragInfo.h"
#include "CuiIconViewer.h"
#include "InventoryHost.h"
#include "SwgCuiContainerInterface.h"
#include "Transceiver.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UITable.h"
#include "UIWidget.h"

#include <algorithm>

const char *const SwgCuiInventoryContainerDetails::MediatorName = "SwgCuiInventoryContainerDetails";

// SwgCuiInventoryContainerDetailsNamespace::MyIconCallback: the object icon size changed in the preferences
class SwgCuiInventoryContainerDetails::IconCallback : public CallbackReceiver
{
public:
    explicit IconCallback(SwgCuiInventoryContainerDetails &details) : m_details(&details) {}
    virtual void performCallback() { m_details->onIconCallback(); }
    virtual ~IconCallback() { m_details = nullptr; }

private:
    SwgCuiInventoryContainerDetails *m_details;
};

namespace
{
    // fild [rowHeight]; x87 24 bit: the preference size (a float) times the integer row height, truncated by _ftol
    long scaledCellHeight(long originalRowHeight)
    {
        return static_cast<long>(InventoryHost::get().getObjectIconSize() * static_cast<float>(originalRowHeight));   // * fimul
    }
}

SwgCuiInventoryContainerDetails::SwgCuiInventoryContainerDetails(UIPage &page)
: CuiMediator(MediatorName, page),
  UIEventCallback(),
  m_table(nullptr),
  m_tableModel(new TableModel),
  m_containerMediator(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_updatingSelection(false),
  m_originalRowHeight(0),
  m_iconCallback(nullptr)
{
    m_iconCallback = new IconCallback(*this);

    getCodeDataObject(TUITable, m_table, "table", false);   // TUITable is type 0x55; FATAL when missing

    m_tableModel->Attach(nullptr);                          // virtual slot 4
    getPage().AddChild(m_tableModel);                       // virtual slot 16
    m_table->SetTableModel(m_tableModel);
    m_tableModel->updateTableColumnSizes(*m_table);
    m_originalRowHeight = m_table->GetCellHeight();         // *(table + 0x12C)
}

SwgCuiInventoryContainerDetails::~SwgCuiInventoryContainerDetails()
{
    setContainerMediator(nullptr);
    m_containerMediator = nullptr;

    delete m_iconCallback;
    m_iconCallback = nullptr;

    delete m_callback;
    m_callback = nullptr;

    m_table->SetTableModel(nullptr);
    m_table = nullptr;

    m_tableModel->Detach(nullptr);   // virtual slot 5
    m_tableModel = nullptr;
}

void SwgCuiInventoryContainerDetails::setContainerMediator(SwgCuiInventoryContainer *containerMediator)
{
    if (m_containerMediator != containerMediator)
    {
        if (m_containerMediator)
            m_containerMediator->release();
        m_containerMediator = containerMediator;
        if (m_containerMediator)
            m_containerMediator->fetch();

        m_tableModel->setContainerMediator(m_containerMediator);
        m_table->SetCellHeight(scaledCellHeight(m_originalRowHeight));
    }
}

void SwgCuiInventoryContainerDetails::performActivate()
{
    if (Callback *const preferences = InventoryHost::get().getObjectIconCallback())
        preferences->attachReceiver(*m_iconCallback);

    m_tableModel->fireColumnsChanged();
    m_tableModel->fireDataChanged();

    m_callback->connect(m_containerMediator->getTransceiverListReset(), *this, &SwgCuiInventoryContainerDetails::onListReset);
    m_callback->connect(m_containerMediator->getTransceiverSelection(), *this, &SwgCuiInventoryContainerDetails::onSelection);

    updateSelection();
    applySelection(true);

    m_table->AddCallback(this);

    const SwgCuiInventoryContainer::ViewerMap &viewers = m_containerMediator->getViewers();
    for (SwgCuiInventoryContainer::ViewerMap::const_iterator it = viewers.begin(); it != viewers.end(); ++it)
        if (it->second)
            it->second->setDrawName(false);
}

void SwgCuiInventoryContainerDetails::performDeactivate()
{
    if (Callback *const preferences = InventoryHost::get().getObjectIconCallback())
        preferences->detachReceiver(*m_iconCallback);

    m_table->RemoveCallback(this);

    m_callback->disconnect(m_containerMediator->getTransceiverListReset(), *this, &SwgCuiInventoryContainerDetails::onListReset);
    m_callback->disconnect(m_containerMediator->getTransceiverSelection(), *this, &SwgCuiInventoryContainerDetails::onSelection);

    const SwgCuiInventoryContainer::ViewerMap &viewers = m_containerMediator->getViewers();
    for (SwgCuiInventoryContainer::ViewerMap::const_iterator it = viewers.begin(); it != viewers.end(); ++it)
        if (it->second)
            it->second->setDrawName(true);

    applyStates();
}

void SwgCuiInventoryContainerDetails::applyStates()
{
    const int count = static_cast<int>(m_containerMediator->getObjects().size());

    SwgCuiInventoryContainer::IntVector iv;
    iv.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i)
    {
        const int index = m_tableModel->GetLogicalDataRowIndex(i);
        if (index < 0)
            return;
        iv.push_back(index);
    }

    m_containerMediator->setObjectSorting(iv);
    applySelection(false);
}

void SwgCuiInventoryContainerDetails::applySelection(bool visual)
{
    m_updatingSelection = true;

    const UITable::LongVector &selectedRows = m_table->GetSelectedRows();            // table +0x14C

    SwgCuiInventoryContainer::ObjectWatcherVector owv;
    owv.reserve(selectedRows.size());

    const SwgCuiInventoryContainer::ObjectWatcherVector &objects = m_containerMediator->getObjects();
    const int numObjects = static_cast<int>(objects.size());

    for (UITable::LongVector::const_iterator it = selectedRows.begin(); it != selectedRows.end(); ++it)
    {
        const int index = static_cast<int>(*it);
        if (index >= 0 && index < numObjects)
        {
            if (visual)
            {
                const int logicalIndex = m_tableModel->GetLogicalDataRowIndex(index);
                if (logicalIndex >= 0)
                    owv.push_back(objects[static_cast<size_t>(logicalIndex)]);
            }
            else
                owv.push_back(objects[static_cast<size_t>(index)]);
        }
    }

    m_containerMediator->setSelection(owv);
    m_updatingSelection = false;
}

bool SwgCuiInventoryContainerDetails::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (!m_containerMediator || context != m_table)
        return true;

    long rowVisual = 0;
    if (!m_table->GetCellFromPoint(msg.MouseCoords, &rowVisual, nullptr))
        return true;

    const long rowLogical = m_tableModel->GetLogicalDataRowIndex(static_cast<int>(rowVisual));
    CuiIconViewer *const viewer = m_containerMediator->getWidgetAtPosition(static_cast<int>(rowLogical));

    switch (msg.Type)
    {
    case UIMessage::LeftMouseDoubleClick:
        if (viewer)
        {
            m_containerMediator->handleDoubleClick(*viewer);
            return false;
        }
        break;

    case UIMessage::ContextRequest:
        if (viewer)
        {
            const UIPoint world = context->GetWorldLocation();
            return m_containerMediator->handleRadialMenu(*viewer, UIPoint(world.x + msg.MouseCoords.x, world.y + msg.MouseCoords.y));
        }
        break;

    case UIMessage::DragEnd:
        if (msg.DragTarget == context)
        {
            if (msg.DragObject)
            {
                const CuiDragInfo cdinfo(*msg.DragObject);
                if (cdinfo.type == CuiDragInfoTypes::CDIT_object)
                {
                    std::string slotName;
                    ClientObject *const destination = findDropDestination(viewer, slotName);
                    if (destination)
                        m_containerMediator->handleDrop(cdinfo, *destination, slotName);
                }
            }
            return false;
        }
        break;

    case UIMessage::DragOver:
        context->SetDropFlagOk(false);
        if (msg.DragObject)
        {
            const CuiDragInfo cdinfo(*msg.DragObject);
            if (cdinfo.type == CuiDragInfoTypes::CDIT_object)
            {
                std::string slotName;
                ClientObject *const destination = findDropDestination(viewer, slotName);
                if (destination && destination != cdinfo.objectId.getObject())
                {
                    if (InventoryHost::get().dragManagerIsDropOk(cdinfo, *destination, slotName))
                        context->SetDropFlagOk(true);
                }
            }
        }
        return false;

    default:
        break;
    }
    return true;
}

ClientObject *SwgCuiInventoryContainerDetails::findDropDestination(CuiIconViewer *viewer, std::string &slotName)
{
    slotName.clear();

    if (viewer)
    {
        ClientObject *const object = dynamic_cast<ClientObject *>(viewer->getLastObject());
        if (object && SwgCuiContainerInterface::getVolumeContainer(*object))
            return object;
    }

    slotName = m_containerMediator->getContainerSlotName();
    return m_containerMediator->getContainerObject();
}

void SwgCuiInventoryContainerDetails::onListReset(const bool &)
{
    m_tableModel->fireColumnsChanged();
    m_tableModel->fireDataChanged();
}

void SwgCuiInventoryContainerDetails::onSelection(const std::pair<int, ClientObject *> &)
{
}

void SwgCuiInventoryContainerDetails::OnGenericSelectionChanged(UIWidget *context)
{
    if (context == m_table && !m_updatingSelection)
        applySelection(true);
}

void SwgCuiInventoryContainerDetails::updateSelection()
{
    m_updatingSelection = true;

    const SwgCuiInventoryContainer::ObjectWatcherVector &objects = m_containerMediator->getObjects();
    const SwgCuiInventoryContainer::ObjectWatcherVector &selection = m_containerMediator->getSelection();

    m_table->SelectRow(-1);

    if (!selection.empty())
    {
        const SwgCuiInventoryContainer::ObjectWatcher &last = selection.back();
        SwgCuiInventoryContainer::ObjectWatcherVector::const_iterator it = objects.begin();
        for (; it != objects.end(); ++it)
            if (it->getPointer() == last.getPointer())
                break;
        if (it != objects.end())
        {
            const int logicalIndex = static_cast<int>(it - objects.begin());
            const int visualRow = m_tableModel->GetVisualDataRowIndex(logicalIndex);
            if (visualRow >= 0)
                m_table->AddRowSelection(visualRow);
        }
    }

    m_updatingSelection = false;
}

void SwgCuiInventoryContainerDetails::setType(int type)
{
    m_tableModel->setType(type);
}

void SwgCuiInventoryContainerDetails::onIconCallback()
{
    const long cellHeight = scaledCellHeight(m_originalRowHeight);
    if (m_table->GetCellHeight() != cellHeight)
    {
        m_table->SetCellHeight(cellHeight);
        m_tableModel->fireColumnsChanged();
        m_tableModel->fireDataChanged();
    }
}

void SwgCuiInventoryContainerDetails::setSortOnColumnState(int column, UITableModel::SortDirection direction)
{
    m_tableModel->sortOnColumn(column, direction);
}

bool SwgCuiInventoryContainerDetails::getSortOnColumnState(int &column, UITableModel::SortDirection &direction)
{
    return m_tableModel->getSortOnColumnState(column, direction);
}

int SwgCuiInventoryContainerDetails::getDefaultSortColumn() const
{
    return m_tableModel->getDefaultSortColumn();
}
