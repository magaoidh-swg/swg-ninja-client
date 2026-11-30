// Profiler.cpp -- per-frame block timer with a text report (see Profiler.h).
//
// Model:
//   * a frame is the time between the outermost enter and its leave; each distinct (parent, name) pair of a frame gets one Record that
//     sums its calls and its time.  Two record lists alternate: the frame being measured and the last complete frame.
//   * the report walks the last frame's records as a tree; branches the user can open or close are mirrored by a tree of Toggle
//     nodes that survives from frame to frame (matched by the block name pointer) and carries the selection.
#include "Profiler.h"

#include "DebugFlags.h"
#include "DebugKey.h"
#include "DiagnosticsConfig.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "ProfilerTimer.h"
#include "Report.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    using Ticks = ProfilerTimer::Type;

    // one block of one frame (0x20 bytes in the original: name, parent, child indices, calls, int64 time)
    struct Record
    {
        const char *name = nullptr;
        int parent = -1;
        std::vector<int> children;
        int calls = 0;
        Ticks time = 0;
    };
    using Frame = std::vector<Record>;

    // An openable branch of the report (0x14 bytes in the original: name, children, expanded, visible).
    class Toggle
    {
    public:
        explicit Toggle(const char *name) : m_name(name) {}
        ~Toggle();
        Toggle(const Toggle &) = delete;
        Toggle &operator=(const Toggle &) = delete;

        const char *name() const { return m_name; }
        bool open() const;
        void setOpen(bool open) { m_open = open; }
        void flipOpen() { m_open = !m_open; }

        void hideChildren();
        Toggle *childFor(const char *name);
        bool dropHiddenChildren();                 // true when the selected node was among them

    private:
        const char *m_name;
        std::vector<Toggle *> m_children;
        bool m_open = false;
        bool m_seen = true;
    };

    // all of the module's state
    struct State
    {
        Frame frameA;                        // the measured frame after install
        Frame frameB;                        // the last frame after install
        Frame *measuring = nullptr;
        Frame *finished = nullptr;
        std::vector<int> open;               // indices of the blocks entered and not yet left
        int depth = 0;                       // enter / leave nesting, counted even while disabled

        std::string text;                    // the report, NUL-terminated; empty = must be generated
        Ticks timeDivisor = 1;
        Ticks percentDivisor = 1;
        Ticks frequency = 0;
        int percentMinimum = 0;

        const char *rootName = nullptr;      // report starts at this block when set
        Toggle *rootToggle = nullptr;
        Toggle *selected = nullptr;
        Toggle *beforeSelected = nullptr;
        Toggle *afterSelected = nullptr;
        Toggle *previous = nullptr;
        bool selectedDestroyed = false;

        bool enabled = true;                 // taken from desiredEnabled at the start of a frame
        bool desiredEnabled = true;
        bool debugKeys = false;
        bool reportFlag = false;
        bool logNextReport = false;
        bool expandAll = false;
        bool multisite = false;
        bool toggleRoot = false;
        bool moveUp = false;
        bool moveDown = false;
        bool expand = false;
        bool collapse = false;
        bool toggle = false;

        std::vector<const Record *> byName;  // scratch list of the multisite summary
    };

    State g;

    // ------------------------------------------------------------------

    Toggle::~Toggle()
    {
        if (this == g.selected)
            g.selectedDestroyed = true;
        while (!m_children.empty())
        {
            Toggle *const last = m_children.back();
            m_children.pop_back();
            delete last;
        }
    }

    bool Toggle::open() const
    {
        return m_open || g.expandAll;
    }

    void Toggle::hideChildren()
    {
        for (Toggle *child : m_children)
            child->m_seen = false;
    }

    Toggle *Toggle::childFor(const char *name)
    {
        for (Toggle *child : m_children)
        {
            if (child->m_name == name)
            {
                child->m_seen = true;
                return child;
            }
        }
        m_children.push_back(new Toggle(name));
        return m_children.back();
    }

    bool Toggle::dropHiddenChildren()
    {
        std::size_t index = 0;
        while (index < m_children.size())
        {
            Toggle *const child = m_children[index];
            if (child->m_seen)
            {
                ++index;
                continue;
            }
            delete child;
            m_children.erase(m_children.begin() + static_cast<std::ptrdiff_t>(index));
        }
        const bool hit = g.selectedDestroyed;
        g.selectedDestroyed = false;
        return hit;
    }

    // ------------------------------------------------------------------
    // report text

    void appendText(const char *text)
    {
        g.text.append(text);
    }

    // a field of `width` blanks; the number is written into it from the right until the digits or the field run out
    void appendNumber(int width, int value)
    {
        g.text.append(static_cast<std::size_t>(width > 0 ? width : 0), ' ');
        std::size_t at = g.text.size();
        for (;;)
        {
            g.text[--at] = static_cast<char>('0' + value % 10);
            value /= 10;
            if (--width == 0 || value == 0)
                return;
        }
    }

    // "<indent><ticks:7> <percent:3>% <calls:8> <mark><mark><name>\n"; skipped (false) under the percentage minimum
    bool appendLine(int indent, Ticks time, int calls, bool branch, bool opened, bool chosen, const char *name)
    {
        const int percent = static_cast<int>(time / g.percentDivisor);
        if (percent < g.percentMinimum)
            return false;
        const int ticks = static_cast<int>(time / g.timeDivisor);

        g.text.append(static_cast<std::size_t>(indent > 0 ? indent : 0), ' ');
        appendNumber(7, ticks);
        g.text += ' ';
        appendNumber(3, percent);
        g.text += "% ";
        appendNumber(8, calls);
        g.text += ' ';
        g.text += branch ? (opened ? '-' : '+') : ' ';
        g.text += (branch && chosen) ? '>' : ' ';
        appendText(name);
        g.text += '\n';
        return true;
    }

    // one record and (when its toggle is open) its children.  Above the chosen root nothing is printed, but the walk still
    // goes through the toggles so that the root can be found.
    void reportRecord(const char *rootName, int indent, const Record &record, Toggle *toggle)
    {
        if (rootName == record.name)
            rootName = nullptr;
        if (rootName == nullptr)
        {
            const bool opened = toggle != nullptr && toggle->open();
            if (!appendLine(indent, record.time, record.calls, toggle != nullptr, opened, toggle == g.selected, record.name))
                return;
        }
        if (toggle == nullptr)
            return;

        // the neighbours of the selection, for moving it up or down
        if (toggle == g.selected)
            g.beforeSelected = g.previous;
        if (!record.children.empty())
        {
            if (g.previous == g.selected)
                g.afterSelected = toggle;
            g.previous = toggle;
        }

        toggle->hideChildren();
        if (rootName == nullptr)
            indent += 2;
        if (toggle->open())
        {
            for (const int index : record.children)
            {
                const Record &child = (*g.finished)[static_cast<std::size_t>(index)];
                Toggle *const childToggle = child.children.empty() ? nullptr : toggle->childFor(child.name);
                reportRecord(rootName, indent, child, childToggle);
            }
        }
        if (toggle->dropHiddenChildren())
            g.selected = toggle;
    }

    // the DebugKey actions of the report (the retail key stub never reports a press)
    void pollDebugKeys()
    {
        const auto clampPercent = [](int value) { return value < 0 ? 0 : (value > 100 ? 100 : value); };
        if (DebugKey::isPressed(1))
            g.desiredEnabled = !g.desiredEnabled;
        if (DebugKey::isPressed(2))
            g.logNextReport = true;
        if (DebugKey::isPressed(3))
            g.expandAll = !g.expandAll;
        if (DebugKey::isPressed(4))
            g.toggleRoot = true;
        if (DebugKey::isPressed(5))
            g.multisite = !g.multisite;
        if (DebugKey::isPressed(6))
            g.percentMinimum = clampPercent(g.percentMinimum - 1);
        if (DebugKey::isPressed(7))
            g.percentMinimum = clampPercent(g.percentMinimum + 1);
        if (DebugKey::isPressed(8))
            Profiler::selectionMoveUp();
        if (DebugKey::isPressed(9))
            Profiler::selectionMoveDown();
        if (DebugKey::isPressed(0))
            Profiler::selectionToggleExpanded();
    }

    // the tree part of generateReport and the selection requests queued since the last report
    void reportTree()
    {
        if (g.debugKeys)
            pollDebugKeys();

        // about a million ticks per second, and the frame's total as 100 percent (a zero quotient becomes 1)
        g.timeDivisor = g.frequency / 1000000;
        if (g.timeDivisor == 0)
            g.timeDivisor = 1;
        g.percentDivisor = (*g.finished)[0].time / 100;
        if (g.percentDivisor == 0)
            g.percentDivisor = 1;

        appendText("Profiler (min ");
        appendNumber(3, g.percentMinimum);
        appendText("%):\n");

        const Record &frameRoot = (*g.finished)[0];
        g.rootToggle->hideChildren();
        g.rootToggle->childFor(frameRoot.name);
        g.previous = nullptr;
        g.beforeSelected = nullptr;
        g.afterSelected = nullptr;
        reportRecord(g.rootName, 0, frameRoot, g.rootToggle);
        if (g.rootToggle->dropHiddenChildren())
            g.selected = g.rootToggle;

        if (g.toggleRoot)
        {
            g.rootName = g.rootName == nullptr ? g.selected->name() : nullptr;
            g.toggleRoot = false;
        }
        if (g.moveUp)
        {
            if (g.beforeSelected != nullptr)
                g.selected = g.beforeSelected;
            g.moveUp = false;
        }
        if (g.moveDown)
        {
            if (g.afterSelected != nullptr)
                g.selected = g.afterSelected;
            g.moveDown = false;
        }
        if (g.expand)
        {
            g.selected->setOpen(true);
            g.expand = false;
        }
        if (g.collapse)
        {
            g.selected->setOpen(false);
            g.collapse = false;
        }
        if (g.toggle)
        {
            g.selected->flipOpen();
            g.toggle = false;
        }
    }

    // the multisite part of generateReport: blocks entered from more than one place, summed per name.  The original sorts the records
    // by name pointer (introsort); only the grouping of equal names matters for the output.
    void reportMultisite()
    {
        g.byName.clear();
        for (const Record &record : *g.finished)
            g.byName.push_back(&record);
        std::sort(g.byName.begin(), g.byName.end(), [](const Record *lhs, const Record *rhs) {
            return reinterpret_cast<std::uintptr_t>(lhs->name) < reinterpret_cast<std::uintptr_t>(rhs->name);
        });

        appendText("Multisite entries:\n");
        std::size_t first = 0;
        while (first < g.byName.size())   // the original's do/while would also read an empty list
        {
            const char *const name = g.byName[first]->name;
            int calls = g.byName[first]->calls;
            Ticks time = g.byName[first]->time;
            std::size_t next = first + 1;
            for (; next < g.byName.size() && g.byName[next]->name == name; ++next)
            {
                calls += g.byName[next]->calls;
                time += g.byName[next]->time;
            }
            if (next - first > 1)
                appendLine(2, time, calls, false, false, false, name);
            first = next;
        }
    }

    // the start time is subtracted now and the end time added by leave
    void blockEnter(const char *name, Ticks now)
    {
        if (g.depth == 0)
        {
            g.enabled = g.desiredEnabled;
            if (!g.enabled)
                g.text.assign(1, '\0');
        }
        ++g.depth;
        if (!g.enabled)
            return;

        Frame &frame = *g.measuring;
        int index = -1;
        if (!g.open.empty())
        {
            for (const int child : frame[static_cast<std::size_t>(g.open.back())].children)
            {
                if (frame[static_cast<std::size_t>(child)].name == name)
                {
                    index = child;
                    break;
                }
            }
        }
        if (index < 0)
        {
            // first call of this block from this parent in the frame
            index = static_cast<int>(frame.size());
            frame.emplace_back();
            Record &fresh = frame.back();
            fresh.name = name;
            if (!g.open.empty())
            {
                fresh.parent = g.open.back();
                frame[static_cast<std::size_t>(fresh.parent)].children.push_back(index);
            }
        }

        Record &record = frame[static_cast<std::size_t>(index)];
        ++record.calls;
        record.time -= now;
        g.open.push_back(index);
    }

    // leaving the outermost block ends the frame
    void blockLeave(const char *name, Ticks now)
    {
        if (!g.enabled)
            return;
        if (g.open.empty())
        {
            Warning("Profiler::leave stack underflow leaving %s", name);
            return;
        }

        --g.depth;
        Record &record = (*g.measuring)[static_cast<std::size_t>(g.open.back())];
        g.open.pop_back();
        if (!g.open.empty())
        {
            record.time += now;
            return;
        }

        ProfilerTimer::getCalibratedTime(now, g.frequency);
        record.time += now;
        g.text.clear();
        std::swap(g.measuring, g.finished);
        g.measuring->clear();
    }

    // true when `prefix` starts `text`, ignoring case
    bool startsWithNoCase(const char *prefix, const char *text)
    {
        for (; *prefix != '\0' && *text != '\0'; ++prefix, ++text)
            if (std::tolower(static_cast<unsigned char>(*prefix)) != std::tolower(static_cast<unsigned char>(*text)))
                break;
        return *prefix == '\0';
    }

    void forgetToggles()
    {
        delete g.rootToggle;
        g.rootToggle = nullptr;
        g.beforeSelected = nullptr;
        g.selected = nullptr;
        g.afterSelected = nullptr;
        g.previous = nullptr;
        g.measuring = nullptr;
        g.finished = nullptr;
    }
}

