// SwgCuiAvatarSummary.h -- the last screen of character creation: the creature in the 3D viewer, its attributes and starting skills (tabs), a first / last name entry
// with a random name button, the biography text and the "newbie tutorial" check box.  Back returns to the profession screen, Next sends ClientCreateCharacter.
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 buttonBack | +0x8c buttonNext | +0x90 buttonRandomName | +0x94 textboxName | +0x98 textboxSurname | +0x9c textBio
//   | +0xa0 viewer | +0xa4 CuiCreatureAttributes * | +0xa8 CuiCreatureSkillsList * | +0xac MessageDispatch::Callback * | +0xb0 pending creation finished | +0xb1 name modified
//   | +0xb4 vector<std::string> * (the templates with only one name) | +0xb8 aborted | +0xbc UITabbedPane * tabs | +0xc0 UICheckbox * checkNewbieTutorial.
//   (This reconstruction keeps the member ORDER, not the binary layout.)
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUIAVATARSUMMARY_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUIAVATARSUMMARY_H

#include "CuiMediator.h"
#include "UIEventCallback.h"
#include "Unicode.h"

#include <memory>
#include <string>
#include <vector>

class UIButton;
class UICheckbox;
class UIPage;
class UITabbedPane;
class UIText;
class UITextbox;
namespace MessageDispatch
{
    class Callback;
}

class SwgCuiAvatarSummary : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiAvatarSummary(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void update(float deltaTimeSecs);

    void onCreationFinished(bool b);
    void onRandomNameChanged(const Unicode::String &name);
    void onCreationAborted(bool b);

    // splits `str` at white space into at most two tokens; returns the number of tokens found (0, 1 or 2)
    static int cutString(const Unicode::String &str, Unicode::String &one, Unicode::String &two);

    // views for the tests
    UIButton *getButtonBack() const { return m_buttonBack; }
    UIButton *getButtonNext() const { return m_buttonNext; }
    UIButton *getButtonRandomName() const { return m_buttonRandomName; }
    UITextbox *getTextboxName() const { return m_textboxName; }
    UITextbox *getTextboxSurname() const { return m_textboxSurname; }
    UIText *getTextBio() const { return m_textBio; }
    UICheckbox *getCheckNewbieTutorial() const { return m_checkNewbieTutorial; }
    UITabbedPane *getTabs() const { return m_tabs; }
    UIWidget *getViewer() const { return m_viewer; }
    const std::vector<std::string> &getOneNameTemplates() const { return m_oneNameTemplates; }
    bool isPendingCreationFinished() const { return m_pendingCreationFinished; }
    bool isNameModified() const { return m_nameModified; }
    bool isAborted() const { return m_aborted; }
    void setNameModified(bool b) { m_nameModified = b; }

protected:
    virtual ~SwgCuiAvatarSummary();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiAvatarSummary();
    SwgCuiAvatarSummary(const SwgCuiAvatarSummary &);
    SwgCuiAvatarSummary &operator=(const SwgCuiAvatarSummary &);

    UIButton *m_buttonBack;                                            // +0x88  "buttonBack"
    UIButton *m_buttonNext;                                            // +0x8c  "buttonNext"
    UIButton *m_buttonRandomName;                                      // +0x90  "buttonRandomName"
    UITextbox *m_textboxName;                                          // +0x94  "textboxName"
    UITextbox *m_textboxSurname;                                       // +0x98  "textboxSurname"
    UIText *m_textBio;                                                 // +0x9c  "textBio"
    UIWidget *m_viewer;                                                // +0xa0  "viewer"
    void *m_attributes;                                                // +0xa4  CuiCreatureAttributes * on the page "pageattributes"
    void *m_skills;                                                    // +0xa8  CuiCreatureSkillsList * on the page "pageskills"
    std::unique_ptr<MessageDispatch::Callback> m_callback;             // +0xac
    bool m_pendingCreationFinished;                                    // +0xb0
    bool m_nameModified;                                               // +0xb1
    std::vector<std::string> m_oneNameTemplates;                       // +0xb4  sorted
    bool m_aborted;                                                    // +0xb8
    UITabbedPane *m_tabs;                                              // +0xbc  "tabs"
    UICheckbox *m_checkNewbieTutorial;                                 // +0xc0  "checkNewbieTutorial"
};

#endif
