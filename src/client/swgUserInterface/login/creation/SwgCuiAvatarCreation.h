// SwgCuiAvatarCreation.h -- the first screen of character creation: the species list with the male / female toggle, a 3D preview of the selected species on a pedestal,
// its name, description and starting skill bonuses, Next (to the appearance screen) and Back (to the avatar / scene selection).
//
// Original layout: CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 buttonNext | +0x8c buttonPrev | +0x90 listSpecies | +0x94 textInfo | +0x98 textName | +0x9c avatar
//   | +0xa0 objectViewer | +0xa4 (never set) | +0xa8 map<string, CreatureObject *> * | +0xac (never set) | +0xb0 buttonGender | +0xb4 isLoading | +0xb8 gender (0 male,
//   1 female) | +0xbc autoConnected | +0xbd purgePoolOnDeactivate.   (This reconstruction keeps the member ORDER, not the binary layout.)
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUIAVATARCREATION_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUIAVATARCREATION_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

#include <map>
#include <string>

class UIButton;
class UIList;
class UIPage;
class UIText;
class UIWidget;

class SwgCuiAvatarCreation : public CuiMediator, public UIEventCallback
{
public:
    enum Gender { G_Male, G_Female };
    typedef std::map<std::string, void *> AvatarMap;        // template name -> CreatureObject *

    explicit SwgCuiAvatarCreation(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);
    virtual void update(float deltaTimeSecs);

    // the "ClientUserInterface" / "testJediCreation" DebugFlags: the screen then creates Jedi characters
    static void setTestJediCreation(bool b);

    // ---- test / host views --------------------------------------------------------------------------------------------------------------------------------------
    UIButton *getButtonNext() const { return m_okButton; }
    UIButton *getButtonPrev() const { return m_cancelButton; }
    UIButton *getButtonGender() const { return m_buttonGender; }
    UIList *getAvatarList() const { return m_avatarList; }
    UIText *getInfoText() const { return m_infoText; }
    UIText *getAvatarNameText() const { return m_avatarNameText; }
    UIWidget *getObjectViewer() const { return m_objectViewer; }
    void *getAvatar() const { return m_avatar; }
    const AvatarMap &getAvatarMap() const { return m_avatarMap; }
    Gender getGender() const { return m_gender; }
    bool isLoading() const { return m_isLoading; }
    bool isAutoConnected() const { return m_autoConnected; }
    void setPurgePoolOnDeactivate(bool b) { m_purgePoolOnDeactivate = b; }
    bool autoConnectOk() const;

protected:
    virtual ~SwgCuiAvatarCreation();                                   // deleting destructor, mediator slot 8
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiAvatarCreation();
    SwgCuiAvatarCreation(const SwgCuiAvatarCreation &);
    SwgCuiAvatarCreation &operator=(const SwgCuiAvatarCreation &);

    void updateAvatarSelection();
    void *createPlayerModel(const std::string &templateName);
    bool areAllDetailLevelsAvailable();
    void loadAllPlayerModels();
    void destroyAvatars();                                             // the map clean-up

    UIButton *m_okButton;                                              // +0x88  "buttonNext"
    UIButton *m_cancelButton;                                          // +0x8c  "buttonPrev"
    UIList *m_avatarList;                                              // +0x90  "listSpecies"
    UIText *m_infoText;                                                // +0x94  "textInfo"
    UIText *m_avatarNameText;                                          // +0x98  "textName"
    void *m_avatar;                                                    // +0x9c  CreatureObject *
    UIWidget *m_objectViewer;                                          // +0xa0  "ViewerWidget" (CuiWidget3dObjectListViewer)
    AvatarMap m_avatarMap;                                             // +0xa8
    UIButton *m_buttonGender;                                          // +0xb0  "buttonGender"
    bool m_isLoading;                                                  // +0xb4  (not initialised by the constructor in the original)
    Gender m_gender;                                                   // +0xb8
    bool m_autoConnected;                                              // +0xbc
    bool m_purgePoolOnDeactivate;                                      // +0xbd
};

#endif
