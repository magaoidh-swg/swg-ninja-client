// DebugHelp.h -- sharedDebug DebugHelp: DbgHelp.dll loader, stack walking, address-to-source lookup, minidump writer.
#ifndef SWG_DIAGNOSTICS_DEBUGHELP_H
#define SWG_DIAGNOSTICS_DEBUGHELP_H

#include <cstdint>

struct _EXCEPTION_POINTERS;

class DebugHelp
{
public:
    static void install();
    static void remove();
    static bool loadSymbolsForDll(const char *name);
    static void getCallStack(uint32_t *callStack, int sizeOfCallStack);
    static bool lookupAddress(uint32_t address, char *libName, char *fileName, int fileNameLength, int &line);
    static bool writeMiniDump(char const *miniDumpFileName = nullptr, _EXCEPTION_POINTERS *exceptionPointers = nullptr);

    static bool isInstalled();   // != 0 (DbgHelp.dll loaded)
};

#endif
