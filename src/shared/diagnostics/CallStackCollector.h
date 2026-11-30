// CallStackCollector.h -- sharedDebug CallStackCollector: samples the call stack at named sites and reports the most frequent stacks.
#ifndef SWG_DIAGNOSTICS_CALLSTACKCOLLECTOR_H
#define SWG_DIAGNOSTICS_CALLSTACKCOLLECTOR_H

#include <cstdint>

class CallStackCollector
{
public:
    static void install();
    static void sample(char const *name);

    // reconstruction-only
    static void clear();
    static void remove();
    static void debugReport();
    static int  getNumberOfNodes();
    static bool isEnabled();
    static void setEnabled(bool enabled);

    // test seams: replace DebugHelp::getCallStack / lookupAddress
    struct Platform
    {
        void (*getCallStack)(uint32_t *callStack, int sizeOfCallStack);
        bool (*lookupAddress)(uint32_t address, char *libName, char *fileName, int fileNameLength, int &line);
    };
    static void setPlatform(Platform const *platform);
};

#endif
