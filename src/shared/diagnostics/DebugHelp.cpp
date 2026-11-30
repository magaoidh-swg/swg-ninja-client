// DebugHelp.cpp -- see DebugHelp.h.
#include "DebugHelp.h"

#include "Fatal.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdio>
#include <cstring>

namespace
{
    // The retail code predates StackWalk64: it uses the 32-bit DbgHelp structures.  They are declared here (instead of through <dbghelp.h>,
    // which maps the plain names onto the 64-bit variants in modern SDKs) with the sizes the binary passes in SizeOfStruct.
    struct Address32
    {
        DWORD Offset;
        WORD  Segment;
        DWORD Mode;          // 3 == AddrModeFlat
    };
    struct StackFrame32     // 0xa4 bytes (0x29 dwords zeroed)
    {
        Address32 AddrPC;
        Address32 AddrReturn;
        Address32 AddrFrame;
        Address32 AddrStack;
        PVOID     FuncTableEntry;
        DWORD     Params[4];
        BOOL      Far;
        BOOL      Virtual;
        DWORD     Reserved[3];
        BYTE      KdHelp[0x4c];          // KDHELP of the 32-bit SDK the client was built with
    };
    static_assert(sizeof(void *) != 4 || sizeof(StackFrame32) == 0xa4, "STACKFRAME is 0xa4 bytes (0x29 dwords zeroed)");
    struct ImageHlpSymbol32  // IMAGEHLP_SYMBOL with room for 0x100 name characters
    {
        DWORD SizeOfStruct;   // 0x18
        DWORD Address;
        DWORD Size;
        DWORD Flags;
        DWORD MaxNameLength;  // 0x100
        CHAR  Name[0x100];
    };
    struct ImageHlpLine32    // IMAGEHLP_LINE, 0x14 bytes
    {
        DWORD  SizeOfStruct;  // 0x14
        PVOID  Key;
        DWORD  LineNumber;
        PCHAR  FileName;
        DWORD  Address;
    };
    struct MiniDumpExceptionInformation32
    {
        DWORD                 ThreadId;
        _EXCEPTION_POINTERS  *ExceptionPointers;
        BOOL                  ClientPointers;
    };

    typedef DWORD (WINAPI *SymSetOptionsFP)(DWORD);
    typedef BOOL  (WINAPI *SymInitializeFP)(HANDLE, PSTR, BOOL);
    typedef BOOL  (WINAPI *SymCleanupFP)(HANDLE);
    typedef BOOL  (WINAPI *StackWalkFP)(DWORD, HANDLE, HANDLE, void *, PVOID, void *, void *, void *, void *);
    typedef BOOL  (WINAPI *SymGetModuleInfoFP)(HANDLE, DWORD, void *);
    typedef DWORD (WINAPI *SymLoadModuleFP)(HANDLE, HANDLE, PSTR, PSTR, DWORD, DWORD);
    typedef BOOL  (WINAPI *SymGetSymFromAddrFP)(HANDLE, DWORD, PDWORD, void *);
    typedef BOOL  (WINAPI *SymGetLineFromAddrFP)(HANDLE, DWORD, PDWORD, void *);
    typedef PVOID (WINAPI *SymFunctionTableAccessFP)(HANDLE, DWORD);
    typedef DWORD (WINAPI *SymGetModuleBaseFP)(HANDLE, DWORD);
    typedef BOOL  (WINAPI *EnumerateLoadedModulesFP)(HANDLE, void *, PVOID);
    typedef BOOL  (WINAPI *MiniDumpWriteDumpFP)(HANDLE, DWORD, HANDLE, DWORD, void *, void *, void *);

    HMODULE                  ms_library = nullptr;
    HANDLE                   ms_process = nullptr;
    SymSetOptionsFP          ms_symSetOptions = nullptr;
    SymInitializeFP          ms_symInitialize = nullptr;
    SymCleanupFP             ms_symCleanup = nullptr;
    StackWalkFP              ms_stackWalk = nullptr;
    SymGetModuleInfoFP       ms_symGetModuleInfo = nullptr;
    SymLoadModuleFP          ms_symLoadModule = nullptr;
    SymGetSymFromAddrFP      ms_symGetSymFromAddr = nullptr;
    SymGetLineFromAddrFP     ms_symGetLineFromAddr = nullptr;
    SymFunctionTableAccessFP ms_symFunctionTableAccess = nullptr;
    SymGetModuleBaseFP       ms_symGetModuleBase = nullptr;
    FARPROC                  ms_symEnumerateModules = nullptr;
    EnumerateLoadedModulesFP ms_enumerateLoadedModules = nullptr;
    MiniDumpWriteDumpFP      ms_miniDumpWriteDump = nullptr;

