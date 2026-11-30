// CallStackCollector.cpp -- see CallStackCollector.h.
#include "CallStackCollector.h"

#include "CrcStrings.h"
#include "DebugFlags.h"
#include "DebugHelp.h"
#include "ExitChain.h"
#include "Report.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <vector>

namespace
{
    const int kDesiredCallStackDepth = 24;
    // the original macro "CALLSTACK_DEPTH" is DESIRED_CALLSTACK_DEPTH + 2 without parentheses: sizeof(uint32) * CALLSTACK_DEPTH == 4 * 24 + 2
    const int kCallStackDepth = kDesiredCallStackDepth + 2;                 // entries really sampled / allocated (26)
    const size_t kCallStackBytes = sizeof(uint32_t) * kDesiredCallStackDepth + 2;   // 98: bytes hashed and copied

    struct CallStackEntry
    {
        uint32_t *m_callStack;
        int       m_calls;
        static bool compare(CallStackEntry const *a, CallStackEntry const *b) { return b->m_calls < a->m_calls; }
    };

    class Node
    {
    public:
        explicit Node(char const *name) : m_name(name, false), m_callStackEntryMap() {}
        ~Node()
        {
            for (std::map<uint32_t, CallStackEntry>::iterator iter = m_callStackEntryMap.begin(); iter != m_callStackEntryMap.end(); ++iter)
                delete[] iter->second.m_callStack;
        }
        CrcString const &getName() const { return m_name; }
        void addCallStack(uint32_t *callStack);
        void debugReport() const;
    private:
        Node(Node const &);
        Node &operator=(Node const &);
        PersistentCrcString m_name;
        std::map<uint32_t, CallStackEntry> m_callStackEntryMap;
    };

    struct LessPointerComparator
    {
        bool operator()(CrcString const *lhs, CrcString const *rhs) const { return *lhs < *rhs; }
    };

    typedef std::map<CrcString const *, Node *, LessPointerComparator> NodeMap;
    NodeMap ms_nodeMap;
    bool ms_debugReport = false;
    bool ms_enabled = false;
    bool ms_clear = false;
    CallStackCollector::Platform ms_platform = {};

    void doGetCallStack(uint32_t *callStack, int size)
    {
        if (ms_platform.getCallStack)
            ms_platform.getCallStack(callStack, size);
        else
            DebugHelp::getCallStack(callStack, size);
    }
    bool doLookupAddress(uint32_t address, char *libName, char *fileName, int fileNameLength, int &line)
    {
        if (ms_platform.lookupAddress)
            return ms_platform.lookupAddress(address, libName, fileName, fileNameLength, line);
        return DebugHelp::lookupAddress(address, libName, fileName, fileNameLength, line);
    }

    void Node::addCallStack(uint32_t *callStack)
    {
        const uint32_t crc = CrcString::rawCrc(reinterpret_cast<const unsigned char *>(callStack), static_cast<int>(kCallStackBytes));

        std::map<uint32_t, CallStackEntry>::iterator iter = m_callStackEntryMap.find(crc);
        if (iter != m_callStackEntryMap.end())
        {
            ++iter->second.m_calls;
        }
        else
        {
            uint32_t *const newCallStack = new uint32_t[kCallStackDepth]();
            std::memcpy(newCallStack, callStack, kCallStackBytes);
            CallStackEntry callStackEntry;
            callStackEntry.m_callStack = newCallStack;
            callStackEntry.m_calls = 1;
            m_callStackEntryMap.insert(std::make_pair(crc, callStackEntry));
        }
    }

    void Node::debugReport() const
    {
        // the top 3 entries per node
        std::vector<CallStackEntry const *> callStackEntryList;
        for (std::map<uint32_t, CallStackEntry>::const_iterator iter = m_callStackEntryMap.begin(); iter != m_callStackEntryMap.end(); ++iter)
            callStackEntryList.push_back(&iter->second);
        std::stable_sort(callStackEntryList.begin(), callStackEntryList.end(), CallStackEntry::compare);

        const size_t maximumNumberOfPrintedEntries = 3;
        for (size_t i = 0; i < std::min(maximumNumberOfPrintedEntries, callStackEntryList.size()); ++i)
        {
            CallStackEntry const *const callStackEntry = callStackEntryList[i];
            char libName[256];
            char fileName[256];
            int line = 0;

            Report::setFlags(Report::RF_log);
            Report::printf("CallStackCollector(%s:%i) callstack called %d times\n", m_name.getString(), static_cast<int>(i), callStackEntry->m_calls);
            for (size_t j = 2; j < static_cast<size_t>(kCallStackDepth); ++j)
            {
                if (doLookupAddress(callStackEntry->m_callStack[j], libName, fileName, static_cast<int>(sizeof(fileName)), line))
                {
                    Report::setFlags(Report::RF_log);
                    Report::printf("  %s(%d) : caller %d\n", fileName, line, static_cast<int>(j - 1));
                }
                else
                {
                    Report::setFlags(Report::RF_log);
                    Report::printf("  unknown(0x%08X) : caller %d\n", static_cast<int>(callStackEntry->m_callStack[j]), static_cast<int>(j - 1));
                }
            }
        }
    }
}

void CallStackCollector::install()
{
    DebugFlags::registerFlag(ms_enabled, "SharedDebug/CallStackCollector", "enabled");
    DebugFlags::registerFlag(ms_debugReport, "SharedDebug/CallStackCollector", "debugReport", &CallStackCollector::debugReport, 0);
    DebugFlags::registerFlag(ms_clear, "SharedDebug/CallStackCollector", "clear");
    ExitChain::add(&CallStackCollector::remove, "CallStackCollectorNamespace::remove", 0, false);
}

void CallStackCollector::sample(char const *name)
{
    if (ms_clear)
        clear();

    if (!ms_enabled)
        return;

    Node *node = nullptr;
    ConstCharCrcString const crcName(name);
    NodeMap::iterator iter = ms_nodeMap.find(&crcName);
    if (iter != ms_nodeMap.end())
        node = iter->second;
    else
    {
        node = new Node(name);
        ms_nodeMap.insert(std::make_pair(&node->getName(), node));
    }

    uint32_t callStack[kCallStackDepth];
    doGetCallStack(&callStack[0], kCallStackDepth);
    node->addCallStack(&callStack[0]);
}

void CallStackCollector::remove()
{
    DebugFlags::unregisterFlag(ms_debugReport);
    clear();
}

void CallStackCollector::clear()
{
    for (NodeMap::iterator iter = ms_nodeMap.begin(); iter != ms_nodeMap.end(); ++iter)
        delete iter->second;
    ms_nodeMap.clear();
    ms_clear = false;
}

void CallStackCollector::debugReport()
{
    if (ms_debugReport)
    {
        for (NodeMap::iterator iter = ms_nodeMap.begin(); iter != ms_nodeMap.end(); ++iter)
            iter->second->debugReport();
        ms_debugReport = false;
    }
}

int  CallStackCollector::getNumberOfNodes() { return static_cast<int>(ms_nodeMap.size()); }
bool CallStackCollector::isEnabled() { return ms_enabled; }
void CallStackCollector::setEnabled(bool enabled) { ms_enabled = enabled; }
void CallStackCollector::setPlatform(Platform const *platform) { ms_platform = platform ? *platform : Platform(); }
