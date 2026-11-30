// Switcher.cpp -- see Switcher.h (sharedSwitcher).
#include "Switcher.h"

#include "Fatal.h"
#include "Iff.h"
#include "Random.h"
#include "ShaderHost.h"

#include <algorithm>
#include <cmath>

namespace
{
    const Tag TAG_DFST = TAG_STR("DFST");
    const Tag TAG_DTST = TAG_STR("DTST");
    const Tag TAG_DRFS = TAG_STR("DRFS");
    const Tag TAG_DRTS = TAG_STR("DRTS");
    const Tag TAG_DRFT = TAG_STR("DRFT");
    const Tag TAG_DPPT = TAG_STR("DPPT");
    const Tag TAG_0000 = TAG_STR("0000");

    // ---- switchers ------------------------------------------------------------------------------------------------------------
    class DeltaFrameSwitcher : public Switcher
    {
    public:
        explicit DeltaFrameSwitcher(int numberOfStates) : m_numberOfStates(numberOfStates), m_currentState(0) {}
        virtual bool needsAlter() const { return false; }
        virtual void alter(float) {}
        virtual int getState() const
        {
            const int result = m_currentState;
            if (++m_currentState == m_numberOfStates) m_currentState = 0;
            return result;
        }
        virtual int getNumberOfStates() const { return m_numberOfStates; }
    private:
        int m_numberOfStates;
        mutable int m_currentState;
    };

    class DeltaRandomFrameSwitcher : public Switcher
    {
    public:
        explicit DeltaRandomFrameSwitcher(int numberOfStates) : m_numberOfStates(numberOfStates), m_currentState(0) {}
        virtual bool needsAlter() const { return false; }
        virtual void alter(float) {}
        virtual int getState() const
        {
            m_currentState = m_numberOfStates ? Random::random() % m_numberOfStates : 0;
            return m_currentState;
        }
        virtual int getNumberOfStates() const { return m_numberOfStates; }
    private:
        int m_numberOfStates;
        mutable int m_currentState;
    };

    class DeltaTimeSwitcher : public Switcher
    {
    public:
        DeltaTimeSwitcher(float frameTime, int numberOfStates) : m_frameTime(frameTime), m_currentTime(0.f), m_numberOfStates(numberOfStates), m_currentState(0) {}
        virtual bool needsAlter() const { return true; }
        virtual void alter(float time)
        {
            m_currentTime += time;
            while (m_currentTime >= m_frameTime)
            {
                m_currentTime -= m_frameTime;
                if (++m_currentState >= m_numberOfStates)
                    m_currentState = 0;
            }
        }
        virtual int getState() const { return m_currentState; }
        virtual int getNumberOfStates() const { return m_numberOfStates; }
    private:
        float m_frameTime, m_currentTime;
        int m_numberOfStates, m_currentState;
    };

    class DeltaRandomTimeSwitcher : public Switcher
    {
    public:
        DeltaRandomTimeSwitcher(float minimumFrameTime, float maximumFrameTime, int numberOfStates)
            : m_minimumFrameTime(std::min(minimumFrameTime, maximumFrameTime)), m_maximumFrameTime(std::max(minimumFrameTime, maximumFrameTime)),
              m_frameTime(0.f), m_currentTime(0.f), m_numberOfStates(numberOfStates), m_currentState(0)
        {
            m_frameTime = Random::randomReal(m_minimumFrameTime, m_maximumFrameTime);
        }
        virtual bool needsAlter() const { return true; }
        virtual void alter(float time)
        {
            m_currentTime += time;
            while (m_currentTime >= m_frameTime)
            {
                m_currentTime -= m_frameTime;
                m_frameTime = Random::randomReal(m_minimumFrameTime, m_maximumFrameTime);
                if (++m_currentState >= m_numberOfStates)
                    m_currentState = 0;
            }
        }
        virtual int getState() const { return m_currentState; }
        virtual int getNumberOfStates() const { return m_numberOfStates; }
    private:
        float m_minimumFrameTime, m_maximumFrameTime, m_frameTime, m_currentTime;
        int m_numberOfStates, m_currentState;
    };

