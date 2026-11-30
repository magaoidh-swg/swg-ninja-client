// SwgCuiSceneSelection.h -- the single-player scene list: a listbox of terrains with a screenshot and a description, "Ok" enters the chosen terrain, "Create" goes to
// the avatar creation, "Cancel" back to the login page.  Reached from the login page's Local button.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 OkButton | +0x8c CancelButton | +0x90 DescriptionText | +0x94 PlaceholderImage | +0x98 SelectionListbox |
//   +0x9c textbox (the chosen terrain file) | +0xa0 buttonCreate.
// The listbox (UIListbox, type 0x18) is not reconstructed yet: the selected item's "SelectedItem.screenshot" / "SelectedItem.Description" / "SelectedItem.filename"
// are properties the listbox answers through UIBaseObject::GetProperty (a stand-in widget does the same in the tests); the selection index goes through the host.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUISCENESELECTION_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUISCENESELECTION_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

#include <string>

class UIButton;
class UIImage;
class UIPage;
class UIText;
class UITextbox;

class SwgCuiSceneSelection : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiSceneSelection(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    // the listbox changed its selection: the preview follows
    virtual void OnListboxSelectionChanged(UIWidget *context) { if (context == m_listbox) updateSelection(); }
    void updateSelection();                                            // screenshot, description and file name of the selected scene
    // checks the file name in the text box, shows "Please Wait.  Loading Scene...", asks the host to start the GroundScene; false when it cannot
    bool loadScene(const std::string &avatarTemplate);

    UIButton *getOkButton() const { return m_okButton; }
    UIButton *getCancelButton() const { return m_cancelButton; }
    UIButton *getCreateButton() const { return m_createButton; }
    UIText *getDescriptionText() const { return m_descriptionText; }
    UIImage *getPlaceholderImage() const { return m_placeholderImage; }
    UIWidget *getListbox() const { return m_listbox; }
    UITextbox *getTextbox() const { return m_textbox; }

protected:
    virtual ~SwgCuiSceneSelection();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiSceneSelection();
    SwgCuiSceneSelection(const SwgCuiSceneSelection &);
    SwgCuiSceneSelection &operator=(const SwgCuiSceneSelection &);

    UIButton *m_okButton;                                              // +0x88  "OkButton"
    UIButton *m_cancelButton;                                          // +0x8c  "CancelButton"
    UIText *m_descriptionText;                                         // +0x90  "DescriptionText"
    UIImage *m_placeholderImage;                                       // +0x94  "PlaceholderImage"
    UIWidget *m_listbox;                                               // +0x98  "SelectionListbox"
    UITextbox *m_textbox;                                              // +0x9c  "textbox"
    UIButton *m_createButton;                                          // +0xa0  "buttonCreate"
};

#endif
