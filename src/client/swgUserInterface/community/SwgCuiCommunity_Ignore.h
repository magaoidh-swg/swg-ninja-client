// SwgCuiCommunity_Ignore.h -- the "Ignore" page of the community window: the player's ignore list with a name box to add and a button to remove the selected names.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_SWGCUICOMMUNITY_IGNORE_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMMUNITY_SWGCUICOMMUNITY_IGNORE_H

#include "CommunityManager.h"
#include "SwgCuiCommunity.h"

class UIButton;
class UIList;
class UITextbox;
namespace MessageDispatch { class Callback; }

class SwgCuiCommunity::Ignore : public CuiMediator, public UIEventCallback
{
public:
    Ignore(UIPage &page, const SwgCuiCommunity &communityMediator);

    virtual void OnButtonPressed(UIWidget *context);
    virtual bool OnMessage(UIWidget *context, const UIMessage &message);

    void onIgnoreListChanged(const CommunityManager::Messages::IgnoreListChanged::Status &status);   // buildIgnoreList

    // ---- private in the original; public for the tests ---------------------------------------------------------------------------------------------------
    void removeSelectedItems();
    void addIgnoreName() const;
    void buildIgnoreList();
    bool isIgnoreListPopulated() const { return m_ignoreListPopulated; }
    UIButton *getRemoveButton() const { return m_removeButton; }
    UIButton *getAddButton() const { return m_addButton; }
    UITextbox *getNameTextBox() const { return m_nameTextBox; }
    UIList *getIgnoreList() const { return m_ignoreList; }

protected:
    virtual ~Ignore();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    Ignore(const Ignore &);
    Ignore &operator=(const Ignore &);

    const SwgCuiCommunity &m_communityMediator;                                            // +0x88
    UIButton *m_removeButton;                                                              // +0x8c "buttonRemove"
    UIButton *m_addButton;                                                                 // +0x90 "buttonAdd"
    UITextbox *m_nameTextBox;                                                              // +0x94 "textboxName"
    UIList *m_ignoreList;                                                                  // +0x98 "listIgnore"
    MessageDispatch::Callback *m_callBack;                                                 // +0x9c
    bool m_ignoreListPopulated;                                                            // +0xa0
};

#endif
