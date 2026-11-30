// SwgCuiAuctionHost.cpp -- the logging defaults of SwgCuiAuctionHost; see SwgCuiAuctionHost.h.
#include "SwgCuiAuctionHost.h"

#include "SwgCuiAuctionDetails.h"
#include "SwgCuiAuctionListPane.h"
#include "SwgCuiAuctionTypeTreeBuilder.h"
#include "UIBaseObject.h"
#include "UIDataSourceContainer.h"
#include "UILowerString.h"
#include "UIPage.h"
#include "UITreeView.h"

#include <cstdio>
#include <set>
#include <vector>

namespace
{
    SwgCuiAuctionHost *s_host = nullptr;
}

void SwgCuiAuctionHost::unimplemented(const char *what)
{
    static std::set<std::string> reported;
    if (reported.insert(what ? what : "").second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what ? what : "");
}

void SwgCuiAuctionHost::setHost(SwgCuiAuctionHost *host) { s_host = host; }

SwgCuiAuctionHost &SwgCuiAuctionHost::get()
{
    static SwgCuiAuctionHost defaultHost;
    return s_host ? *s_host : defaultHost;
}

bool SwgCuiAuctionHost::getRangeForMenuType(int, float &) { unimplemented("SwgCuiAuctionHost::getRangeForMenuType (RadialMenuManager)"); return false; }
bool SwgCuiAuctionHost::getPlayerNetworkId(NetworkId &) { unimplemented("SwgCuiAuctionHost::getPlayerNetworkId (Game::getPlayer)"); return false; }
bool SwgCuiAuctionHost::getPlayerPosition(float &, float &, float &) { unimplemented("SwgCuiAuctionHost::getPlayerPosition (Game::getPlayer)"); return false; }
std::string SwgCuiAuctionHost::getNonInstanceSceneId() { unimplemented("SwgCuiAuctionHost::getNonInstanceSceneId"); return std::string(); }
Unicode::String SwgCuiAuctionHost::getGameObjectTypeLocalizedName(int) { unimplemented("SwgCuiAuctionHost::getGameObjectTypeLocalizedName (GameObjectTypes::getLocalizedName)"); return Unicode::String(); }
int SwgCuiAuctionHost::getElapsedSeconds() { unimplemented("SwgCuiAuctionHost::getElapsedSeconds (Game elapsed time)"); return 0; }
SwgCuiAuctionPaneLink *SwgCuiAuctionHost::createListPane(const char *name, UIPage &page, int type, SwgCuiAuctionListBase &base, bool disableBuyInDetails)
{
    return SwgCuiAuctionListPane::createLink(name, page, type, base, disableBuyInDetails);
}
bool SwgCuiAuctionHost::getPlayerMoney(int &cash, int &bank)
{
    unimplemented("SwgCuiAuctionHost::getPlayerMoney (the cash / bank balance of the player object)");
    cash = 0;
    bank = 0;
    return false;
}

void SwgCuiAuctionHost::populateMergedAttributes(ClientObject *, const ObjectAttributeManager::AttributeVector &serverList, ObjectAttributeManager::AttributeVector &merged)
{
    unimplemented("SwgCuiAuctionHost::populateMergedAttributes (ObjectAttributeManager::populateMergedAttributes)");
    merged = serverList;
}

ClientObject *SwgCuiAuctionHost::getPlayerInventory() { unimplemented("SwgCuiAuctionHost::getPlayerInventory (CuiInventoryManager::getPlayerInventory)"); return nullptr; }
ClientObject *SwgCuiAuctionHost::getPlayerDatapad() { unimplemented("SwgCuiAuctionHost::getPlayerDatapad (CuiInventoryManager::getPlayerDatapad)"); return nullptr; }
bool SwgCuiAuctionHost::hasPlayerCreature() { unimplemented("SwgCuiAuctionHost::hasPlayerCreature (Game::getPlayerCreature)"); return false; }
bool SwgCuiAuctionHost::playerHasCommand(const std::string &) { unimplemented("SwgCuiAuctionHost::playerHasCommand (CreatureObject::getCommands)"); return false; }

// the "treeTypes" widget of the filter page as a SwgCuiAuctionTypeTree (the real UITreeView).  The lookup is the mediator's optional typed CodeData request
// the page's "CodeData" object names the widget by path.
namespace
{
    const UILowerString &propertyItemGot() { static const UILowerString s_property("ItemGot"); return s_property; }
    const UILowerString &propertyItemTemplateCrc() { static const UILowerString s_property("ItemTemplateCrc"); return s_property; }