// ======================================================================

void Profiler::install()
{
    ExitChain::add(Profiler::remove, "Profiler::remove", 0, false);
    g.measuring = &g.frameA;
    g.finished = &g.frameB;
    g.rootToggle = new Toggle(nullptr);
    g.rootToggle->setOpen(true);
    g.selected = g.rootToggle;
}

void Profiler::remove()
{
    forgetToggles();
}

void Profiler::registerDebugFlags(const ConfigFile *config)
{
    static const char *const kSection = "SharedDebug/Profiler";
    DebugKey::registerFlag(g.debugKeys, "profiler");
    DebugFlags::registerFlag(g.reportFlag, kSection, "report", printLastFrameData, 0);
    DebugFlags::registerFlag(g.desiredEnabled, kSection, "enabled");
    DebugFlags::registerFlag(g.logNextReport, kSection, "logNextReport");
    DebugFlags::registerFlag(g.expandAll, kSection, "temporaryExpandAll");
    g.percentMinimum = DiagnosticsConfig::getKeyInt(config, kSection, "displayPercentageMinimum", 0);
}

void Profiler::enable(bool enabled)
{
    g.desiredEnabled = enabled;
}

void Profiler::enableProfilerOutput(bool enabled)
{
    g.reportFlag = enabled;
}

