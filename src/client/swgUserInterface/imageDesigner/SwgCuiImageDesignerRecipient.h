// SwgCuiImageDesignerRecipient.h -- the window of the player who is being styled by an image designer ("/pda.imagedesigner.recipient", mediator name
// "WS_ImageDesignerRecipient"): a before and an after 3D view of the player's doll, the designer's price and the payment text box, the accept and reject buttons and the time
// left of the session.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_IMAGEDESIGNER_SWGCUIIMAGEDESIGNERRECIPIENT_H
#define SWG_CLIENT_SWGUSERINTERFACE_IMAGEDESIGNER_SWGCUIIMAGEDESIGNERRECIPIENT_H

#include "CuiMediator.h"
#include "ImageDesignerMessages.h"
#include "NetworkId.h"
#include "UIEventCallback.h"

#include <string>

namespace MessageDispatch { class Callback; }

class CreatureObject;
class SwgCuiImageDesignerViewer;
class UIButton;
class UICheckbox;
class UIComposite;
class UIPage;
class UIText;
class UITextbox;

class SwgCuiImageDesignerRecipient : public CuiMediator, public UIEventCallback
{
public:
    explicit SwgCuiImageDesignerRecipient(UIPage &page);

    virtual bool close();
    virtual void update(float deltaTimeSecs);
    virtual void OnButtonPressed(UIWidget *context);                              // UIEventCallback slot 11
    virtual void OnTextboxChanged(UIWidget *context);
    virtual void OnCheckboxSet(UIWidget *context);

    void setDesigner(const NetworkId &designerId);
    void setTerminal(const NetworkId &terminalId);
    void setCurrentHoloemote(const std::string &currentHoloEmote);
    const NetworkId &getDesignerId() const;
    CreatureObject *getDesignerCreature() const;
    void setAccepted(bool accepted);                                              // sets the committed flag

    // the transceiver callbacks (public so a test can feed them directly)
    typedef SharedImageDesignerManagerSession Session;
    void onImageDesignerChangeReceived(Session const &payload);
    void onImageDesignerCancelReceived(Session const &payload);

    // views (tests and the executable)
    UIButton *getRejectButton() const { return m_rejectButton; }
    UIButton *getAcceptButton() const { return m_acceptButton; }
    UIText *getTimeLeft() const { return m_timeLeft; }
    UIText *getAcceptedByDesigner() const { return m_acceptedByDesigner; }
    UIText *getCost() const { return m_cost; }
    UIText *getLabelDoingStatMigration() const { return m_labelDoingStatMigration; }
    UIText *getPurchasedHoloEmote() const { return m_purchasedHoloEmote; }
    UITextbox *getOfferedMoneyTextBox() const { return m_offeredMoneyTextBox; }
    UICheckbox *getBodyCheckBox() const { return m_bodyCheckBox; }
    UICheckbox *getFaceCheckBox() const { return m_faceCheckBox; }
    UIText *getCaption() const { return m_caption; }
    CreatureObject *getBeforeDoll() const { return m_beforeDoll; }
    CreatureObject *getAfterDoll() const { return m_afterDoll; }
    bool isAcceptedByDesigner() const { return m_acceptedByDesignerBool; }
    bool isCommitted() const { return m_committed; }
    const std::string &getOriginalCustomizations() const { return m_originalCustomizations; }
    const NetworkId &getTerminalId() const { return m_terminalId; }
    const std::string &getCurrentHoloEmote() const { return m_currentHoloEmote; }

protected:
    virtual ~SwgCuiImageDesignerRecipient();

    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiImageDesignerRecipient(const SwgCuiImageDesignerRecipient &);
    SwgCuiImageDesignerRecipient &operator=(const SwgCuiImageDesignerRecipient &);

    void setViewersView(const std::string &rootBone, float zoomFactor);
    void updateTimeLeft(int timeLeft);
    void buildAndSendUpdateToServer(bool accepted) const;
    bool isEnoughMoneyOffered() const;
    int checkMoney() const;

    MessageDispatch::Callback *m_callback;               // +0x88
    NetworkId m_designerId;                              // +0x90
    SwgCuiImageDesignerViewer *m_viewerBefore;           // +0x98
    SwgCuiImageDesignerViewer *m_viewerAfter;            // +0x9c
    CreatureObject *m_beforeDoll;                        // +0xa0
    CreatureObject *m_afterDoll;                         // +0xa4
    UIButton *m_rejectButton;                            // +0xa8
    UIButton *m_acceptButton;                            // +0xac
    std::string m_originalCustomizations;                // +0xb0
    UIText *m_timeLeft;                                  // +0xbc
    UIText *m_acceptedByDesigner;                        // +0xc0
    UIText *m_cost;                                      // +0xc4
    UIText *m_labelDoingStatMigration;                   // +0xc8
    UIText *m_purchasedHoloEmote;                        // +0xcc
    UITextbox *m_offeredMoneyTextBox;                    // +0xd0
    UICheckbox *m_bodyCheckBox;                          // +0xd4
    UICheckbox *m_faceCheckBox;                          // +0xd8
    UIComposite *m_dataComposite;                        // +0xdc
    NetworkId m_terminalId;                              // +0xe0
    std::string m_currentHoloEmote;                      // +0xe8
    bool m_acceptedByDesignerBool;                       // +0xf4
    bool m_committed;                                    // +0xf5
    NetworkId m_afterDollOriginalHairId;                 // +0xf8
    std::string m_originalHairCustomizations;            // +0x100
    UIText *m_caption;                                   // +0x10c
};

#endif
