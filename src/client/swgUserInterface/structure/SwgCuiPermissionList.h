// SwgCuiPermissionList.h -- the structure permission list window (admin / entry / ban / hopper lists of a building or installation; page "/PDA.PermissionList"): the members
// of the list, "Add" (with a combo box of the people nearby), "Remove" of the selected member and "Close".  The server opens it with PermissionListCreateMessage; add and
// remove send the "permissionListModify" command "<name> <list name> add|remove" and close the window.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_STRUCTURE_SWGCUIPERMISSIONLIST_H
#define SWG_CLIENT_SWGUSERINTERFACE_STRUCTURE_SWGCUIPERMISSIONLIST_H

#include "CuiMediator.h"
#include "Receiver.h"
#include "Unicode.h"
#include "UIEventCallback.h"
#include "UINotification.h"

#include <vector>

class PermissionListCreateMessage;
class UIButton;
class UIComboBox;
class UIList;
class UIPage;
class UIText;

class SwgCuiPermissionList : public CuiMediator, public UIEventCallback, public UINotification, public MessageDispatch::Receiver
{
public:
    static const char *const PagePath;          // "/PDA.PermissionList"
    static const char *const CommandName;       // "permissionListModify"

    static SwgCuiPermissionList *createInto(UIPage &parent);

    explicit SwgCuiPermissionList(UIPage &page);

    virtual bool close();                                               // slot 2: deactivate, true
    virtual void OnButtonPressed(UIWidget *context);                    // UIEventCallback slot 11
    virtual void OnGenericSelectionChanged(UIWidget *context);          // UIEventCallback slot 27
    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, Code notificationCode);   // UINotification slot 0: empty
    virtual void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);  // Receiver slot 1: empty

    void setData(const PermissionListCreateMessage &msg);

    // The parameter text of the permissionListModify command: "<name> <list name> <add|remove>"
    static Unicode::String makeModifyParameters(const Unicode::String &name, const Unicode::String &listName, const char *action);

    // ---- private in the original; public for the tests ----------------------------------------------------------------------------------------------------
    const Unicode::String &getCurrentName() const { return m_currentName; }
    const Unicode::String &getListName() const { return m_listName; }
    const std::vector<Unicode::String> &getNearbyPeople() const { return m_nearbyPeople; }
    UIText *getTitleText() const { return m_titleText; }
    UIList *getMemberList() const { return m_memberList; }
    UIButton *getAddButton() const { return m_addButton; }
    UIButton *getRemoveButton() const { return m_removeButton; }
    UIButton *getCloseButton() const { return m_closeButton; }
    UIPage *getAddPage() const { return m_addPage; }
    UIButton *getAddOk() const { return m_addOk; }
    UIButton *getAddCancel() const { return m_addCancel; }
    UIComboBox *getAddCombo() const { return m_addCombo; }

protected:
    virtual ~SwgCuiPermissionList();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiPermissionList(const SwgCuiPermissionList &);
    SwgCuiPermissionList &operator=(const SwgCuiPermissionList &);

    UIText *m_titleText;                        // +0x98
    UIList *m_memberList;                       // +0x9c
    Unicode::String m_currentName;              // +0xa0
    Unicode::String m_listName;                 // +0xac
    UIButton *m_addButton;                      // +0xb8
    UIButton *m_removeButton;                   // +0xbc
    UIButton *m_closeButton;                    // +0xc0
    UIPage *m_addPage;                          // +0xc4
    UIButton *m_addOk;                          // +0xc8
    UIButton *m_addCancel;                      // +0xcc
    UIComboBox *m_addCombo;                     // +0xd0
    std::vector<Unicode::String> m_nearbyPeople;   // +0xd4
};

#endif