// appends the report of the last frame (and the multisite summary when asked) and terminates the text
void Profiler::generateReport()
{
    if (!g.finished->empty())
        reportTree();
    if (g.multisite)
        reportMultisite();
    g.text += '\0';
}

const char *Profiler::getLastFrameData()
{
    if (g.text.empty())
        generateReport();
    return g.text.data();
}

void Profiler::printLastFrameData()
{
    if (g.text.empty())
        generateReport();
    Report::setFlags(Report::RF_print | (g.logNextReport ? Report::RF_log : 0));
    Report::puts(g.text.data());
    g.logNextReport = false;
}

// requests applied by the next report
void Profiler::selectionMoveUp()
{
    g.moveUp = true;
}

void Profiler::selectionMoveDown()
{
    g.moveDown = true;
}

void Profiler::selectionExpand()
{
    g.expand = true;
}

void Profiler::selectionCollapse()
{
    g.collapse = true;
}

void Profiler::selectionToggleExpanded()
{
    g.toggle = true;
}

void Profiler::setTemporaryExpandAll(bool temporaryExpandAll)
{
    g.expandAll = temporaryExpandAll;
}

// console words, case-insensitive; "displayMinimum <n>" sets the percentage minimum
void Profiler::handleOperation(char const *operation)
{
    struct Word
    {
        const char *text;
        void (*apply)();
    };
    static const Word kWords[] = {
        { "up", [] { selectionMoveUp(); } },
        { "down", [] { selectionMoveDown(); } },
        { "toggle", [] { selectionToggleExpanded(); } },
        { "expand", [] { selectionExpand(); } },
        { "collapse", [] { selectionCollapse(); } },
        { "enable", [] { enable(true); } },
        { "disable", [] { enable(false); } },
        { "enableOutput", [] { enableProfilerOutput(true); } },
        { "disableOutput", [] { enableProfilerOutput(false); } },
        { "showAll", [] { setTemporaryExpandAll(true); } },
        { "showNormal", [] { setTemporaryExpandAll(false); } },
    };
    for (const Word &word : kWords)
    {
        if (_stricmp(operation, word.text) == 0)
        {
            word.apply();
            return;
        }
    }
    if (startsWithNoCase("displayMinimum", operation))
    {
        const char *const blank = std::strchr(operation, ' ');
        if (blank != nullptr)
            g.percentMinimum = std::atoi(blank + 1);
    }
}

