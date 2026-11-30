// SwgCuiCraftExperiment.h -- the experimentation window of a crafting session ("WS_CraftExperiment", page /Craft.Experiment): one SwgCuiCraftExperiment::Attrib per
// experimentation attribute of the manufacture schematic, the points the player spends on them, the risk that follows and the complexity of the prototype.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CRAFTINGRESULT_SWGCUICRAFTEXPERIMENT_H
#define SWG_CLIENT_SWGUSERINTERFACE_CRAFTINGRESULT_SWGCUICRAFTEXPERIMENT_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

#include <vector>

class ClientObject;
class SwgCuiInventoryInfo;
class UIButton;
class UIComposite;
class UIPage;
class UIText;
class UIWidget;
struct UIMessage;

namespace MessageDispatch
{
    class Callback;
}

class SwgCuiCraftExperiment : public CuiMediator, public UIEventCallback
{
public:
    class Attrib;

    static const char *const MediatorName;      // "WS_CraftExperiment"
    static const char *const PagePath;          // "/Craft.Experiment"

    explicit SwgCuiCraftExperiment(UIPage &page);

    virtual void performActivate();
    virtual void performDeactivate();
    virtual void update(float deltaTimeSecs);
    virtual bool close();

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnButtonPressed(UIWidget *context);

    // the points the attributes take / give back (Attrib::setExp): the amount that could be moved is returned
    int fetchPoints(int requestedCount);
    int releasePoints(int requestedCount);

    // ---- views for the tests ------------------------------------------------------------------------------------------------------------------
    int getRemainingPoints() const { return m_remainingPoints; }
    bool getUpdatePoints() const { return m_updatePoints; }
    bool getTransition() const { return m_transition; }
    bool getSessionEnded() const { return m_sessionEnded; }
    const std::vector<Attrib *> &getAttribs() const { return *m_attribMediators; }
    UIButton *getButtonNext() const { return m_buttonNext; }
    UIButton *getButtonExperiment() const { return m_buttonExperiment; }
    UIComposite *getCompositeAttribs() const { return m_compositeAttribs; }
    UIComposite *getCompositePoints() const { return m_compositePoints; }
    UIPage *getPageComplexityCur() const { return m_pageComplexityCur; }
    UIText *getTextPointsCur() const { return m_textPointsCur; }
    UIText *getTextComplexityCur() const { return m_textComplexityCur; }
    UIText *getTextRiskPercent() const { return m_textRiskPercent; }
    UIWidget *getRunnerRisk() const { return m_runnerRisk; }
    SwgCuiInventoryInfo *getMediatorInfo() const { return m_mediatorInfo; }

    // the callbacks of the message boxes / transceivers, public so that a test drives them without the whole message path
    void onCustomize(const int &stage);                  // the Customize transceiver: transition := true
    void onExperiment(const int &result);
    void onSessionEnded(const bool &normalExit);
    void onComplexityChange(const ClientObject &object);
    void onMessageBoxClosedNext(bool affirmative);

protected:
    virtual ~SwgCuiCraftExperiment();

private:
    SwgCuiCraftExperiment(const SwgCuiCraftExperiment &);
    SwgCuiCraftExperiment &operator=(const SwgCuiCraftExperiment &);

    typedef std::vector<Attrib *> AttribMediatorVector;

    void recoverAllExperimentPoints();
    void releaseMediators();
    void updatePoints();
    Attrib *createAttribMediator(int attribIndex);
    void updateAttribs();
    void updateComplexity();
    void populateAttribs();

    UIButton *m_buttonNext;                              // +88
    UIButton *m_buttonExperiment;                        // +8c
    bool m_transition;                                   // +90
    MessageDispatch::Callback *m_callback;               // +94
    AttribMediatorVector *m_attribMediators;             // +98
    UIPage *m_attribSample;                              // +9c ("attribSample")
    UIComposite *m_compositeAttribs;                     // +a0 ("compositeAttribs")
    UIComposite *m_compositePoints;                      // +a4 ("compositePoints")
    UIPage *m_samplePoint;                               // +a8 ("sampleExpPoint")
    UIWidget *m_pagePointsCurParent;                     // +ac (the parent widget of compositePoints)
    UIPage *m_pageComplexityCur;                         // +b4 ("ComplexityCur")
    UIText *m_textPointsCur;                             // +b8
    UIText *m_textComplexityCur;                         // +bc
    UIText *m_textRiskPercent;                           // +c0
    UIWidget *m_runnerRisk;                              // +c4 ("runnerRisk": a UIRunner)
    int m_remainingPoints;                               // +c8
    bool m_updatePoints;                                 // +cc
    UIBaseObject *m_effectorRisk;                        // +d0
    UIBaseObject *m_effectorComplexity;                  // +d4
    SwgCuiInventoryInfo *m_mediatorInfo;                 // +d8
    bool m_sessionEnded;                                 // +e0
};

#endif
