// SwgCuiIncap.h -- the incapacitation countdown: "Incapacitation Time: %d" and a bar that drains while the player's creature is incapacitated.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_SWGCUIINCAP_H
#define SWG_CLIENT_SWGUSERINTERFACE_COMBATHUD_SWGCUIINCAP_H

#include "CuiMediator.h"

class UIPage;
class UIText;

class SwgCuiIncap : public CuiMediator
{
public:
    explicit SwgCuiIncap(UIPage &page);

    UIText *getText() const { return m_text; }
    UIPage *getValueBar() const { return m_valueBar; }
    int getTotal() const { return m_total; }
    int getShownSeconds() const { return m_shown; }

    // the initial elapsed time of an incapacitation (the float, read as 0x3f400000)
    static float getInitialElapsed() { return 0.75f; }

protected:
    virtual ~SwgCuiIncap();                      // setIsUpdating(false), then ~CuiMediator

public:
    virtual void update(float deltaTimeSecs);

private:
    SwgCuiIncap();
    SwgCuiIncap(const SwgCuiIncap &);
    SwgCuiIncap &operator=(const SwgCuiIncap &);

    UIText *m_text;                              // +84 ("text", UIText)
    UIPage *m_valueBar;                          // +88 ("valueBar", UIPage)
    int m_lastCount;                             // +8c the incapacitation count of the last frame (-1: none yet)
    int m_shown;                                 // +90 the seconds the text shows (1)
    float m_elapsed;                             // +94
    int m_total;                                 // +98 the largest count seen
};

#endif