    class DeltaRandomFrameTimeSwitcher : public Switcher
    {
    public:
        DeltaRandomFrameTimeSwitcher(float minimumFrameTime, float maximumFrameTime, int numberOfStates)
            : m_minimumFrameTime(std::min(minimumFrameTime, maximumFrameTime)), m_maximumFrameTime(std::max(minimumFrameTime, maximumFrameTime)),
              m_frameTime(0.f), m_currentTime(0.f), m_numberOfStates(numberOfStates), m_currentState(0)
        {
            m_frameTime = Random::randomReal(m_minimumFrameTime, m_maximumFrameTime);
        }
        virtual bool needsAlter() const { return m_numberOfStates > 1; }
        virtual void alter(float time)
        {
            m_currentTime += time;
            if (m_frameTime <= m_currentTime)
            {
                m_currentState = m_numberOfStates ? Random::random() % m_numberOfStates : 0;
                m_currentTime -= m_frameTime;
                if (m_minimumFrameTime == m_maximumFrameTime)
                {
                    if (m_frameTime <= m_currentTime)
                        m_currentTime = std::fmod(m_currentTime, m_frameTime);      // CRT fmod helper
                }
                else
                {
                    m_frameTime = Random::randomReal(m_minimumFrameTime, m_maximumFrameTime);
                    if (m_frameTime <= m_currentTime)
                        m_currentTime = m_frameTime - Random::randomReal(m_minimumFrameTime, m_maximumFrameTime);
                }
            }
        }
        virtual int getState() const { return m_currentState; }
        virtual int getNumberOfStates() const { return m_numberOfStates; }
    private:
        float m_minimumFrameTime, m_maximumFrameTime, m_frameTime, m_currentTime;
        int m_numberOfStates, m_currentState;
    };

    class DeltaPingPongSwitcher : public Switcher
    {
    public:
        DeltaPingPongSwitcher(float minimumFrameTime, float maximumFrameTime, int numberOfStates)
            : m_minimumFrameTime(std::min(minimumFrameTime, maximumFrameTime)), m_maximumFrameTime(std::max(minimumFrameTime, maximumFrameTime)),
              m_frameTime(0.f), m_currentTime(0.f), m_numberOfStates(numberOfStates), m_currentState(0), m_stateDelta(1)
        {
            m_frameTime = Random::randomReal(m_minimumFrameTime, m_maximumFrameTime);
        }
        virtual bool needsAlter() const { return m_numberOfStates > 1; }
        virtual void alter(float time)
        {
            m_currentTime += time;
            while (m_currentTime >= m_frameTime)
            {
                m_currentTime -= m_frameTime;
                m_frameTime = Random::randomReal(m_minimumFrameTime, m_maximumFrameTime);
                if (m_stateDelta == 1)
                {
                    if (m_currentState == m_numberOfStates - 1)
                        m_stateDelta = -1;
                }
                else if (m_currentState == 0)
                    m_stateDelta = 1;
                m_currentState += m_stateDelta;
            }
        }
        virtual int getState() const { return m_currentState; }
        virtual int getNumberOfStates() const { return m_numberOfStates; }
    private:
        float m_minimumFrameTime, m_maximumFrameTime, m_frameTime, m_currentTime;
        int m_numberOfStates, m_currentState, m_stateDelta;
    };

