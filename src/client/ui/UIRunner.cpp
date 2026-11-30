#include "UIRunner.h"
#include "UIClock.h"
#include "UIEffector.h"
#include "UIManager.h"
#include "UIUtils.h"
#include <algorithm>
#include <cstdlib>

const char *const UIRunner::TypeName = "Runner";
#define RUNNER_PROPERTY(name) const UILowerString UIRunner::PropertyName::name(#name)
RUNNER_PROPERTY(RunAdvance);
RUNNER_PROPERTY(RunDelayAdvance);
RUNNER_PROPERTY(RunDelayRestart);
RUNNER_PROPERTY(RunLoops);
RUNNER_PROPERTY(RunPaused);
RUNNER_PROPERTY(RunReversing);
RUNNER_PROPERTY(RunSimultaneous);
RUNNER_PROPERTY(RunSpacing);
RUNNER_PROPERTY(RunWrapAround);
RUNNER_PROPERTY(RunOffDuringRestart);
RUNNER_PROPERTY(RunEffectorsOn);
RUNNER_PROPERTY(RunEffectorsOff);
RUNNER_PROPERTY(RunRandomizedPosition);
#undef RUNNER_PROPERTY

UIRunner::UIRunner()
    : mRunSimultaneous(1), mRunSpacing(0), mRunAdvance(1), mRunLoops(0), mRunReversing(false),
      mRunPaused(true), mRunWrapAround(false), mRunOffDuringRestart(false), mRunDelayRestart(1),
      mRunDelayAdvance(1), mRunTimeNextRestart(0), mRunTimeNextAdvance(0), mRunLoopsRemaining(0),
      mRunProgress(0), mRunRandomizedPosition(false), mLastUpdate(0), mLoopFinished(false),
      mProgressForward(true), mCurrentNumValidProgressSteps(0), mCurrentNumSimultaneous(0) {}

UIRunner::~UIRunner()
{
    UIClock::gUIClock().StopListening(this); // obtains the singleton unconditionally
    for (UIEffector *e : mEffectorsOn)
        e->Detach(nullptr);
    for (UIEffector *e : mEffectorsOff)
        e->Detach(nullptr);
}

bool UIRunner::IsA(UITypeID t) const { return t == TUIRunner || UIPage::IsA(t); }
const char *UIRunner::GetTypeName() const { return TypeName; }
UIBaseObject *UIRunner::Clone() const { return new UIRunner; }

void UIRunner::GetPropertyNames(UIPropertyNameVector &names, bool copy) const
{
    names.push_back(PropertyName::RunAdvance);
    names.push_back(PropertyName::RunDelayAdvance);
    names.push_back(PropertyName::RunDelayRestart);
    names.push_back(PropertyName::RunLoops);
    names.push_back(PropertyName::RunPaused);
    names.push_back(PropertyName::RunReversing);
    names.push_back(PropertyName::RunSimultaneous);
    names.push_back(PropertyName::RunSpacing);
    names.push_back(PropertyName::RunWrapAround);
    names.push_back(PropertyName::RunOffDuringRestart);
    names.push_back(PropertyName::RunEffectorsOn);
    names.push_back(PropertyName::RunEffectorsOff);
    names.push_back(PropertyName::RunRandomizedPosition);
    UIPage::GetPropertyNames(names, copy);
}

void UIRunner::GetLinkPropertyNames(UIPropertyNameVector &names) const
{
    names.push_back(PropertyName::RunEffectorsOn);
    names.push_back(PropertyName::RunEffectorsOff);
    UIPage::GetLinkPropertyNames(names);
}

bool UIRunner::SetProperty(const UILowerString &n, const UIString &v)
{
    if (n == PropertyName::RunAdvance)
        return UIUtils::ParseInteger(v, mRunAdvance);
    if (n == PropertyName::RunDelayAdvance)
    {
        int x;
        if (!UIUtils::ParseInteger(v, x))
            return false;
        SetRunDelayAdvance(x);
        return true;
    }
    if (n == PropertyName::RunDelayRestart)
    {
        int x;
        if (!UIUtils::ParseInteger(v, x))
            return false;
        mRunDelayRestart = x * 60 / 1000;
        return true;
    }
    if (n == PropertyName::RunLoops)
    {
        if (!UIUtils::ParseInteger(v, mRunLoops))
            return false;
        if (!mRunPaused)
            mRunLoopsRemaining = mRunLoops == 0 ? -1 : (mRunLoops > 0 ? mRunLoops : GetRandom(1, -mRunLoops));
        return true;
    }
    if (n == PropertyName::RunPaused)
    {
        bool x;
        if (!UIUtils::ParseBoolean(v, x))
            return false;
        SetPaused(x);
        return true;
    }
    if (n == PropertyName::RunReversing)
        return UIUtils::ParseBoolean(v, mRunReversing);
    if (n == PropertyName::RunSimultaneous)
        return UIUtils::ParseInteger(v, mRunSimultaneous);
    if (n == PropertyName::RunSpacing)
        return UIUtils::ParseInteger(v, mRunSpacing);
    if (n == PropertyName::RunWrapAround)
        return UIUtils::ParseBoolean(v, mRunWrapAround);
    if (n == PropertyName::RunOffDuringRestart)
        return UIUtils::ParseBoolean(v, mRunOffDuringRestart);
    if (n == PropertyName::RunRandomizedPosition)
        return UIUtils::ParseBoolean(v, mRunRandomizedPosition);
    if (n == PropertyName::RunEffectorsOn)
        populateEffectors(mEffectorsOn, v);
    else if (n == PropertyName::RunEffectorsOff)
        populateEffectors(mEffectorsOff, v);
    return UIPage::SetProperty(n, v);
}

