// SwgCuiChatRoomsHost.h -- the seams of the chat room screens (SwgCuiChatRooms, ...Create, ...Who, ...Ban, ...Invite, SwgCuiChatWindow::TabEditor) to the
// UITreeView widget (the room tree of SwgCuiChatRooms) and to CuiActionManager::performAction, which this library does not link.  The default host drives a real
// UITreeView; for any other widget, and for performAction, it logs "UNIMPLEMENTED: ..." once per call site and does nothing / answers a neutral value.
// SwgCuiChatScreensSetup::installBindings installs a host that knows the real services.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATROOMSHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_SCREENS_SWGCUICHATROOMSHOST_H

#include "Unicode.h"

#include <string>

class UIBaseObject;
class UIDataSourceContainer;
class UIWidget;

class SwgCuiChatRoomsHost
{
public:
    virtual ~SwgCuiChatRoomsHost() {}

    // ---- UITreeView ---------------------------------------------------------------------------------------------------------------------------------
    virtual UIDataSourceContainer *treeGetContainer(UIWidget &tree);                                    // *(tree + 0x120)
    virtual void treeSetContainer(UIWidget &tree, UIDataSourceContainer *container, bool rebuild);
    virtual int treeGetSelectedRow(UIWidget &tree);
    virtual UIBaseObject *treeGetNodeAt(UIWidget &tree, int row);

    // ---- CuiActionManager ---------------------------------------------------------------------------------------------------------------------------
    virtual bool performAction(const std::string &action, const Unicode::String &parameter);

    static SwgCuiChatRoomsHost &get();
    static void set(SwgCuiChatRoomsHost *host);           // null restores the default host
};

#endif