    // ---- templates (each constructor enters FORM <tag> > chunk 0000) --------------------------------------------------------------
    class DeltaFrameSwitcherTemplate : public SwitcherTemplate
    {
    public:
        explicit DeltaFrameSwitcherTemplate(Iff &iff) : m_numberOfStates(0)
        {
            ShaderHost::requireForm(iff, TAG_DFST, "DeltaFrameSwitcherTemplate");
            ShaderHost::requireChunk(iff, TAG_0000, "DeltaFrameSwitcherTemplate");
            m_numberOfStates = iff.read_int32();
            iff.exitChunk();
            iff.exitForm();
        }
        virtual Switcher *create() const { return new DeltaFrameSwitcher(m_numberOfStates); }
    private:
        int m_numberOfStates;
    };
    class DeltaRandomFrameSwitcherTemplate : public SwitcherTemplate
    {
    public:
        explicit DeltaRandomFrameSwitcherTemplate(Iff &iff) : m_numberOfStates(0)
        {
            ShaderHost::requireForm(iff, TAG_DRFS, "DeltaRandomFrameSwitcherTemplate");
            ShaderHost::requireChunk(iff, TAG_0000, "DeltaRandomFrameSwitcherTemplate");
            m_numberOfStates = iff.read_int32();
            iff.exitChunk();
            iff.exitForm();
        }
        virtual Switcher *create() const { return new DeltaRandomFrameSwitcher(m_numberOfStates); }
    private:
        int m_numberOfStates;
    };
    class DeltaTimeSwitcherTemplate : public SwitcherTemplate
    {
    public:
        explicit DeltaTimeSwitcherTemplate(Iff &iff) : m_frameTime(0.f), m_numberOfStates(0)
        {
            ShaderHost::requireForm(iff, TAG_DTST, "DeltaTimeSwitcherTemplate");
            ShaderHost::requireChunk(iff, TAG_0000, "DeltaTimeSwitcherTemplate");
            m_numberOfStates = iff.read_int32();
            m_frameTime = iff.read_float();
            iff.exitChunk();
            iff.exitForm();
        }
        virtual Switcher *create() const { return new DeltaTimeSwitcher(m_frameTime, m_numberOfStates); }
    private:
        float m_frameTime;
        int m_numberOfStates;
    };
    template <Tag TAGV, class S> class MinMaxSwitcherTemplate : public SwitcherTemplate
    {
    public:
        explicit MinMaxSwitcherTemplate(Iff &iff) : m_minimumTime(0.f), m_maximumTime(0.f), m_numberOfStates(0)
        {
            ShaderHost::requireForm(iff, TAGV, "MinMaxSwitcherTemplate");
            ShaderHost::requireChunk(iff, TAG_0000, "MinMaxSwitcherTemplate");
            m_numberOfStates = iff.read_int32();
            m_minimumTime = iff.read_float();
            m_maximumTime = iff.read_float();
            iff.exitChunk();
            iff.exitForm();
        }
        virtual Switcher *create() const { return new S(m_minimumTime, m_maximumTime, m_numberOfStates); }
    private:
        float m_minimumTime, m_maximumTime;
        int m_numberOfStates;
    };
}

Switcher::Switcher() {}
Switcher::~Switcher() {}
SwitcherTemplate::SwitcherTemplate() {}
SwitcherTemplate::~SwitcherTemplate() {}

SwitcherTemplate *SwitcherTemplate::create(Iff &iff)
{
    if (iff.atEndOfForm() || !iff.isCurrentForm())
        return nullptr;
    switch (iff.getCurrentName())
    {
        case TAG_DFST: return new DeltaFrameSwitcherTemplate(iff);
        case TAG_DRFS: return new DeltaRandomFrameSwitcherTemplate(iff);
        case TAG_DRTS: return new MinMaxSwitcherTemplate<TAG_DRTS, DeltaRandomTimeSwitcher>(iff);
        case TAG_DTST: return new DeltaTimeSwitcherTemplate(iff);
        case TAG_DRFT: return new MinMaxSwitcherTemplate<TAG_DRFT, DeltaRandomFrameTimeSwitcher>(iff);
        case TAG_DPPT: return new MinMaxSwitcherTemplate<TAG_DPPT, DeltaPingPongSwitcher>(iff);
        default: break;
    }
    return nullptr;         // retail formats a location string and returns NULL
}