bool UIRunner::GetProperty(const UILowerString &n, UIString &v) const
{
    if (n == PropertyName::RunAdvance)
        return UIUtils::FormatInteger(v, mRunAdvance);
    if (n == PropertyName::RunDelayAdvance)
        return UIUtils::FormatInteger(v, mRunDelayAdvance * 1000 / 60);
    if (n == PropertyName::RunDelayRestart)
        return UIUtils::FormatInteger(v, mRunDelayRestart * 1000 / 60);
    if (n == PropertyName::RunLoops)
        return UIUtils::FormatInteger(v, mRunLoops);
    if (n == PropertyName::RunPaused)
        return UIUtils::FormatBoolean(v, mRunPaused);
    if (n == PropertyName::RunReversing)
        return UIUtils::FormatBoolean(v, mRunReversing);
    if (n == PropertyName::RunSimultaneous)
        return UIUtils::FormatInteger(v, mRunSimultaneous);
    if (n == PropertyName::RunSpacing)
        return UIUtils::FormatInteger(v, mRunSpacing);
    if (n == PropertyName::RunWrapAround)
        return UIUtils::FormatBoolean(v, mRunWrapAround);
    if (n == PropertyName::RunOffDuringRestart)
        return UIUtils::FormatBoolean(v, mRunOffDuringRestart);
    if (n == PropertyName::RunRandomizedPosition)
        return UIUtils::FormatBoolean(v, mRunRandomizedPosition);
    return UIPage::GetProperty(n, v);
}

int UIRunner::GetRandom(int low, int high) { return low + (std::rand() * (high - low + 1)) / RAND_MAX; }
void UIRunner::SetRunDelayAdvance(int ms) { mRunDelayAdvance = ms * 60 / 1000; }

void UIRunner::SetProgress(int p)
{
    mRunProgress = p;
    mProgressForward = true;
}

void UIRunner::SetPaused(bool b)
{
    if (b == mRunPaused)
        return;
    mRunPaused = b;
    if (b)
        UIClock::gUIClock().StopListening(this);
    else
    {
        UIClock::gUIClock().ListenPerFrame(this);
        mRunLoopsRemaining = mRunLoops == 0 ? -1 : (mRunLoops > 0 ? mRunLoops : GetRandom(1, -mRunLoops));
        mRunProgress = 0;
        mLoopFinished = true;
        mRunTimeNextRestart = 0;
        mRunTimeNextAdvance = 0;
    }
}

void UIRunner::populateEffectors(std::vector<UIEffector *> &list, const UIString &value)
{
    setEffectors(list, false);
    for (UIEffector *e : list)
        e->Detach(nullptr);
    list.clear();
    std::vector<UIString> tokens;
    UIUnicode::tokenize(value, tokens);
    for (const UIString &token : tokens)
    {
        UIEffector *e = dynamic_cast<UIEffector *>(GetObjectFromPath(token, TUIEffector));
        if (e)
        {
            e->Attach(nullptr);
            list.push_back(e);
        }
    }
}

void UIRunner::setEffectors(UIWidget &widget, const std::vector<UIEffector *> &list, bool on)
{
    UIManager &manager = UIManager::gUIManager(); // constructs the manager even for an empty list
    for (UIEffector *e : list)
    {
        if (on)
            manager.ExecuteEffector(e, &widget, false);
        else
            widget.CancelEffector(*e);
    }
}

void UIRunner::setEffectors(const std::vector<UIEffector *> &list, bool on)
{
    for (UIWidget *w : GetWidgetVector())
        setEffectors(*w, list, on);
}

void UIRunner::ToggleAll(bool b)
{
    setEffectors(b ? mEffectorsOff : mEffectorsOn, false);
    setEffectors(b ? mEffectorsOn : mEffectorsOff, true);
}

void UIRunner::pickRandomWidgetPosition(UIWidget &w)
{
    UIPoint p = w.GetLocation();
    bool changed = false;
    if (w.GetWidth() < GetWidth())
    {
        p.x = std::rand() % (GetWidth() - w.GetWidth());
        changed = true;
    }
    if (w.GetHeight() < GetHeight())
    {
        p.y = std::rand() % (GetHeight() - w.GetHeight());
        changed = true;
    }
    if (changed)
        w.SetLocation(p);
}

