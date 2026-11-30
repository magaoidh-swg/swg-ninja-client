// SwgCuiInventoryContainerDetails.h -- the details (list) view of an inventory container: a UITable over a SwgCuiInventoryContainerDetailsTableModel.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_INVENTORY_SWGCUIINVENTORYCONTAINERDETAILS_H
#define SWG_CLIENT_SWGUSERINTERFACE_INVENTORY_SWGCUIINVENTORYCONTAINERDETAILS_H

#include "CuiMediator.h"
#include "SwgCuiInventoryContainer.h"
#include "SwgCuiInventoryContainerDetailsTableModel.h"
#include "UIEventCallback.h"
#include "UITableModel.h"

#include <string>

class Callback;
class ClientObject;
class CuiIconViewer;
class UITable;
namespace MessageDispatch { class Callback; }

class SwgCuiInventoryContainerDetails : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;   // "SwgCuiInventoryContainerDetails"

    typedef SwgCuiInventoryContainerDetailsTableModel TableModel;

    explicit SwgCuiInventoryContainerDetails(UIPage &page);

    void setContainerMediator(SwgCuiInventoryContainer *containerMediator);

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnGenericSelectionChanged(UIWidget *context);

    void onListReset(const bool &payload);
    void onSelection(const std::pair<int, ClientObject *> &payload);

    void setType(int type);
    int getType() const { return m_tableModel->getType(); }
    void onIconCallback();

    void setSortOnColumnState(int column, UITableModel::SortDirection direction);
    bool getSortOnColumnState(int &column, UITableModel::SortDirection &direction);
    int getDefaultSortColumn() const;

    // test / diagnostics access
    UITable *getTable() const { return m_table; }
    TableModel *getTableModel() const { return m_tableModel; }
    SwgCuiInventoryContainer *getContainerMediator() const { return m_containerMediator; }
    bool isUpdatingSelection() const { return m_updatingSelection; }
    long getOriginalRowHeight() const { return m_originalRowHeight; }

protected:
    virtual void performActivate();
    virtual void performDeactivate();
    virtual ~SwgCuiInventoryContainerDetails();

private:
    SwgCuiInventoryContainerDetails();
    SwgCuiInventoryContainerDetails(const SwgCuiInventoryContainerDetails &);
    SwgCuiInventoryContainerDetails &operator=(const SwgCuiInventoryContainerDetails &);

    ClientObject *findDropDestination(CuiIconViewer *viewer, std::string &slotName);
    void applyStates();
    void applySelection(bool visual);
    void updateSelection();

    UITable *m_table;                                                                         // +88 "table"
    TableModel *m_tableModel;                                                                 // +8C
    SwgCuiInventoryContainer *m_containerMediator;                                            // +90
    MessageDispatch::Callback *m_callback;                                                    // +94
    bool m_updatingSelection;                                                                 // +98
    long m_originalRowHeight;                                                                 // +9C
    class IconCallback;                                                                       // SwgCuiInventoryContainerDetailsNamespace::MyIconCallback (CallbackReceiver)
    IconCallback *m_iconCallback;                                                             // +A0
};

#endif
