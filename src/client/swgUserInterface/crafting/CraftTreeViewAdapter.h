// CraftTreeViewAdapter.h -- the CraftTreeView face (CraftingHost.h) of the real UITreeView (src/client/uiData, reconstructed).
// The crafting draft page and the survey window reach their tree widget through the face; the widget class cannot implement it (the UI library does not know the crafting
// package), so the page wraps the widget it found in this adapter.  Every method is a direct call of the UITreeView member the original calls (addresses in CraftingHost.h).
// UITreeViewFace<Base> adds the CraftTreeView methods to any face class derived from CraftTreeView (the survey's ResourceTreeFace adds clearData / removeRowSelection).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CRAFTING_CRAFTTREEVIEWADAPTER_H
#define SWG_CLIENT_SWGUSERINTERFACE_CRAFTING_CRAFTTREEVIEWADAPTER_H

#include "CraftingHost.h"
#include "UITreeView.h"
#include "UITreeView_DataNode.h"

template <class Base> class UITreeViewFace : public Base
{
public:
    explicit UITreeViewFace(UITreeView &tree) : m_tree(tree) {}

    virtual UIDataSourceContainer *getDataSourceContainer() { return m_tree.GetDataSourceContainer(); }                                        // +0x120
    virtual void setDataSourceContainer(UIDataSourceContainer *container, bool rebuild) { m_tree.SetDataSourceContainer(container, rebuild); }
    virtual void setAllRowsExpanded(bool expanded) { m_tree.SetAllRowsExpanded(expanded); }
    virtual bool findDataNodeByDataSource(const UIDataSourceContainer &dsc, int &row) { return m_tree.FindDataNodeByDataSource(dsc, row) != nullptr; }
    virtual void selectRow(int row) { m_tree.SelectRow(row); }
    virtual int getLastSelectedRow() { return static_cast<int>(m_tree.GetLastSelectedRow()); }
    virtual void scrollToRow(int row) { m_tree.ScrollToRow(row); }
    virtual const UIDataSourceContainer *getDataSourceContainerAtRow(int row) { return m_tree.GetDataSourceContainerAtRow(row); }
    // true when a row was hit and it has a data node; `selectable` is the node's flag (+0x28)
    virtual bool getRowFromPoint(const UIPoint &point, int &row, bool &selectable)
    {
        long hitRow = -1;
        UITreeView::DataNode *node = nullptr;
        const bool hit = m_tree.GetRowFromPoint(point, hitRow, &node);
        row = static_cast<int>(hitRow);
        selectable = node ? node->selectable : false;
        return hit && node != nullptr;
    }

protected:
    UITreeView &m_tree;
};

// the draft page's face
class CraftUITreeViewFace : public UITreeViewFace<CraftTreeView>
{
public:
    explicit CraftUITreeViewFace(UITreeView &tree) : UITreeViewFace<CraftTreeView>(tree) {}
};

#endif
