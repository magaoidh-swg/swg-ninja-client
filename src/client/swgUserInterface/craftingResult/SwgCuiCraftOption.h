// SwgCuiCraftOption.h -- the "what do you want to make" window of a crafting session ("WS_CraftOption", page /Craft.Option): a manufacture schematic, a prototype, or
// more experimentation.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CRAFTINGRESULT_SWGCUICRAFTOPTION_H
#define SWG_CLIENT_SWGUSERINTERFACE_CRAFTINGRESULT_SWGCUICRAFTOPTION_H

#include "CuiMediator.h"
#include "UIEventCallback.h"

class UIButton;
class UIPage;

namespace MessageDispatch
{
    class Callback;
}

class SwgCuiCraftOption : public CuiMediator, public UIEventCallback
{
public:
    static const char *const MediatorName;      // "WS_CraftOption"
    static const char *const PagePath;          // "/Craft.Option"

    explicit SwgCuiCraftOption(UIPage &page);

    virtual void performActivate();
    virtual void performDeactivate();
    virtual void update(float deltaTimeSecs);
    virtual bool close();

    virtual void OnButtonPressed(UIWidget *context);

    // ---- views for the tests ------------------------------------------------------------------------------------------------------------------
    UIButton *getButtonSchematic() const { return m_buttonSchematic; }
    UIButton *getButtonPrototype() const { return m_buttonPrototype; }
    UIButton *getButtonExperiment() const { return m_buttonExperiment; }
    bool getTransition() const { return m_transition; }
    bool getSessionEnded() const { return m_sessionEnded; }

    void onCustomize(const int &stage);                  // the Customize transceiver: transition := true
    void onSessionEnded(const bool &normalExit);

protected:
    virtual ~SwgCuiCraftOption();

private:
    SwgCuiCraftOption(const SwgCuiCraftOption &);
    SwgCuiCraftOption &operator=(const SwgCuiCraftOption &);

    UIButton *m_buttonSchematic;                         // +88 ("ButtonSchematic")
    UIButton *m_buttonPrototype;                         // +8c ("buttonPrototype")
    UIButton *m_buttonExperiment;                        // +90 ("buttonExperiment")
    bool m_transition;                                   // +94
    MessageDispatch::Callback *m_callback;               // +98
    bool m_sessionEnded;                                 // +9c
};

#endif
