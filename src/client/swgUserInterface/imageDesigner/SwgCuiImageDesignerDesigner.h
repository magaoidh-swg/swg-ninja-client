// SwgCuiImageDesignerDesigner.h -- the window of the image designer ("/pda.imagedesigner.designer", mediator name "WS_ImageDesignerDesigner"): the character customization pages
// (sliders, colour pickers, hair) applied to a paper doll copy of the RECIPIENT, the price text box, the holo emote and stat migration check boxes, and the commit / revert /
// cancel buttons.  Every change the designer makes is stored in the player's SharedImageDesignerManager session and sent to the server (and from there to the recipient's window).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_IMAGEDESIGNER_SWGCUIIMAGEDESIGNERDESIGNER_H
#define SWG_CLIENT_SWGUSERINTERFACE_IMAGEDESIGNER_SWGCUIIMAGEDESIGNERDESIGNER_H

#include "ImageDesignerMessages.h"
#include "NetworkId.h"
#include "SwgCuiAvatarCustomizationBase.h"

#include <set>
#include <string>

namespace MessageDispatch { class Callback; }

class CreatureObject;
class UIButton;
class UICheckbox;
class UIPage;
class UIText;
class UITextbox;

class SwgCuiImageDesignerDesigner : public SwgCuiAvatarCustomizationBase
{
public:
    typedef SharedImageDesignerManagerSession Session;
    static const int c_holoEmoteCount = 18;

    explicit SwgCuiImageDesignerDesigner(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnSliderbarChanged(UIWidget *context);
    virtual void OnVolumePageSelectionChanged(UIWidget *context);
    virtual void OnCheckboxSet(UIWidget *context);
    virtual void OnCheckboxUnset(UIWidget *context);
    virtual void OnTextboxChanged(UIWidget *context);

    virtual bool close();
    virtual void update(float deltaTimeSecs);
    virtual void setGroup(const std::string &groupName);                          // slot 12 (protected in the original; public here for the tests)
    virtual void updateSelectedHairColorState();

    void setRecipient(const NetworkId &recipientId);
    void setTerminal(const NetworkId &terminalId);
    void setCurrentHoloemote(const std::string &currentHoloEmote);

    const NetworkId &getRecipientId() const;
    CreatureObject *getRecipientCreature() const;

    // the transceiver callbacks (public so a test can feed them directly)
    void onImageDesignerChangeReceived(Session const &payload);
    void onImageDesignerCancelReceived(Session const &payload);

    // views (tests and the executable)
    UIText *getTimeRemaining() const { return m_timeRemaining; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }
    UIButton *getButtonRevert() const { return m_buttonRevert; }
    UIButton *getButtonCommit() const { return m_buttonCommit; }
    UITextbox *getCostTextBox() const { return m_costTextBox; }
    UICheckbox *getCheckboxDoStatMigration() const { return m_checkboxDoStatMigration; }
    UIText *getOfferedMoney() const { return m_offeredMoney; }
    UICheckbox *getHoloEmoteCheckbox(int index) const { return m_holoEmoteChecks[index]; }
    UICheckbox *getHoloEmoteNoneCheck() const { return m_holoEmoteChecks[c_holoEmoteCount - 1]; }
    UIPage *getMorphPageOverlay() const { return m_morphPageOverlay; }
    UIPage *getSliderPageOverlay(int index) const { return m_sliderPageOverlay[index]; }    // 0 .. 6
    UIPage *getColorpickerPageOverlay(int index) const { return m_colorpickerPageOverlay[index]; }
    UIPage *getHairPageOverlay() const { return m_hairPageOverlay; }
    UIText *getNameText() const { return m_nameText; }
    CreatureObject *getPaperDoll() const { return m_paperDoll; }
    bool isForceUpdate() const { return m_forceUpdate; }
    bool isCommitted() const { return m_committed; }
    const std::string &getOriginalCustomizations() const { return m_originalCustomizations; }
    const NetworkId &getTerminalId() const { return m_terminalId; }
    const std::string &getCurrentHoloEmote() const { return m_currentHoloEmote; }
    const NetworkId &getOriginalHairId() const { return m_originalHairId; }
    const std::string &getOriginalHairCustomizations() const { return m_originalHairCustomizations; }
    // the holo emote index names, in the order of the constructor's getCodeDataObject calls (and of the members +0x164 ..)
    static const char *getHoloEmoteName(int index);

protected:
    virtual ~SwgCuiImageDesignerDesigner();

    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiImageDesignerDesigner(const SwgCuiImageDesignerDesigner &);
    SwgCuiImageDesignerDesigner &operator=(const SwgCuiImageDesignerDesigner &);

    void setupPage();
    void updateTimeLeft(int timeLeft);
    void buildAndSendUpdateToServer(bool accepted) const;
    bool isEnoughMoneyOffered() const;
    void setColorPickerColumnAndMaxIndexes() const;
    void setSingleHoloEmoteCheckbox(UICheckbox *checkbox) const;
    void checkColorPalettes() const;

    MessageDispatch::Callback *m_callback;               // +0x120
    UIText *m_timeRemaining;                             // +0x124
    UIButton *m_buttonCancel;                            // +0x128
    UIButton *m_buttonRevert;                            // +0x12c
    UIButton *m_buttonCommit;                            // +0x130
    NetworkId m_recipientId;                             // +0x138
    std::string m_originalCustomizations;                // +0x140
    bool m_forceUpdate;                                  // +0x14c
    void *m_paperDollViewer;                             // +0x150 (never assigned)
    CreatureObject *m_paperDoll;                         // +0x154
    UITextbox *m_costTextBox;                            // +0x158
    UICheckbox *m_checkboxDoStatMigration;               // +0x15c
    UIText *m_offeredMoney;                              // +0x160
    UICheckbox *m_holoEmoteChecks[c_holoEmoteCount];     // +0x164 .. +0x1a8: Beehive Brainstorm Imperial Rebel Bubblehead Hologlitter Holonotes Sparky Bullhorns Champagne
                                                         //   Technokitty Phonytail Blossom Butterflies Haunted Hearts All None
    UIPage *m_morphPageOverlay;                          // +0x1ac
    UIPage *m_sliderPageOverlay[7];                      // +0x1b0 .. +0x1c8
    UIPage *m_colorpickerPageOverlay[2];                 // +0x1cc / +0x1d0
    UIPage *m_hairPageOverlay;                           // +0x1d4
    UIText *m_nameText;                                  // +0x1d8
    NetworkId m_terminalId;                              // +0x1e0
    std::string m_currentHoloEmote;                      // +0x1e8
    std::set<UICheckbox *> m_holoEmoteCheckboxes;        // +0x1f4
    bool m_committed;                                    // +0x200
    NetworkId m_originalHairId;                          // +0x208
    std::string m_originalHairCustomizations;            // +0x210
};

#endif
