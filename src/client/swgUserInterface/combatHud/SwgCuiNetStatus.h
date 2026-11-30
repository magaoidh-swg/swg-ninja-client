// SwgCuiNetStatus.h -- the "WS_NetStatus" window: the connection's ping, packet loss, network throughput and the frame rate.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_SWGCUINETSTATUS_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_SWGCUINETSTATUS_H

#include "CuiMediator.h"

class UIPage;
class UIText;

class SwgCuiNetStatus : public CuiMediator
{
public:
    static const char *const MediatorName;       // "WS_NetStatus"
    static const char *const PagePath;           // "/pda.netStatus"

    explicit SwgCuiNetStatus(UIPage &page);

    UIText *getTextPing() const { return m_textPing; }
    UIText *getTextPacketLoss() const { return m_textPacketLoss; }
    UIText *getTextBandwidth() const { return m_textBandwidth; }
    UIText *getTextFps() const { return m_textFps; }

protected:
    virtual ~SwgCuiNetStatus();

public:
    virtual void update(float deltaTimeSecs);

protected:
    // vtable slots 9 / 10: without these overrides the window would never update and would show the page's design-time text.
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiNetStatus();
    SwgCuiNetStatus(const SwgCuiNetStatus &);
    SwgCuiNetStatus &operator=(const SwgCuiNetStatus &);

    void updateResolution();                     // named for the original's local; it shows the bandwidth text

    UIText *m_textPing;                          // +84
    UIText *m_textPacketLoss;                    // +88
    UIText *m_textBandwidth;                     // +8c
    UIText *m_textFps;                           // +90
    int m_lastPing;                              // +94
    int m_lastPacketLoss;                        // +98
    int m_lastFps;                               // +9c
    float m_timer;                               // +a0
    bool m_first;                                // +a4
    int m_lastRecvBytes;                         // process-wide in the original: the last bandwidth sample shown
    int m_lastSendBytes;
};

#endif
