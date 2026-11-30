// CrashTrace.h -- TEST-ONLY: prints the call stack of an access violation (DbgHelp) so a failing real-page construction names the function.
#ifndef SWG_TESTS_GROUNDHUD_CRASHTRACE_H
#define SWG_TESTS_GROUNDHUD_CRASHTRACE_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <dbghelp.h>

#include <cstdio>

#pragma comment(lib, "dbghelp.lib")

namespace CrashTrace
{
    inline LONG WINAPI filter(EXCEPTION_POINTERS *info)
    {
        HANDLE process = GetCurrentProcess();
        SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
        SymInitialize(process, nullptr, TRUE);
        std::printf("CRASH: exception %08lx at %p\n", info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress);
        STACKFRAME64 frame = {};
        CONTEXT *context = info->ContextRecord;
        frame.AddrPC.Offset = context->Eip;
        frame.AddrPC.Mode = AddrModeFlat;
        frame.AddrFrame.Offset = context->Ebp;
        frame.AddrFrame.Mode = AddrModeFlat;
        frame.AddrStack.Offset = context->Esp;
        frame.AddrStack.Mode = AddrModeFlat;
        for (int i = 0; i < 40; ++i)
        {
            if (!StackWalk64(IMAGE_FILE_MACHINE_I386, process, GetCurrentThread(), &frame, context, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr))
                break;
            char buffer[sizeof(SYMBOL_INFO) + 256] = {};
            SYMBOL_INFO *symbol = reinterpret_cast<SYMBOL_INFO *>(buffer);
            symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
            symbol->MaxNameLen = 255;
            DWORD64 displacement = 0;
            if (SymFromAddr(process, frame.AddrPC.Offset, &displacement, symbol))
                std::printf("  #%d %s +0x%llx\n", i, symbol->Name, static_cast<unsigned long long>(displacement));
            else
                std::printf("  #%d 0x%llx\n", i, static_cast<unsigned long long>(frame.AddrPC.Offset));
        }
        std::fflush(stdout);
        return EXCEPTION_EXECUTE_HANDLER;
    }
    inline void install() { SetUnhandledExceptionFilter(&filter); }
}

#endif
