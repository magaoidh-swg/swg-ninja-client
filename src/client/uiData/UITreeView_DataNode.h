// UITreeView_DataNode.h -- one cached row of a UITreeView: the text / look read from a UIDataSourceContainer node, the expansion state and the child nodes.
#ifndef SWG_CLIENT_UIDATA_UITREEVIEW_DATANODE_H
#define SWG_CLIENT_UIDATA_UITREEVIEW_DATANODE_H

#include "UITreeView.h"

#include <list>
#include <vector>

class UIImageStyle;
class UIBaseObject;

class UITreeView::DataNode
{
public:
    typedef std::vector<DataNode *> DataVector;

    UIString text;
    bool expanded;
    bool underline;
    UIImageStyle *icon;
    DataNode *parent;
    DataVector children;
    int colorIndex;
    bool selectable;

    DataNode(UIBaseObject *data, DataNode *theParent);
    ~DataNode();

    int countAllChildren() const;
    int countAllVisibleChildren() const;
    int countDepth() const;
    void saveStateRecursive();
    const UIBaseObject *getDataObject() const { return dataObject; }

    // depth-first walk of the tree: with visibleOnly the children of collapsed nodes are skipped (but counted in the row indices)
    class Iterator
    {
    public:
        Iterator(DataNode *start, bool visibleOnly);

        void skip();
        DataNode *next();
        int getIndex() const { return m_index; }
        DataNode *advance(int count);

    private:
        std::list<DataNode *> m_nodes;
        bool m_visibleOnly;
        int m_index;
        int m_nextIndex;
    };

private:
    UIBaseObject *dataObject;

    DataNode(const DataNode &);
    DataNode &operator=(const DataNode &);
};

#endif
