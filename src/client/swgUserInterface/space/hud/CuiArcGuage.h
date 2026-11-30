// CuiArcGuage.h -- the arc gauges of the space HUD reticle (speed, weapon capacitor, booster): a UIEllipse filled to value / maximum, a second ellipse that runs back
// from the gauge's end while the value exceeds the maximum (the overdrive), an optional tick mark at a third value (the throttle, the capacitor charge ...), an optional
// overlay that follows the page's visibility and an optional text showing value * text scale.
//
// Original layout (0xb4 bytes): CuiMediator 0x84 | +84 UIEventCallback | +88 UIEllipse *"ArcGauge" | +8c UIEllipse *"ArcGaugeOverdrive" | +90 UIEllipse *"ArcTick" (optional) |
//   +94 UIEllipse *"ArcOverlay" (optional) | +98 UIText *"Text" (optional) | +9c Unicode::String * (allocated empty, never used) | +a0 float value (0) | +a4 float maximum (1) |
//   +a8 float text scale (1) | +ac float tick value (1) | +b0 bool dirty (1) | +b1 bool show tick (1) | +b2 bool (0, never read).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_CUIARCGUAGE_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_CUIARCGUAGE_H

#include "CuiMediator.h"
#include "UIEventCallback.h"
#include "UIString.h"

class UIEllipse;
class UIPage;
class UIText;

class CuiArcGuage : public CuiMediator, public UIEventCallback
{
public:
    // the widget values one updateArc computes from the gauge's values and the ArcGauge ellipse's arc
    struct ArcLayout
    {
        ArcLayout() : gaugePercent(0.0f), overdriveVisible(false), overdrivePercent(0.0f), tickBegin(0.0f), tickEnd(0.0f) {}
        float gaugePercent;       // UIEllipse::SetPercent of ArcGauge: min(max(value / maximum, 0), 1) + 0.005
        bool overdriveVisible;    // value > maximum
        float overdrivePercent;   // 1 - gaugePercent (ArcGaugeOverdrive runs from the gauge's arc end back to its begin)
        float tickBegin;          // tick value / maximum along the arc, +- 0.0075 (the tick is placed only while showTick)
        float tickEnd;
    };

    explicit CuiArcGuage(UIPage &page);

    virtual void update(float deltaTimeSecs);

    void setValue(float value);
    void setTextScale(float scale);
    void setMaxValue(float maximum);
    void setTickValue(float value);
    void setShowTick(bool show);

    float getValue() const { return m_value; }
    float getMaxValue() const { return m_maxValue; }
    float getTextScale() const { return m_textScale; }
    float getTickValue() const { return m_tickValue; }
    bool getShowTick() const { return m_showTick; }
    bool isDirty() const { return m_dirty; }
    UIEllipse *getGauge() const { return m_gauge; }
    UIEllipse *getOverdrive() const { return m_overdrive; }
    UIEllipse *getTick() const { return m_tick; }
    UIEllipse *getOverlay() const { return m_overlay; }
    UIText *getText() const { return m_text; }

    // the epsilon test of the four float setters: the value changes (and the gauge becomes dirty) unless it lies within [old - 1e-5, old + 1e-5]
    static bool valueChanges(float oldValue, float newValue);
    // the arithmetic of updateArc (x87 order, bit exact at the precision control in effect); `arcBegin` / `arcEnd` are the ArcGauge ellipse's
    static void computeLayout(float value, float maximum, float tickValue, bool showTick, float arcBegin, float arcEnd, ArcLayout &out);
    // the number of updateText: (int) (text scale * value) (__ftol truncates), formatted "%d"
    static int computeTextValue(float textScale, float value);
    static float getTickHalfWidth();                                             // half of the tick width: 0.015f * 0.5f

protected:
    virtual ~CuiArcGuage();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    CuiArcGuage(const CuiArcGuage &);
    CuiArcGuage &operator=(const CuiArcGuage &);

    void updateText();
    void updateArc();

    UIEllipse *m_gauge;                                                          // +88
    UIEllipse *m_overdrive;                                                      // +8c
    UIEllipse *m_tick;                                                           // +90
    UIEllipse *m_overlay;                                                        // +94
    UIText *m_text;                                                              // +98
    UIString m_unused;                                                           // +9c (heap allocated in the original)
    float m_value;                                                               // +a0
    float m_maxValue;                                                            // +a4
    float m_textScale;                                                           // +a8
    float m_tickValue;                                                           // +ac
    bool m_dirty;                                                                // +b0
    bool m_showTick;                                                             // +b1
    bool m_unusedFlag;                                                           // +b2
};

#endif
