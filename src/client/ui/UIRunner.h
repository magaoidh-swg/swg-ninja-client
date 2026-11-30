// UIRunner: animated sequence of child widgets.  Reconstructed against the
// Pre-CU client (constructor, Notify, SetPaused).
// the original routines
#ifndef SWG_CLIENT_UI_UIRUNNER_H
#define SWG_CLIENT_UI_UIRUNNER_H

#include "UIPage.h"
#include "UINotification.h"
#include <vector>

class UIEffector;

class UIRunner : public UIPage, public UINotification
{
public:
    static const char *const TypeName;
    struct PropertyName
    {
        static const UILowerString RunAdvance, RunDelayAdvance, RunDelayRestart, RunLoops, RunPaused,
            RunReversing, RunSimultaneous, RunSpacing, RunWrapAround, RunOffDuringRestart,
            RunEffectorsOn, RunEffectorsOff, RunRandomizedPosition;
    };
    UIRunner();
    virtual bool IsA(const UITypeID type) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &, const UIString &);
    virtual bool GetProperty(const UILowerString &, UIString &) const;
    virtual void Notify(UINotificationServer *, UIBaseObject *, UINotification::Code);
    void SetPaused(bool);
    void SetRunDelayAdvance(int milliseconds);
    void ToggleAll(bool);
    void SetProgress(int);
    static int GetRandom(int low, int high);
protected:
    virtual ~UIRunner();
private:
    friend struct UIRunnerDifferentialAccess;
    void setChildState(UIWidget &, bool);
    void updateSimultaneousAndSpacing();
    void populateEffectors(std::vector<UIEffector *> &, const UIString &);
    void setEffectors(UIWidget &, const std::vector<UIEffector *> &, bool);
    void setEffectors(const std::vector<UIEffector *> &, bool);
    void pickRandomWidgetPosition(UIWidget &);

    int mRunSimultaneous, mRunSpacing, mRunAdvance, mRunLoops;
    bool mRunReversing, mRunPaused, mRunWrapAround, mRunOffDuringRestart;
    int mRunDelayRestart, mRunDelayAdvance;
    unsigned int mRunTimeNextRestart, mRunTimeNextAdvance;
    int mRunLoopsRemaining, mRunProgress;
    bool mRunRandomizedPosition;
    std::vector<char> mStates;
    unsigned int mLastUpdate;
    bool mLoopFinished, mProgressForward;
    int mCurrentNumValidProgressSteps, mCurrentNumSimultaneous;
    std::vector<int> mSpacings;
    std::vector<UIEffector *> mEffectorsOn, mEffectorsOff;
};
#endif
