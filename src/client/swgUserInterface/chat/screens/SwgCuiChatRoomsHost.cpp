// SwgCuiChatRoomsHost.cpp -- see SwgCuiChatRoomsHost.h.
#include "SwgCuiChatRoomsHost.h"

#include "CuiChatExternals.h"
#include "UIDataSourceContainer.h"
#include "UITreeView.h"
#include "UIWidget.h"

namespace
{
    SwgCuiChatRoomsHost s_defaultHost;
    SwgCuiChatRoomsHost *s_host = nullptr;

    // the UITreeView behind the room tree widget; null for any other widget
    UITreeView *asTree(UIWidget &widget) { return widget.IsA(TUITreeView) ? static_cast<UITreeView *>(&widget) : nullptr; }
}

UIDataSourceContainer *SwgCuiChatRoomsHost::treeGetContainer(UIWidget &tree)
{
    UITreeView *const treeView = asTree(tree);
    if (!treeView)
    {
        CuiChatExternals::unimplemented("SwgCuiChatRooms: UITreeView data source container (the widget is not a UITreeView)");
        return nullptr;
    }
    return treeView->GetDataSourceContainer();
}

void SwgCuiChatRoomsHost::treeSetContainer(UIWidget &tree, UIDataSourceContainer *container, bool rebuild)
{
    if (UITreeView *const treeView = asTree(tree))
        treeView->SetDataSourceContainer(container, rebuild);
    else
        CuiChatExternals::unimplemented("SwgCuiChatRooms: UITreeView::SetDataSourceContainer (the widget is not a UITreeView)");
}

int SwgCuiChatRoomsHost::treeGetSelectedRow(UIWidget &tree)
{
    UITreeView *const treeView = asTree(tree);
    if (!treeView)
    {
        CuiChatExternals::unimplemented("SwgCuiChatRooms: UITreeView::GetLastSelectedRow (the widget is not a UITreeView)");
        return -1;
    }
    return static_cast<int>(treeView->GetLastSelectedRow());
}

UIBaseObject *SwgCuiChatRoomsHost::treeGetNodeAt(UIWidget &tree, int row)
{
    UITreeView *const treeView = asTree(tree);
    if (!treeView)
    {
        CuiChatExternals::unimplemented("SwgCuiChatRooms: UITreeView::GetDataSourceContainerAtRow (the widget is not a UITreeView)");
        return nullptr;
    }
    return treeView->GetDataSourceContainerAtRow(row);
}

bool SwgCuiChatRoomsHost::performAction(const std::string &, const Unicode::String &)
{
    CuiChatExternals::unimplemented("SwgCuiChatRooms / Who / TabEditor: CuiActionManager::performAction");
    return false;
}

SwgCuiChatRoomsHost &SwgCuiChatRoomsHost::get() { return s_host ? *s_host : s_defaultHost; }
void SwgCuiChatRoomsHost::set(SwgCuiChatRoomsHost *host) { s_host = host; }
