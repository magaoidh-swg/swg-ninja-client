// SwgCuiMfdStatus.h -- the base class of the "status" MFD panels (SwgCuiStatusGround / SwgCuiStatusSpace) and the bar widget (SwgCuiMfdStatusBar) they show their values in.
//
// SwgCuiMfdStatus (object 0xa0 bytes): CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 CachedNetworkId target | +0x98 MessageDispatch callback holder (0x10 bytes) |
//   0x9c UIImage * "directionArrow" (optional).  Virtual slots after the CuiMediator ones: 12 setTargetId (pure), 13 setTarget (pure), 14 getTargetIdAddress (in the
//   derived class), 15 .. 21 and 22 .. the derived class.
//
// SwgCuiMfdStatusBar (object 0xe8 bytes): CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 UIText *ValueText | +0x8c current | +0x90 currentMax | +0x94 normalMax | +0x98 recentMax |
//   +0x9c recentCurrent | +0xa0 int lastCurrent | +0xa4 int lastCurrentMax | +0xa8 int lastMax | +0xac float recentMaxValue | +0xb0 float recentCurrentValue | +0xb4 int recentMaxEdge |
//   +0xb8 int recentCurrentEdge | +0xbc int horizontal (1) | +0xc0/+0xc4 UIPoint currentMargin | +0xc8/+0xcc UIPoint currentMaxMargin | +0xd0/+0xd4 UISize page size |
//   +0xd8 bool showName | +0xdc int attribute index | +0xe0 UIPage *currentTick | +0xe4 int tickPosition.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_HUD_SWGCUIMFDSTATUS_H
#define SWG_CLIENT_SWGUSERINTERFACE_HUD_SWGCUIMFDSTATUS_H

#include "CuiMediator.h"
#include "NetworkId.h"
#include "UIEventCallback.h"
#include "UIString.h"

class UIImage;
class UIPage;
class UIText;
class UIWidget;

class SwgCuiMfdStatusBar : public CuiMediator, public UIEventCallback
{
public:
    SwgCuiMfdStatusBar(UIPage &page, bool showName);                          // the second argument is stored at +0xd8

    // `overallMax`: the largest maximum of all bars of the panel (the bar is drawn this many pixels long at most), `max`: this bar's maximum
    // `currentMax`: the maximum minus the wounds, `current`: the value, `deltaTime`: the frame time, `tick`: the position of the tick mark (0: none).
    void setValue(int overallMax, int max, int currentMax, int current, float deltaTime, int tick);
    void setAttributeIndex(int index) { m_attributeIndex = index; }
    void setShowName(bool b) { m_showName = b; }
    void setValueColor(const UIColor &color);

    UIText *getValueText() const { return m_valueText; }
    UIPage *getCurrentPage() const { return m_current; }
    UIPage *getCurrentMaxPage() const { return m_currentMax; }
    UIPage *getRecentMaxPage() const { return m_recentMax; }
    UIPage *getRecentCurrentPage() const { return m_recentCurrent; }
    UIPage *getNormalMaxPage() const { return m_normalMax; }
    bool isHorizontal() const { return m_horizontal != 0; }
    int getRecentMaxEdge() const { return m_recentMaxEdge; }
    int getRecentCurrentEdge() const { return m_recentCurrentEdge; }
    float getRecentMaxValue() const { return m_recentMaxValue; }
    float getRecentCurrentValue() const { return m_recentCurrentValue; }
    const UIPoint &getCurrentMargin() const { return m_currentMargin; }
    const UIPoint &getCurrentMaxMargin() const { return m_currentMaxMargin; }

protected:
    virtual ~SwgCuiMfdStatusBar();

private:
    int axisSize(const UIWidget &w) const;                                     // the size along the bar
    int axisPosition(const UIWidget &w, int total) const;
    void setAxisSize(UIWidget &w, int size) const;
    void setAxisPosition(UIWidget &w, int total, int position) const;

    UIText *m_valueText;
    UIPage *m_current;
    UIPage *m_currentMax;
    UIPage *m_normalMax;
    UIPage *m_recentMax;
    UIPage *m_recentCurrent;
    int m_lastCurrent;
    int m_lastCurrentMax;
    int m_lastMax;
    float m_recentMaxValue;
    float m_recentCurrentValue;
    int m_recentMaxEdge;
    int m_recentCurrentEdge;
    int m_horizontal;
    UIPoint m_currentMargin;
    UIPoint m_currentMaxMargin;
    UISize m_pageSize;
    bool m_showName;
    int m_attributeIndex;
    UIPage *m_currentTick;
    int m_tickPosition;
};

class SwgCuiMfdStatus : public CuiMediator, public UIEventCallback
{
public:
    SwgCuiMfdStatus(const char *mediatorDebugName, UIPage &page);

    virtual void setTargetId(const NetworkId &id) = 0;                         // slot 12
    const NetworkId &getTargetId() const { return m_target; }                  // slot 14 (returns the address of the id)
    UIWidget *getDirectionArrow() const { return m_directionArrow; }

    // the slots of the base vtable that SwgCuiStatusGround and SwgCuiStatusSpace share with one signature (the callers -- SwgCuiGroup
    // SwgCuiTargets -- reach both panels through them): 15 / 16 / 19 / 21 are pure, 17 is the base's empty function.  Slots 13, 18, 20, 22 and 23 take
    // the ground or space specific object and stay in the derived classes.
    virtual void setNamePrefix(const UIString &prefix) = 0;                    // slot 15 (+0x3c)
    virtual void setNameText(const UIString &name) = 0;                        // slot 16 (+0x40)
    virtual void setLastName(const UIString &name) { (void)name; }             // slot 17 (+0x44)
    virtual void setShowDistance(bool b) = 0;                                  // slot 19 (+0x4c)
    virtual void setShow(bool bars, bool states, bool posture) = 0;            // slot 21 (+0x54)

protected:
    virtual ~SwgCuiMfdStatus();

    NetworkId m_target;                                                        // +0x88
    UIWidget *m_directionArrow;                                                // +0x9c "directionArrow" (UIImage, optional)
};

#endif