void Profiler::enter(char const *name)
{
    Ticks now;
    ProfilerTimer::getTime(now);
    blockEnter(name, now);
}

void Profiler::leave(char const *name)
{
    Ticks now;
    ProfilerTimer::getTime(now);
    blockLeave(name, now);
}

void Profiler::transfer(char const *leaveName, char const *enterName)   // one time stamp for both
{
    Ticks now;
    ProfilerTimer::getTime(now);
    blockLeave(leaveName, now);
    blockEnter(enterName, now);
}

// the retail build only keeps the search for the expected block among the open ones; nothing is done with the result
void Profiler::adjustForLostBlocks(char const *expectingName)
{
    if (g.open.empty() || (*g.measuring)[static_cast<std::size_t>(g.open.back())].name == expectingName)
        return;
    for (int depth = static_cast<int>(g.open.size()) - 2; depth >= 0; --depth)
        if ((*g.measuring)[static_cast<std::size_t>(g.open[static_cast<std::size_t>(depth)])].name == expectingName)
            break;
}

void Profiler::setDisplayPercentageMinimum(int percentage)
{
    g.percentMinimum = percentage;
}

int Profiler::getDisplayPercentageMinimum()
{
    return g.percentMinimum;
}

bool Profiler::isEnabled()
{
    return g.enabled;
}

bool Profiler::getDesiredEnabled()
{
    return g.desiredEnabled;
}

int Profiler::getStackDepth()
{
    return g.depth;
}

void Profiler::setMultisiteCallerSummary(bool enabled)
{
    g.multisite = enabled;
}

void Profiler::requestRootToggle()
{
    g.toggleRoot = true;
}

// test isolation: back to the state before install (the exit chain is left alone)
void Profiler::reset()
{
    forgetToggles();
    g.selectedDestroyed = false;
    g.frameA.clear();
    g.frameB.clear();
    g.open.clear();
    g.byName.clear();
    g.text.clear();
    g.rootName = nullptr;
    g.timeDivisor = 1;
    g.percentDivisor = 1;
    g.frequency = 0;
    g.enabled = true;
    g.desiredEnabled = true;
    g.debugKeys = false;
    g.reportFlag = false;
    g.logNextReport = false;
    g.expandAll = false;
    g.multisite = false;
    g.toggleRoot = false;
    g.moveUp = false;
    g.moveDown = false;
    g.expand = false;
    g.collapse = false;
    g.toggle = false;
    g.percentMinimum = 0;
    g.depth = 0;
}
