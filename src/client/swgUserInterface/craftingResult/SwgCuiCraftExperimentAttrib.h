// SwgCuiCraftExperimentAttrib.h -- one experimentation attribute of the experimentation window: its bars (current / maximum / resource maximum), the label, the value
// and the ten percent boxes the player clicks to spend experimentation points.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CRAFTINGRESULT_SWGCUICRAFTEXPERIMENTATTRIB_H
#define SWG_CLIENT_SWGUSERINTERFACE_CRAFTINGRESULT_SWGCUICRAFTEXPERIMENTATTRIB_H

#include "StringId.h"
#include "SwgCuiCraftExperiment.h"

class UIButton;
class UIPage;
class UIText;

class SwgCuiCraftExperiment::Attrib : public CuiMediator, public UIEventCallback
{
public:
    enum { NumPercents = 10 };

    Attrib(UIPage &page, SwgCuiCraftExperiment &mediatorExperiment);

    virtual void performActivate();
    virtual void performDeactivate();
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);

    void setAttrib(int index, const StringId &name, float minValue, float maxValue, float curValue, float resourceMaxValue);
    void setExp(int exp);
    void setExpPointsAvailable(int points);

    int getExp() const { return m_exp; }
    int getIndex() const { return m_index; }
    const StringId &getName() const { return m_name; }
    int getExpBegin() const { return m_expBegin; }
    int getExpEnd() const { return m_expEnd; }
    int getExpPointsAvailable() const { return m_expPointsAvailable; }
    bool getMouseDown() const { return m_mouseDown; }
    float getMin() const { return m_min; }
    float getMax() const { return m_max; }
    float getCur() const { return m_cur; }
    float getResourceMax() const { return m_resourceMax; }
    UIPage *getPercentPage(int i) const { return m_percentPages[i]; }
    UIButton *getPercentButton(int i) const { return m_percentButtons[i]; }
    UIPage *getPageCur() const { return m_pageCur; }
    UIPage *getPageMax() const { return m_pageMax; }
    UIPage *getPageResourceMax() const { return m_pageResourceMax; }
    UIPage *getPageExp() const { return m_pageExp; }
    UIPage *getPageInner() const { return m_pageInner; }
    UIText *getTextLabel() const { return m_textLabel; }
    UIText *getTextValue() const { return m_textValue; }

protected:
    virtual ~Attrib();

private:
    Attrib(const Attrib &);
    Attrib &operator=(const Attrib &);

    void setTextLabel(const StringId &name);
    void updateExpBoxes();
    int findExpIndex(UIWidget *widget) const;

    UIPage *m_percentPages[NumPercents];                                  // +88
    UIButton *m_percentButtons[NumPercents];                              // +b0
    UIPage *m_pageInner;                                                  // +d8
    UIPage *m_pageCur;                                                    // +dc
    UIPage *m_pageExp;                                                    // +e0
    UIPage *m_pageMax;                                                    // +e4
    UIPage *m_pageResourceMax;                                            // +e8
    UIText *m_textLabel;                                                  // +ec
    UIText *m_textValue;                                                  // +f0
    int m_index;                                                          // +f4
    float m_min;                                                          // +f8
    float m_max;                                                          // +fc
    float m_cur;                                                          // +100
    float m_resourceMax;                                                  // +104
    int m_exp;                                                            // +108
    StringId m_name;                                                      // +10c (a heap StringId in the original)
    SwgCuiCraftExperiment &m_mediatorExperiment;                          // +110
    int m_expBegin;                                                       // +114
    int m_expEnd;                                                         // +118
    int m_expPointsAvailable;                                             // +11c
    bool m_mouseDown;                                                     // +120
};

#endif
