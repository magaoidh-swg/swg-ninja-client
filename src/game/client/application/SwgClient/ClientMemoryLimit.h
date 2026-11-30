// the memory limit WinMain sets first
// ClientMemoryLimit.h
//
#ifndef SWG_SWGCLIENT_CLIENTMEMORYLIMIT_H
#define SWG_SWGCLIENT_CLIENTMEMORYLIMIT_H

#include <cstdint>

namespace ClientMemoryLimit
{
    // without the system call: `value` is what GetEnvironmentVariableA wrote, `length` its return value.  True and `megabytes` set when it is a limit.
    bool parseEnvironmentValue(const char *value, uint32_t length, int &megabytes);
    // without the system call: the limit for a MEMORYSTATUS::dwTotalPhys
    int selectFromPhysicalMemory(uint32_t totalPhysicalBytes);

    // reads SWGCLIENT_MEMORY_SIZE_MB, sets the limit when it is valid
    bool installFromEnvironment();
    // GlobalMemoryStatus, sets the limit
    void installFromPhysicalMemory();
    // the original's first two statements: the environment variable, else the physical memory
    void install();
}

#endif
