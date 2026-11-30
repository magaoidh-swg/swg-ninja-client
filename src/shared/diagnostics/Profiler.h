// Profiler.h -- sharedDebug Profiler: hierarchical per-frame block timer with an expandable text report.
#ifndef SWG_DIAGNOSTICS_PROFILER_H
#define SWG_DIAGNOSTICS_PROFILER_H

class ConfigFile;

class Profiler
{
public:
    static void install();
    static void remove();
    static void registerDebugFlags(const ConfigFile *config);

    static void        enable(bool enabled);
    static void        enableProfilerOutput(bool enabled);
    static char const *getLastFrameData();
    static void        printLastFrameData();

    static void selectionMoveUp();
    static void selectionMoveDown();
    static void selectionExpand();
    static void selectionCollapse();
    static void selectionToggleExpanded();
    static void setTemporaryExpandAll(bool temporaryExpandAll);
    static void handleOperation(char const *operation);

    static void enter(char const *name);
    static void leave(char const *name);
    static void transfer(char const *leaveName, char const *enterName);
    static void adjustForLostBlocks(char const *expectingName);

    // reconstruction-only
    static void generateReport();
    static void setDisplayPercentageMinimum(int percentage);          // inline store in the original
    static int  getDisplayPercentageMinimum();
    static bool isEnabled();                                          // ms_enabled
    static bool getDesiredEnabled();
    static int  getStackDepth();
    static void setMultisiteCallerSummary(bool enabled);              // toggled by DebugKey 5 in the original; the key stub never fires
    static void requestRootToggle();
    static void reset();                                              // full state reset (test isolation); does not touch the exit chain
};

class ProfilerBlock
{
public:
    explicit ProfilerBlock(char const *name) : m_name(name) {}
    void enter() { Profiler::enter(m_name); }
    void leave() { Profiler::leave(m_name); }
    void transfer(char const *newName) { Profiler::transfer(m_name, newName); m_name = newName; }
    void adjustForLostBlocks() { Profiler::adjustForLostBlocks(m_name); }
private:
    ProfilerBlock();
    ProfilerBlock(ProfilerBlock const &);
    ProfilerBlock &operator=(ProfilerBlock const &);
    char const *m_name;
};

class ProfilerAutoBlock
{
public:
    explicit ProfilerAutoBlock(char const *name) : m_profilerBlock(name) { m_profilerBlock.enter(); }
    ~ProfilerAutoBlock() { m_profilerBlock.leave(); }
    void transfer(char const *name) { m_profilerBlock.transfer(name); }
private:
    ProfilerAutoBlock();
    ProfilerAutoBlock(ProfilerAutoBlock const &);
    ProfilerAutoBlock &operator=(ProfilerAutoBlock const &);
    ProfilerBlock m_profilerBlock;
};

class ProfilerAutoBlockCheck
{
public:
    explicit ProfilerAutoBlockCheck(char const *name) : m_profilerBlock(name) { m_profilerBlock.enter(); }
    ~ProfilerAutoBlockCheck() { m_profilerBlock.adjustForLostBlocks(); m_profilerBlock.leave(); }
    void transfer(char const *name) { m_profilerBlock.transfer(name); }
private:
    ProfilerAutoBlockCheck();
    ProfilerAutoBlockCheck(ProfilerAutoBlockCheck const &);
    ProfilerAutoBlockCheck &operator=(ProfilerAutoBlockCheck const &);
    ProfilerBlock m_profilerBlock;
};

#endif
