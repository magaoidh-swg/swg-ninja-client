// UITreeView_DataNode.cpp -- see UITreeView_DataNode.h.
#include "UITreeView_DataNode.h"

#include "UIImageStyle.h"

// the node registers itself with its parent, then (with a data object) takes a reference and reads the row properties: the text from LocalText (Text when
// that is missing or empty), the flags, the colour index and the icon path
UITreeView::DataNode::DataNode(UIBaseObject *data, DataNode *theParent)
    : text(), expanded(false), underline(false), icon(nullptr), parent(theParent), children(), colorIndex(0), selectable(true), dataObject(data)
{
    if (parent)
        parent->children.push_back(this);

    if (dataObject)
    {
        dataObject->Attach(nullptr);

        if (!dataObject->GetProperty(UITreeView::DataProperties::LocalText, text) || text.empty())
            dataObject->GetProperty(UITreeView::DataProperties::Text, text);

        dataObject->GetPropertyBoolean(UITreeView::DataProperties::Underline, underline);
        dataObject->GetPropertyBoolean(UITreeView::DataProperties::Expanded, expanded);
        dataObject->GetPropertyInteger(UITreeView::DataProperties::ColorIndex, colorIndex);
        dataObject->GetPropertyBoolean(UITreeView::DataProperties::Selectable, selectable);

        UINarrowString iconPath;
        if (dataObject->GetPropertyNarrow(UITreeView::DataProperties::Icon, iconPath))
        {
            if (icon)
                icon->Detach(nullptr);
            icon = static_cast<UIImageStyle *>(dataObject->GetObjectFromPath(iconPath.c_str(), TUIImageStyle));
            if (icon)
                icon->Attach(nullptr);
        }
    }
}

// the children are deleted, the icon and the data object released
UITreeView::DataNode::~DataNode()
{
    if (icon)
        icon->Detach(nullptr);
    icon = nullptr;
    parent = nullptr;
    for (DataVector::iterator it = children.begin(); it != children.end(); ++it)
        delete *it;
    children.clear();
    text.clear();
    if (dataObject)
    {
        dataObject->Detach(nullptr);
        dataObject = nullptr;
    }
}

int UITreeView::DataNode::countAllChildren() const
{
    int count = 0;
    for (DataVector::const_iterator it = children.begin(); it != children.end(); ++it)
        count += 1 + (*it)->countAllChildren();
    return count;
}

// the children of a collapsed node are not counted
int UITreeView::DataNode::countAllVisibleChildren() const
{
    int count = 0;
    for (DataVector::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        ++count;
        if ((*it)->expanded)
            count += (*it)->countAllVisibleChildren();
    }
    return count;
}

int UITreeView::DataNode::countDepth() const { return 1 + (parent ? parent->countDepth() : 0); }

// the expansion state is written back to the data objects (property "Expanded")
void UITreeView::DataNode::saveStateRecursive()
{
    if (dataObject)
        dataObject->SetPropertyBoolean(UITreeView::DataProperties::Expanded, expanded);
    for (DataVector::iterator it = children.begin(); it != children.end(); ++it)
        (*it)->saveStateRecursive();
}

UITreeView::DataNode::Iterator::Iterator(DataNode *start, bool visibleOnly) : m_nodes(), m_visibleOnly(visibleOnly), m_index(-1), m_nextIndex(0)
{
    m_nodes.push_back(start);
}

// steps over the start node without counting it
void UITreeView::DataNode::Iterator::skip()
{
    next();
    --m_nextIndex;
    --m_index;
}

// pre-order; the node's row index is m_index; the children go on the stack in reverse so the first child comes next.  A collapsed node (visibleOnly) leaves its
// whole subtree out but its descendants still take row indices (m_nextIndex jumps over them).
UITreeView::DataNode *UITreeView::DataNode::Iterator::next()
{
    if (m_nodes.empty())
        return nullptr;

    DataNode *const cur = m_nodes.back();
    m_nodes.pop_back();

    m_index = m_nextIndex;
    ++m_nextIndex;

    if (m_visibleOnly && !cur->expanded)
        m_nextIndex += cur->countAllChildren();
    else
    {
        for (DataVector::const_reverse_iterator it = cur->children.rbegin(); it != cur->children.rend(); ++it)
            m_nodes.push_back(*it);
    }
    return cur;
}

// the count-th node after the current one, provided its row index is exactly m_index + count (a gap in the indices - collapsed rows - makes it null)
UITreeView::DataNode *UITreeView::DataNode::Iterator::advance(int count)
{
    if (count <= 0)
        return nullptr;

    const int targetIndex = m_index + count;
    DataNode *node = next();
    int lastIndex = m_index;
    for (int i = 1; i < count; ++i)
    {
        if (!node)
            return nullptr;
        node = next();
        if (node)
            lastIndex = m_index;
    }
    if (node && lastIndex == targetIndex)
        return node;
    return nullptr;
}
