// crash_trace.h -- test helper: on an unhandled exception print the faulting address and a symbolised call stack (DbgHelp), needs a PDB next to the exe.
#ifndef SWG_PARTICLE_TESTS_CRASH_TRACE_H
#define SWG_PARTICLE_TESTS_CRASH_TRACE_H

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dbghelp.h>
#include <cstdio>

#pragma comment(lib, "dbghelp.lib")

namespace CrashTrace
{
    inline LONG WINAPI filter(EXCEPTION_POINTERS *ep)
    {
        std::printf("CRASH: exception %08lx at %p\n", ep->ExceptionRecord->ExceptionCode, ep->ExceptionRecord->ExceptionAddress);
        HANDLE process = GetCurrentProcess();
        SymInitialize(process, nullptr, TRUE);
        CONTEXT ctx = *ep->ContextRecord;
        STACKFRAME64 frame = {};
        frame.AddrPC.Offset = ctx.Eip;      frame.AddrPC.Mode = AddrModeFlat;
        frame.AddrFrame.Offset = ctx.Ebp;   frame.AddrFrame.Mode = AddrModeFlat;
        frame.AddrStack.Offset = ctx.Esp;   frame.AddrStack.Mode = AddrModeFlat;
        for (int i = 0; i < 40; ++i)
        {
            if (!StackWalk64(IMAGE_FILE_MACHINE_I386, process, GetCurrentThread(), &frame, &ctx, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr))
                break;
            char buf[sizeof(SYMBOL_INFO) + 256];
            SYMBOL_INFO *sym = reinterpret_cast<SYMBOL_INFO *>(buf);
            sym->SizeOfStruct = sizeof(SYMBOL_INFO);
            sym->MaxNameLen = 255;
            DWORD64 disp = 0;
            if (SymFromAddr(process, frame.AddrPC.Offset, &disp, sym))
                std::printf("  #%d %s+0x%llx\n", i, sym->Name, static_cast<unsigned long long>(disp));
            else
                std::printf("  #%d 0x%08llx\n", i, static_cast<unsigned long long>(frame.AddrPC.Offset));
        }
        std::fflush(stdout);
        return EXCEPTION_EXECUTE_HANDLER;
    }
    inline void install() { SetUnhandledExceptionFilter(filter); }
}

#endif
