// SwgCuiSystemMessage.h -- the system messages that scroll over the game view: every CuiSystemMessageManager message becomes a text widget (a copy of "sampleText")
// in a composite; the widgets fade out one after the other after a few seconds (CuiPreferences "systemMessageDuration").  The HUD owns two of them: the normal one
// (mode 0) and the new-player one (mode 1, "SystemMessageNoob") that shows the messages while the player is inside the starting hall.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_SWGCUISYSTEMMESSAGE_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_SWGCUISYSTEMMESSAGE_H

#include "CuiMediator.h"
#include "Transceiver.h"
#include "Unicode.h"

class CuiSystemMessageManagerData;
class UIComposite;
class UIPage;
class UIText;

class SwgCuiSystemMessage : public CuiMediator
{
public:
    enum Mode { M_normal = 0, M_newbieHall = 1 };

    SwgCuiSystemMessage(UIPage &page, int mode);

    UIComposite *getComposite() const { return m_composite; }
    UIText *getSampleText() const { return m_sampleText; }
    float getNextTime() const { return m_nextTime; }
    int getMode() const { return m_mode; }
    bool getDirty() const { return m_dirty; }

    // the CuiSystemMessageManager::Messages::Received callback (also callable directly)
    void onSystemMessage(const CuiSystemMessageManagerData &data);
    // the CuiInstantMessageManager::Messages::MessageReceived callback, an empty function in the retail client
    void onInstantMessage() {}

    // shows one message (the colour-coded, profanity filtered text of TextType 0xb)
    void addMessage(const Unicode::String &translated);
    // the scroll / expiry step of update
    void step();

protected:
    virtual ~SwgCuiSystemMessage();

    virtual void performActivate();
    virtual void performDeactivate();

public:
    virtual void update(float deltaTimeSecs);

private:
    SwgCuiSystemMessage();
    SwgCuiSystemMessage(const SwgCuiSystemMessage &);
    SwgCuiSystemMessage &operator=(const SwgCuiSystemMessage &);

    float displayTime() const;                         // CuiPreferences duration * (mode 1 ? 6 : 4)

    UIComposite *m_composite;                          // +84 ("composite", type 0x11)
    UIText *m_sampleText;                              // +88 ("sampleText", type 0x23)
    float m_nextTime;                                  // +8c
    MessageDispatch::Callback *m_callback;             // +90
    bool m_dirty;                                      // +94
    int m_mode;                                        // +98
};

#endif