    struct CallbackData
    {
        const char *name;
        bool        loaded;
    };

    BOOL CALLBACK loadSymbolsForDllCallback(PSTR moduleName, DWORD moduleBase, ULONG moduleSize, PVOID userContext)
    {
        if (!ms_library)
            return FALSE;
        CallbackData *data = static_cast<CallbackData *>(userContext);
        if (_stricmp(moduleName, data->name) == 0)
        {
            if (ms_symLoadModule(ms_process, nullptr, moduleName, nullptr, moduleBase, moduleSize) != 0)
            {
                data->loaded = true;
                return FALSE;
            }
        }
        return TRUE;
    }
}

bool DebugHelp::isInstalled() { return ms_library != nullptr; }

void DebugHelp::install()
{
    ms_library = LoadLibraryA("DbgHelp.dll");
    if (ms_library)
    {
        ms_process = GetCurrentProcess();
        ms_symSetOptions = reinterpret_cast<SymSetOptionsFP>(GetProcAddress(ms_library, "SymSetOptions"));
        ms_symInitialize = reinterpret_cast<SymInitializeFP>(GetProcAddress(ms_library, "SymInitialize"));
        ms_symCleanup = reinterpret_cast<SymCleanupFP>(GetProcAddress(ms_library, "SymCleanup"));
        ms_stackWalk = reinterpret_cast<StackWalkFP>(GetProcAddress(ms_library, "StackWalk"));
        ms_symGetModuleInfo = reinterpret_cast<SymGetModuleInfoFP>(GetProcAddress(ms_library, "SymGetModuleInfo"));
        ms_symLoadModule = reinterpret_cast<SymLoadModuleFP>(GetProcAddress(ms_library, "SymLoadModule"));
        ms_symGetSymFromAddr = reinterpret_cast<SymGetSymFromAddrFP>(GetProcAddress(ms_library, "SymGetSymFromAddr"));
        ms_symGetLineFromAddr = reinterpret_cast<SymGetLineFromAddrFP>(GetProcAddress(ms_library, "SymGetLineFromAddr"));
        ms_symFunctionTableAccess = reinterpret_cast<SymFunctionTableAccessFP>(GetProcAddress(ms_library, "SymFunctionTableAccess"));
        ms_symGetModuleBase = reinterpret_cast<SymGetModuleBaseFP>(GetProcAddress(ms_library, "SymGetModuleBase"));
        ms_symEnumerateModules = GetProcAddress(ms_library, "SymEnumerateModules");
        ms_enumerateLoadedModules = reinterpret_cast<EnumerateLoadedModulesFP>(GetProcAddress(ms_library, "EnumerateLoadedModules"));
        ms_miniDumpWriteDump = reinterpret_cast<MiniDumpWriteDumpFP>(GetProcAddress(ms_library, "MiniDumpWriteDump"));

        ms_symSetOptions(0x16);

        char path[0x208];
        if (GetModuleFileNameA(nullptr, path, 0x208) == 0)
            Fatal("GetModuleFileName failed");
        char *slash = std::strrchr(path, '\\');
        if (slash)
            *slash = '\0';
        ms_symInitialize(ms_process, path, TRUE);
    }
}

void DebugHelp::remove()
{
    if (ms_library)
    {
        ms_symCleanup(ms_process);
        FreeLibrary(ms_library);
        ms_library = nullptr;
        ms_process = nullptr;
        ms_symSetOptions = nullptr;
        ms_symInitialize = nullptr;
        ms_symCleanup = nullptr;
        ms_stackWalk = nullptr;
        ms_symGetModuleInfo = nullptr;
        ms_symLoadModule = nullptr;
        ms_symGetSymFromAddr = nullptr;
        ms_symGetLineFromAddr = nullptr;
        ms_symFunctionTableAccess = nullptr;
        ms_symGetModuleBase = nullptr;
        ms_symEnumerateModules = nullptr;
        ms_enumerateLoadedModules = nullptr;
        // (the retail remove() leaves MiniDumpWriteDump dangling; clearing it is the only safe behaviour)
        ms_miniDumpWriteDump = nullptr;
    }
}

