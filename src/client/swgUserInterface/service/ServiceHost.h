// ServiceHost.h -- what the help screens of this library (the service window, the ticket submission window, the harassment report / message and the holocron) need from
// neighbours that are not reconstructed yet or that sit in libraries these screens cannot link (the game, the network, the action manager, the tree widget).
//
// Every method has a default that calls the reconstructed neighbour where there is one (the customer service manager's Host) and logs UNIMPLEMENTED once
// otherwise; the executable (or a test) installs a host with SwgCuiServiceHost::setHost.  The original function behind every method is named.
//   * CuiActionManager::performAction: the screens start each other and the bug report through named actions ("bugReport", "service", "harassmentMessage", ...)
//   * CuiMessageQueueManager::executeCommandByString for the command buttons of the holocron pages
//   * the player's name (Game::getPlayer -> ClientObject -> getLocalizedName), GameNetwork::send and the chat line -- these three
//     forward to the CustomerServiceManager::Host (package) unless a host of this package overrides them
//   * the tree widget of the holocron (UITreeView, widget type 0x25): no package reconstructs it, so the holocron talks to it through
//     SwgCuiServiceTreeView.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SERVICE_SERVICEHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_SERVICE_SERVICEHOST_H

#include "Unicode.h"

#include <string>

class CuiMessageBox;
class GameNetworkMessage;
class NetworkId;
class StringId;
struct CuiStringVariablesData;
class UIBaseObject;
class UIDataSourceBase;
class UIDataSourceContainer;
class UIWidget;

// the "treeTopics" widget of the holocron (a UITreeView over a UIDataSourceContainer whose rows show the "LocalText" property of their nodes)
class SwgCuiServiceTreeView
{
public:
    virtual ~SwgCuiServiceTreeView() {}
    virtual UIWidget *getWidget() = 0;                                   // the widget itself (AddCallback / RemoveCallback / registerMediatorObject work on it)
    virtual UIDataSourceContainer *getContainer() = 0;                   // tree +0x120
    virtual void clear() = 0;                                            // the container is cleared (vtable slot 29) and the row selection state dropped
    virtual void setContainer(UIDataSourceContainer *container, bool update) = 0;
    virtual int getSelectedRow() = 0;                                    // 1 without a selection
    virtual UIDataSourceBase *getNodeAtRow(int row) = 0;                 // null for a row outside the tree
    // the row node of a data node and its row index; null (and row 0) when the node is not displayed
    virtual void *findRowNode(const UIDataSourceBase *data, int &row) = 0;
    virtual void expandToNode(void *rowNode) = 0;                        // opens every ancestor of the row node
    virtual void selectRow(int row) = 0;
    virtual void scrollToRow(int row) = 0;
};

class SwgCuiServiceHost
{
public:
    virtual ~SwgCuiServiceHost() {}

    static SwgCuiServiceHost &get();
    static void setHost(SwgCuiServiceHost *host);
    static void unimplemented(const char *what);

    virtual void performAction(const std::string &action, const Unicode::String &params);   // CuiActionManager::performAction
    virtual bool executeCommandByString(const std::string &command, bool convertPlus);       // CuiMessageQueueManager::executeCommandByString
    virtual bool getPlayerName(Unicode::String &name);                                       // Game::getPlayer -> ClientObject::getLocalizedName
    virtual void sendNetworkMessage(const GameNetworkMessage &message, bool reliable);       // GameNetwork::send
    virtual void sendPrelocalizedChat(const Unicode::String &text);                          // the chat line
    // CuiStringVariablesManager::process: the localized string with the %-variables of `variables` expanded
    virtual Unicode::String process(const StringId &stringId, const CuiStringVariablesData &variables);
    // CuiMessageBox::createInfoBox / createYesNoBox, modal, without a callback function; null when there is no "/MsgBox" page
    virtual CuiMessageBox *createInfoBox(const Unicode::String &text);
    virtual CuiMessageBox *createYesNoBox(const Unicode::String &text);
    // ClientCommandQueue::enqueueCommand(name, target, params)
    virtual void enqueueCommand(const std::string &commandName, const NetworkId &target, const Unicode::String &params);
    virtual long getSystemSeconds();                                                         // CuiUtils::GetSystemSeconds
    // ConfigFile::getKeyString(section, key, default); the default host reads the process-wide config file of the shared residual library
    virtual std::string getConfigString(const char *section, const char *key, const char *defaultValue);
    // the wrapper of the "treeTopics" widget; null when the widget cannot be driven (no tree widget in this build)
    virtual SwgCuiServiceTreeView *createTreeView(UIBaseObject &widget);
};

#endif