    class UITreeViewTypeTree : public SwgCuiAuctionTypeTree
    {
    public:
        explicit UITreeViewTypeTree(UITreeView &tree) : m_tree(tree) {}

        virtual UIBaseObject *getWidgetObject() { return &m_tree; }
        virtual int getSelectedRow() { return static_cast<int>(m_tree.GetLastSelectedRow()); }
        virtual const void *getRowToken(int row) { return m_tree.GetDataSourceContainerAtRow(row); }
        virtual bool getRowProperty(int row, bool templateCrc, int &value)
        {
            UIDataSourceContainer *const node = m_tree.GetDataSourceContainerAtRow(row);
            return node && node->GetPropertyInteger(templateCrc ? propertyItemTemplateCrc() : propertyItemGot(), value);
        }
        // the container is detached from the tree, emptied and refilled, then handed back
        virtual void rebuild(bool includeAllNode)
        {
            UIDataSourceContainer *const container = m_tree.GetDataSourceContainer();
            if (!container)
                return;
            container->Attach(nullptr);
            m_tree.SetDataSourceContainer(nullptr, true);
            container->Clear();
            SwgCuiAuctionTypeTreeBuilder::buildTree(*container, includeAllNode);
            m_tree.SetDataSourceContainer(container, true);
            container->Detach(nullptr);
        }
        // the depth first search for the first node whose ItemGot is `itemGot`, then FindDataNodeByDataSource / SelectRow / ScrollToRow
        virtual bool selectNodeByType(int itemGot)
        {
            UIDataSourceContainer *const root = m_tree.GetDataSourceContainer();
            if (!root)
                return false;
            std::vector<UIDataSourceContainer *> stack;
            stack.push_back(root);
            while (!stack.empty())
            {
                UIDataSourceContainer *const node = stack.back();
                stack.pop_back();
                int got = 0;
                if (node->GetPropertyInteger(propertyItemGot(), got) && got == itemGot)
                {
                    int row = 0;
                    if (m_tree.FindDataNodeByDataSource(*node, row))
                    {
                        m_tree.SelectRow(row);
                        m_tree.ScrollToRow(row);
                    }
                    return true;
                }
                const UIDataSourceContainer::DataSourceBaseList &children = node->GetDataSourceBaseList();
                for (UIDataSourceContainer::DataSourceBaseList::const_iterator it = children.begin(); it != children.end(); ++it)
                    if (*it && (*it)->IsA(TUIDataSourceContainer))
                        stack.push_back(static_cast<UIDataSourceContainer *>(*it));
            }
            return false;
        }
        virtual void selectRow(int row) { m_tree.SelectRow(row); }

    private:
        UITreeView &m_tree;
    };
}

SwgCuiAuctionTypeTree *SwgCuiAuctionHost::createTypeTree(UIPage &page)
{
    UIBaseObject *const data = page.GetObjectFromPath("CodeData", TUIData);
    if (!data)
        return nullptr;
    UINarrowString path;
    if (!data->GetPropertyNarrow(UILowerString("treeTypes"), path))
        return nullptr;
    UIBaseObject *const widget = page.GetObjectFromPath(path.c_str());
    if (!widget || !widget->IsA(TUITreeView))
        return nullptr;
    return new UITreeViewTypeTree(*static_cast<UITreeView *>(widget));
}
std::vector<int> SwgCuiAuctionHost::getGameObjectTypeKeys() { unimplemented("SwgCuiAuctionHost::getGameObjectTypeKeys (GameObjectTypes name map)"); return std::vector<int>(); }
std::string SwgCuiAuctionHost::getGameObjectTypeName(int) { unimplemented("SwgCuiAuctionHost::getGameObjectTypeName (GameObjectTypes::getName)"); return std::string(); }
// SwgCuiAuctionListPane::showDetails hands the "WS_AuctionDetails" mediator straight to SwgCuiAuctionDetails::setBuyButtonEnabled (package).
// The original casts statically; the dynamic_cast only guards a workspace that holds some other mediator under that name.
void SwgCuiAuctionHost::setDetailsBuyEnabled(CuiMediator &details, bool enabled)
{
    if (SwgCuiAuctionDetails *const window = dynamic_cast<SwgCuiAuctionDetails *>(&details))
        window->setBuyButtonEnabled(enabled);
    else
        unimplemented("SwgCuiAuctionHost::setDetailsBuyEnabled: the details mediator is not a SwgCuiAuctionDetails");
}
void SwgCuiAuctionHost::requestWaypoint(const Unicode::String &, const std::string &, float, float, float) { unimplemented("SwgCuiAuctionHost::requestWaypoint (ClientWaypointObject::requestWaypoint)"); }