void UIRunner::setChildState(UIWidget &w, bool active)
{
    setEffectors(w, active ? mEffectorsOff : mEffectorsOn, false);
    setEffectors(w, active ? mEffectorsOn : mEffectorsOff, true);
    if (active && mRunRandomizedPosition)
        pickRandomWidgetPosition(w);
}

void UIRunner::updateSimultaneousAndSpacing()
{
    mCurrentNumSimultaneous = mRunSimultaneous >= 0 ? mRunSimultaneous : GetRandom(1, -mRunSimultaneous);
    mSpacings.clear();
    int total = 0;
    for (int i = 0; i < mCurrentNumSimultaneous; ++i)
    {
        const int spacing = mRunSpacing >= 0 ? mRunSpacing : GetRandom(0, -mRunSpacing);
        mSpacings.push_back(spacing);
        if (i < mCurrentNumSimultaneous - 1)
            total += spacing;
    }
    mCurrentNumValidProgressSteps = static_cast<int>(GetWidgetVector().size());
    if (mRunReversing && mCurrentNumSimultaneous >= 0 && mRunSpacing >= 0)
        mCurrentNumValidProgressSteps -= mCurrentNumSimultaneous + total - 1;
}

void UIRunner::Notify(UINotificationServer *, UIBaseObject *, UINotification::Code)
{
    for (const UIWidget *w = this; w;)
    {
        const UIBaseObject *parent = w->GetParent();
        if (!parent)
            break;
        if (!w->WillDraw() || !parent->IsA(TUIWidget))
            return;
        w = static_cast<const UIWidget *>(parent);
    }
    const unsigned int now = UIClock::gUIClock().GetTime();
    UIWidgetList &children = GetWidgetVector();
    const int count = static_cast<int>(children.size());
    bool updateSpacing = true;
    if (count != static_cast<int>(mStates.size()))
    {
        mRunTimeNextRestart = 0;
        mRunTimeNextAdvance = 0;
        mStates.resize(count, 0);
        updateSimultaneousAndSpacing();
        updateSpacing = false;
    }
    if (mLoopFinished)
    {
        if (mRunLoopsRemaining == 0)
        {
            SetPaused(true);
            ToggleAll(false);
            return;
        }
        if (now < mRunTimeNextRestart)
        {
            if (mRunTimeNextAdvance && now > mRunTimeNextAdvance)
            {
                if (mRunOffDuringRestart)
                    for (int i = 0; i < count; ++i)
                        if (mStates[i])
                        {
                            setChildState(*children[i], false);
                            mStates[i] = 0;
                        }
                mRunTimeNextAdvance = 0;
            }
            return;
        }
        if (mRunLoopsRemaining > 0)
            --mRunLoopsRemaining;
        mProgressForward = mRunReversing ? !mProgressForward : true;
        if (updateSpacing)
        {
            updateSimultaneousAndSpacing();
            updateSpacing = false;
        }
        mRunProgress = mProgressForward ? 0 : mCurrentNumValidProgressSteps - 1;
        mLoopFinished = false;
    }
    if (now <= mRunTimeNextAdvance)
        return;
    if (updateSpacing)
        updateSimultaneousAndSpacing();
    const std::vector<char> previous = mStates;
    int index = mRunProgress;
    const bool forward = (mProgressForward && mRunAdvance >= 0) || (!mProgressForward && mRunAdvance <= 0);
    std::fill(mStates.begin(), mStates.end(), static_cast<char>(0));
    for (int i = 0; i < mCurrentNumSimultaneous; ++i)
    {
        if (index < 0)
            index = count - (-index % count);
        else if (index >= count)
        {
            if (mRunReversing || !mRunWrapAround)
                break;
            index %= count;
        }
        mStates[index] = 1;
        index += 1 + mSpacings[i];
    }
    for (int i = 0; i < count; ++i)
        if (previous[i] != mStates[i])
            setChildState(*children[i], mStates[i] != 0);
    const int advance = mRunAdvance == 0 ? GetRandom(0, count - 1) : std::abs(mRunAdvance);
    mRunProgress += forward ? advance : -advance;
    mRunTimeNextAdvance = now + (mRunDelayAdvance >= 0 ? mRunDelayAdvance : GetRandom(1, -mRunDelayAdvance));
    if ((forward && mRunProgress >= mCurrentNumValidProgressSteps) || (!forward && mRunProgress < 0))
    {
        mLoopFinished = true;
        const int delay = mRunDelayRestart >= 0 ? mRunDelayRestart : GetRandom(1, -mRunDelayRestart);
        mRunTimeNextRestart = mRunTimeNextAdvance + delay;
        if (mRunReversing && delay == 0)
        {
            mRunTimeNextAdvance = now;
            mRunTimeNextRestart = now;
        }
    }
}
