// ServiceHost.cpp -- see ServiceHost.h.
#include "ServiceHost.h"

#include "CuiMediatorHost.h"
#include "CuiStringVariablesData.h"
#include "CuiStringVariablesManager.h"
#include "BoundConfigFile.h"
#include "ClientCommandQueue.h"
#include "CuiMessageBox.h"
#include "CustomerServiceManager.h"
#include "UIDataSourceContainer.h"
#include "UITreeView.h"
#include "UITreeView_DataNode.h"
#include "UIWidget.h"

#include <ctime>

namespace
{
    SwgCuiServiceHost *s_host = nullptr;

    SwgCuiServiceHost &defaultHost()
    {
        static SwgCuiServiceHost host;
        return host;
    }
}

void SwgCuiServiceHost::unimplemented(const char *what) { CuiMediatorHost::reportUnimplemented(what ? what : ""); }

void SwgCuiServiceHost::setHost(SwgCuiServiceHost *host) { s_host = host; }

SwgCuiServiceHost &SwgCuiServiceHost::get() { return s_host ? *s_host : defaultHost(); }

void SwgCuiServiceHost::performAction(const std::string &action, const Unicode::String &)
{
    unimplemented((std::string("CuiActionManager::performAction \"") + action + "\"").c_str());
}

bool SwgCuiServiceHost::executeCommandByString(const std::string &command, bool)
{
    unimplemented((std::string("CuiMessageQueueManager::executeCommandByString \"") + command + "\"").c_str());
    return false;
}

bool SwgCuiServiceHost::getPlayerName(Unicode::String &name)
{
    CustomerServiceManager::Host *const host = CustomerServiceManager::getHost();
    if (!host)
    {
        unimplemented("SwgCuiServiceHost::getPlayerName (Game::getPlayer + ClientObject::getLocalizedName)");
        return false;
    }
    return host->getClientPlayerName(name);
}

void SwgCuiServiceHost::sendNetworkMessage(const GameNetworkMessage &message, bool reliable)
{
    CustomerServiceManager::Host *const host = CustomerServiceManager::getHost();
    if (!host)
    {
        unimplemented("SwgCuiServiceHost::sendNetworkMessage (GameNetwork::send)");
        return;
    }
    host->sendNetworkMessage(message, reliable);
}

void SwgCuiServiceHost::sendPrelocalizedChat(const Unicode::String &text)
{
    CustomerServiceManager::Host *const host = CustomerServiceManager::getHost();
    if (!host)
    {
        unimplemented("SwgCuiServiceHost::sendPrelocalizedChat");
        return;
    }
    host->sendPrelocalizedChat(text);
}

Unicode::String SwgCuiServiceHost::process(const StringId &stringId, const CuiStringVariablesData &variables)
{
    Unicode::String result;
    CuiStringVariablesManager::process(stringId, variables, result);
    return result;
}

CuiMessageBox *SwgCuiServiceHost::createInfoBox(const Unicode::String &text)
{
    return CuiMessageBox::createInfoBox(text, nullptr, true);
}

CuiMessageBox *SwgCuiServiceHost::createYesNoBox(const Unicode::String &text)
{
    return CuiMessageBox::createYesNoBox(text, nullptr, true);
}

void SwgCuiServiceHost::enqueueCommand(const std::string &commandName, const NetworkId &target, const Unicode::String &params)
{
    ClientCommandQueue::enqueueCommand(commandName, target, params);
}

long SwgCuiServiceHost::getSystemSeconds() { return static_cast<long>(std::time(nullptr)); }   // CuiUtils::GetSystemSeconds is time(0)

std::string SwgCuiServiceHost::getConfigString(const char *section, const char *key, const char *defaultValue)
{
    const char *const value = residual::BoundConfigFile::global().getKeyString(section, key, defaultValue);
    return value ? value : "";
}

// the holocron's "treeTopics" widget as a SwgCuiServiceTreeView (the real UITreeView); null when the widget is something else
namespace
{
    class UITreeViewTopics : public SwgCuiServiceTreeView
    {
    public:
        explicit UITreeViewTopics(UITreeView &tree) : m_tree(tree) {}

        virtual UIWidget *getWidget() { return &m_tree; }
        virtual UIDataSourceContainer *getContainer() { return m_tree.GetDataSourceContainer(); }                         // +0x120
        virtual void clear() { m_tree.ClearData(); }
        virtual void setContainer(UIDataSourceContainer *container, bool update) { m_tree.SetDataSourceContainer(container, update); }
        virtual int getSelectedRow() { return static_cast<int>(m_tree.GetLastSelectedRow()); }
        virtual UIDataSourceBase *getNodeAtRow(int row) { return m_tree.GetDataSourceContainerAtRow(row); }
        virtual void *findRowNode(const UIDataSourceBase *data, int &row)
        {
            row = 0;
            return data ? m_tree.FindDataNodeByDataSource(*data, row) : nullptr;
        }
        virtual void expandToNode(void *rowNode)
        {
            if (rowNode)
                m_tree.ExpandParentNodes(*static_cast<UITreeView::DataNode *>(rowNode));
        }
        virtual void selectRow(int row) { m_tree.SelectRow(row); }
        virtual void scrollToRow(int row) { m_tree.ScrollToRow(row); }

    private:
        UITreeView &m_tree;
    };
}

SwgCuiServiceTreeView *SwgCuiServiceHost::createTreeView(UIBaseObject &widget)
{
    if (!widget.IsA(TUITreeView))
        return nullptr;
    return new UITreeViewTopics(static_cast<UITreeView &>(widget));
}
