// RenderCpuStatistics.h -- new code, no counterpart in the original: where the CPU time of a drawn frame goes, for the measurement of [ClientImprovements]
// fastRendering.
//
#ifndef SWG_CLIENT_GRAPHICS_RENDERCPUSTATISTICS_H
#define SWG_CLIENT_GRAPHICS_RENDERCPUSTATISTICS_H

#include <cstdint>
#include <typeinfo>

namespace RenderCpuStatistics
{
    enum Section
    {
        S_worldScene,
        S_appearanceRender,
        S_sorterDraw,
        S_present,
        S_graphicsApi,
        S_count
    };

    // SWG_W33_01_STATS=<seconds> (> 0) was in the environment at the first call
    bool isEnabled();

    // the QueryPerformanceCounter value when `section` is entered at the outermost level, 0 otherwise (nested, or the statistics are off); end() takes it back
    int64_t begin(Section section);
    void end(Section section, int64_t started);

    class Scope
    {
    public:
        explicit Scope(Section section) : m_section(section), m_started(0)
        {
            if (isEnabled())
                m_started = begin(section);
        }
        ~Scope()
        {
            if (isEnabled())
                end(m_section, m_started);
        }
        Scope(const Scope &) = delete;
        Scope &operator=(const Scope &) = delete;
    private:
        Section m_section;
        int64_t m_started;
    };

    // one frame was presented (Graphics::present): adds it, writes the line when the interval is over
    void endFrame();
    // the nodes a sorter phase drew (ShaderPrimitiveSorter's Phase::draw), for the "sorter nodes" of the line
    void addSorterNodes(int nodes);

    // Measurement only: the breakdown of the appearance render and sorter draw sections.  SWG_W34_02_BREAKDOWN=1 together with SWG_W33_01_STATS:
    // every PartScope times its part (QueryPerformanceCounter), inclusive and exclusive of the parts nested in it, keyed by the part's name and an optional
    // qualifier (the dynamic class of the appearance / primitive: typeid(..).name()), and every statistics window adds one line
    //   breakdown: <part>[<qualifier>] <exclusive ms> / <inclusive ms> ms x<calls per frame>, ...  (per frame, the largest exclusive times first)
    // The timers themselves cost about 0.05 us a part, so the breakdown is for finding the costs, not for the A/B numbers (measure those without it).  With
    // the variable unset every PartScope is one test of a bool.
    extern int breakdownState;                 // -1 not read yet, 0 off, 1 on
    bool readBreakdownState();
    inline bool isBreakdownEnabled() { return breakdownState > 0 || (breakdownState < 0 && readBreakdownState()); }
    int64_t beginPart();
    void endPart(const char *part, const char *qualifier, int64_t started);

    class PartScope
    {
    public:
        explicit PartScope(const char *part, const char *qualifier = nullptr) : m_part(part), m_qualifier(qualifier), m_started(0)
        {
            if (isBreakdownEnabled())
                m_started = beginPart();
        }
        ~PartScope() { finish(); }
        // ends the part before the end of the scope (once)
        void finish()
        {
            if (m_started != 0)
                endPart(m_part, m_qualifier, m_started);
            m_started = 0;
        }
        PartScope(const PartScope &) = delete;
        PartScope &operator=(const PartScope &) = delete;
    private:
        const char *m_part;
        const char *m_qualifier;
        int64_t m_started;
    };

    // the qualifier of a PartScope: the dynamic class of `object` while the breakdown is on (nothing is looked up otherwise)
    template <typename T>
    const char *classOf(const T &object)
    {
        return isBreakdownEnabled() ? typeid(object).name() : nullptr;
    }
}

#endif
