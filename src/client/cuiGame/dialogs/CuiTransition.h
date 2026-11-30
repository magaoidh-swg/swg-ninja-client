// CuiTransition.h -- the "doors" screen transition: two panels slide together over the old screen, the screens are exchanged behind them, the panels slide apart again.
// Only used when the debug flag "ClientUserInterface/transitions" is on (the plain exchange of the two screens otherwise).
#ifndef SWG_CLIENT_CUIGAME_DIALOGS_CUITRANSITION_H
#define SWG_CLIENT_CUIGAME_DIALOGS_CUITRANSITION_H

#include "CuiMediator.h"

#include <string>
#include <vector>

class UIPage;
class UIWidget;

class CuiTransition : public CuiMediator
{
public:
    struct Door
    {
        UIWidget *widget;
        int startX, startY;     // +4 / +8   where the door rests while open
        int endX, endY;         // +0xc / +0x10   where it stops when closed
        bool done;              // +0x14
    };

    enum State { S_closing = 0, S_swapping = 1, S_opening = 2 };

    explicit CuiTransition(UIPage &page);

    virtual void update(float deltaTimeSecs);

    void setFrom(const std::string &name) { m_from = name; }
    void setTo(const std::string &name) { m_to = name; }
    const std::string &getFrom() const { return m_from; }
    const std::string &getTo() const { return m_to; }
    void begin();
    void ready(const std::string &name);                             // the screen `name` is up, the doors may open

    int getState() const { return m_state; }
    float getTime() const { return m_time; }
    float getSwapTimer() const { return m_swapTimer; }
    void setHorizontalSpeed(float speed) { m_horizontalSpeed = speed; }
    float getHorizontalSpeed() const { return m_horizontalSpeed; }
    void setNoDoors(int v) { m_noDoors = v; }
    const std::vector<Door> &getDoors() const { return m_doors; }
    const std::string &getSoundStart() const { return m_soundStart; }
    const std::string &getSoundLoop() const { return m_soundLoop; }
    const std::string &getSoundStopClose() const { return m_soundStopClose; }
    const std::string &getSoundStopOpen() const { return m_soundStopOpen; }
    const int *getLeftMargin() const { return m_leftMargin; }
    const int *getRightMargin() const { return m_rightMargin; }

    static bool isEnabled();                                         // the debug flag ClientUserInterface/transitions
    static void setEnabled(bool on);                                 // (test hook for the flag)
    static void start(const std::string &from, const std::string &to);
    static bool isTransitioning();
    static void readyStatic(const std::string &name);

protected:
    virtual ~CuiTransition();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    CuiTransition();
    CuiTransition(const CuiTransition &);
    CuiTransition &operator=(const CuiTransition &);

    std::string m_from;              // +0x84
    std::string m_to;                // +0x90
    float m_time;                    // +0x9c
    int m_noDoors;                   // +0xa0
    int m_state;                     // +0xa4
    UIWidget *m_doorLeft;            // +0xa8
    UIWidget *m_doorRight;           // +0xac
    int m_leftMargin[4];             // +0xb0  UIRect
    int m_rightMargin[4];            // +0xc0  UIRect
    float m_horizontalSpeed;         // +0xd0
    std::vector<Door> m_doors;       // +0xd4
    bool m_skipFrame;                // +0xd8
    float m_swapTimer;               // +0xdc
    std::string m_soundStart;        // +0xe0
    std::string m_soundLoop;         // +0xec
    std::string m_soundStopClose;    // +0xf8
    std::string m_soundStopOpen;     // +0x104

    static CuiTransition *ms_instance;
};

#endif
