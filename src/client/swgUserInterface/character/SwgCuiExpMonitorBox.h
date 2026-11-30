// SwgCuiExpMonitorBox.h -- the experience monitor box of the heads-up display: a page holding several SwgCuiExpMonitor sub pages ("comp" child pages).
//
// Original layout: CuiMediator 0x84 | +0x84 std::vector<SwgCuiExpMonitor *> * (heap, 0xc bytes, STLport begin / end / end-of-storage)  (sizeof 0x88)
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUIEXPMONITORBOX_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUIEXPMONITORBOX_H

#include "CuiMediator.h"

#include <vector>

class SwgCuiExpMonitor;
class UIPage;

class SwgCuiExpMonitorBox : public CuiMediator
{
public:
    explicit SwgCuiExpMonitorBox(UIPage &page);

    const std::vector<SwgCuiExpMonitor *> &getMonitors() const { return *m_monitors; }

protected:
    virtual ~SwgCuiExpMonitorBox();
    virtual void performActivate();                                    // slot 9: CuiPreferences::setUseExpMonitor(true), every monitor activated
    virtual void performDeactivate();                                  // slot 10: every monitor deactivated

private:
    SwgCuiExpMonitorBox();
    SwgCuiExpMonitorBox(const SwgCuiExpMonitorBox &);
    SwgCuiExpMonitorBox &operator=(const SwgCuiExpMonitorBox &);

    std::vector<SwgCuiExpMonitor *> *m_monitors;                       // +0x84
};

#endif