bool DebugHelp::loadSymbolsForDll(const char *name)
{
    if (!ms_library)
        return false;
    CallbackData data;
    data.name = name;
    data.loaded = false;
    ms_enumerateLoadedModules(ms_process, reinterpret_cast<void *>(&loadSymbolsForDllCallback), &data);
    return data.loaded;
}

void DebugHelp::getCallStack(uint32_t *callStack, int sizeOfCallStack)
{
    for (int i = 0; i < sizeOfCallStack; ++i)
        callStack[i] = 0;

    if (!ms_library)
        return;

    CONTEXT context;
    std::memset(&context, 0, sizeof(context));
    context.ContextFlags = 0x10007;   // CONTEXT_FULL | CONTEXT_i386
    if (GetThreadContext(GetCurrentThread(), &context))
    {
        StackFrame32 frame;
        std::memset(&frame, 0, sizeof(frame));
#if defined(_M_IX86)
        frame.AddrPC.Offset = context.Eip;
        frame.AddrFrame.Offset = context.Ebp;
        frame.AddrStack.Offset = context.Esp;
#endif
        frame.AddrPC.Mode = 3;
        frame.AddrFrame.Mode = 3;
        frame.AddrStack.Mode = 3;

        for (int i = 0; i < sizeOfCallStack; ++i)
        {
            if (ms_stackWalk(0x14c, ms_process, ms_process, &frame, &context, nullptr,
                             reinterpret_cast<void *>(ms_symFunctionTableAccess), reinterpret_cast<void *>(ms_symGetModuleBase), nullptr))
                callStack[i] = frame.AddrPC.Offset;
        }
    }
}

bool DebugHelp::lookupAddress(uint32_t address, char * /*libName*/, char *fileName, int fileNameLength, int &line)
{
    if (!ms_library)
        return false;

    DWORD moduleInfo[0x8f];
    std::memset(moduleInfo, 0, sizeof(moduleInfo));
    moduleInfo[0] = 0x23c;
    if (!ms_symGetModuleInfo(ms_process, address, moduleInfo))
        return false;

    ImageHlpSymbol32 symbol;
    std::memset(&symbol, 0, sizeof(symbol));
    symbol.SizeOfStruct = 0x18;
    symbol.Address = address;
    symbol.MaxNameLength = 0x100;
    DWORD displacement = 0;
    if (!ms_symGetSymFromAddr(ms_process, address, &displacement, &symbol))
        return false;

    ImageHlpLine32 lineInfo;
    std::memset(&lineInfo, 0, sizeof(lineInfo));
    lineInfo.SizeOfStruct = 0x14;
    displacement = 0;
    if (!ms_symGetLineFromAddr(ms_process, address, &displacement, &lineInfo))
        return false;

    std::strncpy(fileName, lineInfo.FileName, static_cast<size_t>(fileNameLength));
    line = static_cast<int>(lineInfo.LineNumber);
    return true;
}

bool DebugHelp::writeMiniDump(char const *miniDumpFileName, _EXCEPTION_POINTERS *exceptionPointers)
{
    if (!ms_miniDumpWriteDump)
        return false;

    char defaultName[0x100];
    if (!miniDumpFileName)
    {
        char program[0x200];
        if (GetModuleFileNameA(nullptr, program, 0x200) == 0)
            return false;
        char *base = std::strrchr(program, '\\');
        char *name = base ? base + 1 : program;
        char *dot = std::strchr(name, '.');
        if (dot)
            *dot = '\0';
        _snprintf(defaultName, sizeof(defaultName), "%s_%d.mdmp", name, static_cast<int>(GetCurrentProcessId()));
        defaultName[sizeof(defaultName) - 1] = '\0';
        miniDumpFileName = defaultName;
    }

    HANDLE file = CreateFileA(miniDumpFileName, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_ARCHIVE, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return false;

    MiniDumpExceptionInformation32 exception;
    MiniDumpExceptionInformation32 *exceptionParam = nullptr;
    if (exceptionPointers)
    {
        exception.ThreadId = GetCurrentThreadId();
        exception.ExceptionPointers = exceptionPointers;
        exception.ClientPointers = TRUE;
        exceptionParam = &exception;
    }
    const BOOL result = ms_miniDumpWriteDump(ms_process, GetCurrentProcessId(), file, 0, exceptionParam, nullptr, nullptr);
    CloseHandle(file);
    return result != 0;
}
