// CrashCapture.cpp -- see CrashCapture.h for the layout of what is written.
#include "CrashCapture.h"

#include "CrashReportInformation.h"
#include "DbgHelpLock.h"
#include "ExceptionHandler.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>
#pragma warning(push)
#pragma warning(disable : 4091)
#include <dbghelp.h>
#pragma warning(pop)

#include <csignal>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <intrin.h>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

#include <crtdbg.h>

namespace
{
    // ---------------------------------------------------------------------------------------------------------------- state
    char g_logPath[MAX_PATH * 2];
    char g_dumpDirectory[MAX_PATH * 2];
    char g_exeDirectory[MAX_PATH * 2];
    char g_exePath[MAX_PATH * 2];
    char g_programName[MAX_PATH];
    char g_extraLine1[MAX_PATH * 2 + 32];
    char g_extraLine2[64];
    bool g_installed = false;
    volatile LONG g_dying = 0;
    LPTOP_LEVEL_EXCEPTION_FILTER g_ourFilter = nullptr;

    typedef VOID(WINAPI *ExitProcessFn)(UINT);
    typedef BOOL(WINAPI *TerminateProcessFn)(HANDLE, UINT);
    ExitProcessFn g_realExitProcess = nullptr;
    TerminateProcessFn g_realTerminateProcess = nullptr;
    void *g_exitProcessAddresses[2] = { nullptr, nullptr };
    void *g_terminateProcessAddresses[2] = { nullptr, nullptr };

    // ------------------------------------------------------------------------------------------------------------ output
    // The formatting below does not use the CRT.  The ExitProcess / TerminateProcess hooks run after the CRT has run its exit handlers, and the Debug
    // UCRT has destroyed its locks by then (__acrt_uninitialize): _vsnprintf / snprintf would take a destroyed lock and the process would end with an
    // access violation in ntdll instead of its exit code.
    // wvsprintfA (user32) writes at most 1024 characters and supports %s %d %u %X %lu %lX with flags / width / precision, which is all this file formats.
    void vformatTo(char *out, size_t size, char const *format, va_list args)
    {
        if (!size)
            return;
        char temp[1025];
        int const n = wvsprintfA(temp, format, args);
        size_t const length = n < 0 ? 0 : static_cast<size_t>(n);
        size_t const copy = length < size - 1 ? length : size - 1;
        for (size_t i = 0; i < copy; ++i)
            out[i] = temp[i];
        out[copy] = 0;
    }

    void formatTo(char *out, size_t size, char const *format, ...)
    {
        va_list args;
        va_start(args, format);
        vformatTo(out, size, format, args);
        va_end(args);
    }

    // An address as hex text: 8 digits on x86 (the text of the x86 build, unchanged), 16 on x64.  wvsprintfA has no 64-bit conversion, so the halves are formatted.
    char const *hexAddress(uintptr_t value, char *out, size_t size)
    {
        formatTo(out, size, "%08X%08X", static_cast<unsigned>(static_cast<unsigned long long>(value) >> 32), static_cast<unsigned>(value & 0xFFFFFFFFu));
        return out;
    }

    // A plain character buffer: no heap, no locks shared with the rest of the program.
    struct Buffer
    {
        char *data;
        size_t size;
        size_t length;
        Buffer(char *d, size_t s) : data(d), size(s), length(0) { if (size) data[0] = 0; }
        void add(char const *format, ...)
        {
            if (length + 1 >= size)
                return;
            va_list args;
            va_start(args, format);
            vformatTo(data + length, size - length, format, args);
            va_end(args);
            length += static_cast<size_t>(lstrlenA(data + length));
        }
    };

    void appendToLogFile(char const *text)
    {
        if (!g_logPath[0])
            return;
        HANDLE const file = CreateFileA(g_logPath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return;
        DWORD written = 0;
        WriteFile(file, text, static_cast<DWORD>(std::strlen(text)), &written, nullptr);
        CloseHandle(file);
    }

    void emit(char const *text)
    {
        appendToLogFile(text);
        OutputDebugStringA(text);
        HANDLE const err = GetStdHandle(STD_ERROR_HANDLE);
        if (err && err != INVALID_HANDLE_VALUE)
        {
            DWORD written = 0;
            WriteFile(err, text, static_cast<DWORD>(std::strlen(text)), &written, nullptr);
        }
    }

    // ------------------------------------------------------------------------------------------------------------ DbgHelp
    struct DbgHelpApi
    {
        HMODULE library = nullptr;
        bool tried = false;
        bool symbolsReady = false;
        BOOL(WINAPI *symInitialize)(HANDLE, PCSTR, BOOL) = nullptr;
        DWORD(WINAPI *symSetOptions)(DWORD) = nullptr;
        BOOL(WINAPI *stackWalk64)(DWORD, HANDLE, HANDLE, LPSTACKFRAME64, PVOID, PREAD_PROCESS_MEMORY_ROUTINE64, PFUNCTION_TABLE_ACCESS_ROUTINE64, PGET_MODULE_BASE_ROUTINE64,
                                  PTRANSLATE_ADDRESS_ROUTINE64) = nullptr;
        PVOID(WINAPI *symFunctionTableAccess64)(HANDLE, DWORD64) = nullptr;
        DWORD64(WINAPI *symGetModuleBase64)(HANDLE, DWORD64) = nullptr;
        BOOL(WINAPI *symFromAddr)(HANDLE, DWORD64, PDWORD64, PSYMBOL_INFO) = nullptr;
        BOOL(WINAPI *symGetLineFromAddr64)(HANDLE, DWORD64, PDWORD, PIMAGEHLP_LINE64) = nullptr;
        DWORD(WINAPI *unDecorateSymbolName)(PCSTR, PSTR, DWORD, DWORD) = nullptr;
        BOOL(WINAPI *miniDumpWriteDump)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, PMINIDUMP_EXCEPTION_INFORMATION, PMINIDUMP_USER_STREAM_INFORMATION,
                                        PMINIDUMP_CALLBACK_INFORMATION) = nullptr;
    } g_dbg;

    template <class T>
    void resolve(T &target, char const *name)
    {
        target = reinterpret_cast<T>(GetProcAddress(g_dbg.library, name));
    }

    bool loadDbgHelp()
    {
        if (g_dbg.tried)
            return g_dbg.library != nullptr;
        g_dbg.tried = true;
        g_dbg.library = LoadLibraryA("dbghelp.dll");
        if (!g_dbg.library)
            return false;
        resolve(g_dbg.symInitialize, "SymInitialize");
        resolve(g_dbg.symSetOptions, "SymSetOptions");
        resolve(g_dbg.stackWalk64, "StackWalk64");
        resolve(g_dbg.symFunctionTableAccess64, "SymFunctionTableAccess64");
        resolve(g_dbg.symGetModuleBase64, "SymGetModuleBase64");
        resolve(g_dbg.symFromAddr, "SymFromAddr");
        resolve(g_dbg.symGetLineFromAddr64, "SymGetLineFromAddr64");
        resolve(g_dbg.unDecorateSymbolName, "UnDecorateSymbolName");
        resolve(g_dbg.miniDumpWriteDump, "MiniDumpWriteDump");
        return true;
    }

    // symbol search path = the directory of the exe only (the PDB sits next to it); no symbol server, no network
    bool initSymbols()
    {
        if (g_dbg.symbolsReady)
            return true;
        if (!loadDbgHelp() || !g_dbg.symInitialize || !g_dbg.symSetOptions)
            return false;
        g_dbg.symSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES | SYMOPT_FAIL_CRITICAL_ERRORS | SYMOPT_NO_PROMPTS);
        g_dbg.symbolsReady = g_dbg.symInitialize(GetCurrentProcess(), g_exeDirectory[0] ? g_exeDirectory : nullptr, TRUE) != FALSE;
        return g_dbg.symbolsReady;
    }

    // module name and offset of an address ("SwgClient_r.exe+0x1234"); false when the address is in no module
    bool moduleOf(void const *address, char *name, size_t nameSize, unsigned &offset)
    {
        HMODULE module = nullptr;
        if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCSTR>(address), &module) || !module)
        {
            lstrcpynA(name, "?", static_cast<int>(nameSize));
            offset = static_cast<unsigned>(reinterpret_cast<uintptr_t>(address));
            return false;
        }
        char path[MAX_PATH];
        DWORD const n = GetModuleFileNameA(module, path, MAX_PATH);
        char const *base = path;
        if (n > 0 && n < MAX_PATH)
        {
            for (char const *p = path; *p; ++p)
                if (*p == '\\' || *p == '/')
                    base = p + 1;
        }
        else
            base = "?";
        lstrcpynA(name, base, static_cast<int>(nameSize));
        offset =static_cast<unsigned>(reinterpret_cast<uintptr_t>(address) - reinterpret_cast<uintptr_t>(module));
        return true;
    }

    // ---- the linker map of the exe (SwgClient_r.map, written by /MAP): the Release PDB carries public symbols only, so a function with internal linkage would be
    // named after the public symbol before it.  The map lists every function with its address; it is read once, at the first crash.  Win32 calls and raw memory
    // only (no std containers, no stdio): this also runs from ExitProcess after the CRT has run its exit handlers and destroyed the statics.
    struct MapEntry
    {
        DWORD rva;
        DWORD nameOffset;   // into g_mapText
        DWORD nameLength;
    };
    char *g_mapText = nullptr;
    MapEntry *g_mapEntries = nullptr;
    size_t g_mapCount = 0;
    bool g_mapTried = false;

    unsigned long long parseHex(char const *p, char const *end, char const **after)
    {
        unsigned long long value = 0;
        while (p < end)
        {
            char const c = *p;
            unsigned digit;
            if (c >= '0' && c <= '9')
                digit = static_cast<unsigned>(c - '0');
            else if (c >= 'a' && c <= 'f')
                digit = static_cast<unsigned>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F')
                digit = static_cast<unsigned>(c - 'A' + 10);
            else
                break;
            value = value * 16 + digit;
            ++p;
        }
        if (after)
            *after = p;
        return value;
    }

    int compareMapEntries(void const *left, void const *right)
    {
        DWORD const a = static_cast<MapEntry const *>(left)->rva;
        DWORD const b = static_cast<MapEntry const *>(right)->rva;
        return a < b ? -1 : (a > b ? 1 : 0);
    }

    // The "Publics by Value" part of a linker map: one entry per function ("f" flag) whose address column has the width of a pointer (8 hex digits on x86,
    // 16 on x64, the preferred base 0x140000000 subtracted).  `entries` has room for one entry per line of the text.  Also called by the tests (CrashCapture::Testing::parseMap).
    size_t parseMapEntries(char const *text, size_t length, MapEntry *entries)
    {
        unsigned long long preferredBase = 0;
        bool inPublics = false;
        size_t count = 0;
        char const *const end = text + length;
        for (char const *line = text; line < end;)
        {
            char const *lineEnd = line;
            while (lineEnd < end && *lineEnd != '\n')
                ++lineEnd;
            if (!preferredBase)
            {
                static char const marker[] = "Preferred load address is ";
                for (char const *q = line; q + sizeof(marker) - 1 <= lineEnd; ++q)
                    if (std::memcmp(q, marker, sizeof(marker) - 1) == 0)
                    {
                        preferredBase = parseHex(q + sizeof(marker) - 1, lineEnd, nullptr);
                        break;
                    }
            }
            if (!inPublics)
            {
                static char const header[] = "Publics by Value";
                for (char const *q = line; q + sizeof(header) - 1 <= lineEnd; ++q)
                    if (std::memcmp(q, header, sizeof(header) - 1) == 0)
                    {
                        inPublics = true;
                        break;
                    }
            }
            else
            {
                // " 0001:00011280       ?name@@YAXXZ        00412280 f   file.obj"
                char const *q = line;
                while (q < lineEnd && *q == ' ')
                    ++q;
                char const *const sectionStart = q;
                while (q < lineEnd && *q != ' ')
                    ++q;
                bool const isSymbolLine = (q - sectionStart) == 13 && sectionStart[4] == ':';
                if (isSymbolLine)
                {
                    while (q < lineEnd && *q == ' ')
                        ++q;
                    char const *const nameStart = q;
                    while (q < lineEnd && *q != ' ')
                        ++q;
                    size_t const nameLength = static_cast<size_t>(q - nameStart);
                    while (q < lineEnd && *q == ' ')
                        ++q;
                    char const *afterAddress = q;
                    unsigned long long const rvaAndBase = parseHex(q, lineEnd, &afterAddress);
                    // the flag column right behind the address: "f" = function
                    if (static_cast<size_t>(afterAddress - q) == sizeof(void *) * 2 && afterAddress + 2 <= lineEnd && afterAddress[0] == ' ' && afterAddress[1] == 'f' && rvaAndBase >= preferredBase && nameLength > 0)
                    {
                        entries[count].rva = static_cast<DWORD>(rvaAndBase - preferredBase);
                        entries[count].nameOffset = static_cast<DWORD>(nameStart - text);
                        entries[count].nameLength = static_cast<DWORD>(nameLength);
                        ++count;
                    }
                }
            }
            line = lineEnd + 1;
        }
        return count;
    }

    void loadMap()
    {
        if (g_mapTried)
            return;
        g_mapTried = true;
        char path[MAX_PATH * 2 + 8];
        lstrcpynA(path, g_exePath, static_cast<int>(sizeof(path)));
        char *dot = nullptr;
        for (char *p = path; *p; ++p)
            if (*p == '.')
                dot = p;
        if (!dot)
            return;
        lstrcpynA(dot, ".map", static_cast<int>(sizeof(path) - static_cast<size_t>(dot - path)));
        HANDLE const file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return;
        LARGE_INTEGER size;
        if (!GetFileSizeEx(file, &size) || size.QuadPart <= 0 || size.QuadPart > (256ll << 20))
        {
            CloseHandle(file);
            return;
        }
        size_t const length = static_cast<size_t>(size.QuadPart);
        char *const text = static_cast<char *>(VirtualAlloc(nullptr, length + 1, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
        DWORD bytesRead = 0;
        bool ok = text != nullptr;
        for (size_t done = 0; ok && done < length;)
        {
            DWORD const chunk = static_cast<DWORD>(length - done > (64u << 20) ? (64u << 20) : length - done);
            ok = ReadFile(file, text + done, chunk, &bytesRead, nullptr) && bytesRead != 0;
            done += bytesRead;
        }
        CloseHandle(file);
        if (!ok)
        {
            if (text)
                VirtualFree(text, 0, MEM_RELEASE);
            return;
        }
        text[length] = 0;

        size_t lines = 0;
        for (size_t i = 0; i < length; ++i)
            if (text[i] == '\n')
                ++lines;
        MapEntry *const entries = static_cast<MapEntry *>(VirtualAlloc(nullptr, (lines + 1) * sizeof(MapEntry), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
        if (!entries)
        {
            VirtualFree(text, 0, MEM_RELEASE);
            return;
        }

        size_t const count = parseMapEntries(text, length, entries);
        std::qsort(entries, count, sizeof(MapEntry), &compareMapEntries);
        g_mapText = text;
        g_mapEntries = entries;
        g_mapCount = count;
        loadDbgHelp();
    }

    // nearest function at or below the offset; false when there is no map or the offset is outside of it
    bool lookupMap(DWORD rva, char *name, size_t size, DWORD &displacement)
    {
        loadMap();
        if (!g_mapCount)
            return false;
        size_t low = 0, high = g_mapCount;   // first entry with entry.rva > rva
        while (low < high)
        {
            size_t const middle = low + (high - low) / 2;
            if (g_mapEntries[middle].rva <= rva)
                low = middle + 1;
            else
                high = middle;
        }
        if (low == 0)
            return false;
        MapEntry const &entry = g_mapEntries[low - 1];
        displacement = rva - entry.rva;
        char decorated[1024];
        size_t const copy = entry.nameLength < sizeof(decorated) - 1 ? entry.nameLength : sizeof(decorated) - 1;
        std::memcpy(decorated, g_mapText + entry.nameOffset, copy);
        decorated[copy] = 0;
        char undecorated[512];
        if (decorated[0] == '?' && g_dbg.unDecorateSymbolName && g_dbg.unDecorateSymbolName(decorated, undecorated, sizeof(undecorated), 0x1000 /*UNDNAME_NAME_ONLY*/))
            lstrcpynA(name, undecorated, static_cast<int>(size < 161 ? size : 161));
        else
            lstrcpynA(name, decorated, static_cast<int>(size < 161 ? size : 161));
        return true;
    }

    void addFrame(Buffer &out, int index, uintptr_t pc)
    {
        char module[MAX_PATH];
        unsigned offset = 0;
        bool const inModule = moduleOf(reinterpret_cast<void const *>(pc), module, sizeof(module), offset);
        char pcText[24];
        out.add("  #%02d 0x%s %s+0x%X", index, hexAddress(pc, pcText, sizeof(pcText)), module, offset);

        char name[200];
        name[0] = 0;
        DWORD64 displacement = 0;
        bool haveName = false;
        if (g_dbg.symbolsReady && g_dbg.symFromAddr)
        {
            alignas(SYMBOL_INFO) char storage[sizeof(SYMBOL_INFO) + 256];
            std::memset(storage, 0, sizeof(storage));
            SYMBOL_INFO *const symbol = reinterpret_cast<SYMBOL_INFO *>(storage);
            symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
            symbol->MaxNameLen = 255;
            if (g_dbg.symFromAddr(GetCurrentProcess(), pc, &displacement, symbol))
            {
                lstrcpynA(name, symbol->Name, 161);
                haveName = true;
            }
        }
        if (inModule && lstrcmpiA(module, g_programName) == 0)
        {
            // the exe: the linker map knows the functions with internal linkage; take the nearer of the two names
            char mapName[200];
            DWORD mapDisplacement = 0;
            if (lookupMap(offset, mapName, sizeof(mapName), mapDisplacement) && (!haveName || mapDisplacement < displacement))
            {
                lstrcpynA(name, mapName, static_cast<int>(sizeof(name)));
                displacement = mapDisplacement;
                haveName = true;
            }
        }
        if (haveName)
            out.add("  %s+0x%X", name, static_cast<unsigned>(displacement));
        if (g_dbg.symbolsReady && g_dbg.symGetLineFromAddr64)
        {
            IMAGEHLP_LINE64 line;
            std::memset(&line, 0, sizeof(line));
            line.SizeOfStruct = sizeof(line);
            DWORD lineDisplacement = 0;
            if (g_dbg.symGetLineFromAddr64(GetCurrentProcess(), pc, &lineDisplacement, &line))
                out.add("  (%s:%lu)", line.FileName, static_cast<unsigned long>(line.LineNumber));
        }
        out.add("\n");
    }

    bool readQwordForUnwind(DWORD64 address, DWORD64 &value)
    {
        __try
        {
            value = *reinterpret_cast<DWORD64 const volatile *>(address);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    // One frame up through the unwind data (a function without any: return address at [rsp]); false when there is nothing above.
    bool unwindOneFrame(CONTEXT &context)
    {
        DWORD64 imageBase = 0;
        RUNTIME_FUNCTION *const function = RtlLookupFunctionEntry(context.Rip, &imageBase, nullptr);
        if (function)
        {
            PVOID handlerData = nullptr;
            DWORD64 establisher = 0;
            RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, context.Rip, function, &context, &handlerData, &establisher, nullptr);
        }
        else
        {
            DWORD64 returnAddress = 0;
            if (!readQwordForUnwind(context.Rsp, returnAddress))
                return false;
            context.Rip = returnAddress;
            context.Rsp += 8;
        }
        return context.Rip != 0;
    }

    // Walks the stack of `context` (the faulting thread's, or a RtlCaptureContext of the caller) and appends one line per frame.
    // Returns the stack pointer to continue a raw scan from (where the frame walk ended).
    uintptr_t addStack(Buffer &out, CONTEXT const &context, HANDLE thread, int maxFrames)
    {
        // x64: the stack is described by the unwind data of every function (.pdata), so StackWalk64 with IMAGE_FILE_MACHINE_AMD64 is exact and needs no frame
        // pointer; when DbgHelp is unavailable or refuses, the same unwind data is read directly (RtlLookupFunctionEntry / RtlVirtualUnwind, kernel32).
        initSymbols();
        CONTEXT walkContext = context;
        STACKFRAME64 frame;
        std::memset(&frame, 0, sizeof(frame));
        frame.AddrPC.Offset = walkContext.Rip;
        frame.AddrPC.Mode = AddrModeFlat;
        frame.AddrFrame.Offset = walkContext.Rsp;
        frame.AddrFrame.Mode = AddrModeFlat;
        frame.AddrStack.Offset = walkContext.Rsp;
        frame.AddrStack.Mode = AddrModeFlat;

        out.add("Call stack:\n");
        int count = 0;
        uintptr_t resume = static_cast<uintptr_t>(context.Rsp);
        if (g_dbg.stackWalk64 && g_dbg.symFunctionTableAccess64 && g_dbg.symGetModuleBase64)
        {
            while (count < maxFrames)
            {
                if (!g_dbg.stackWalk64(IMAGE_FILE_MACHINE_AMD64, GetCurrentProcess(), thread, &frame, &walkContext, nullptr, g_dbg.symFunctionTableAccess64,
                                       g_dbg.symGetModuleBase64, nullptr))
                    break;
                if (frame.AddrPC.Offset == 0)
                    break;
                addFrame(out, count, static_cast<uintptr_t>(frame.AddrPC.Offset));
                if (frame.AddrStack.Offset > resume)
                    resume = static_cast<uintptr_t>(frame.AddrStack.Offset);
                ++count;
            }
        }
        if (count == 0)
        {
            CONTEXT unwound = context;
            while (count < maxFrames && unwound.Rip != 0)
            {
                addFrame(out, count++, static_cast<uintptr_t>(unwound.Rip));
                if (!unwindOneFrame(unwound))
                    break;
            }
        }
        return resume;
    }

    // ---- raw stack scan: the Release build has no frame pointers and no FPO data, so StackWalk64 loses frames.  Every dword of the stack that points into
    // image code right behind a call instruction is a return address; they are listed newest first (a few extra entries are stale values, none is missed).
    bool readDword(uintptr_t address, uintptr_t &value)
    {
        __try
        {
            value = *reinterpret_cast<uintptr_t const volatile *>(address);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    bool readBytes(uintptr_t address, unsigned char *bytes, size_t count)
    {
        __try
        {
            for (size_t i = 0; i < count; ++i)
                bytes[i] = reinterpret_cast<unsigned char const volatile *>(address)[i];
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    bool looksLikeReturnAddress(uintptr_t value)
    {
        if (value < 0x10000)
            return false;
        MEMORY_BASIC_INFORMATION info;
        if (!VirtualQuery(reinterpret_cast<void const *>(value), &info, sizeof(info)) || info.State != MEM_COMMIT || info.Type != MEM_IMAGE)
            return false;
        if (!(info.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)))
            return false;
        unsigned char b[6];
        if (!readBytes(value - 6, b, sizeof(b)))
            return false;
        return b[1] == 0xE8                                  // call rel32
            || (b[0] == 0xFF && (b[1] & 0x38) == 0x10)       // call [disp32] / call [reg+disp32]
            || (b[3] == 0xFF && (b[4] & 0x38) == 0x10)       // call [reg+disp8]
            || (b[4] == 0xFF && (b[5] & 0x38) == 0x10);      // call reg
    }

    void addScannedStack(Buffer &out, uintptr_t stackPointer, int maxFrames)
    {
        MEMORY_BASIC_INFORMATION info;
        if (!VirtualQuery(reinterpret_cast<void const *>(stackPointer), &info, sizeof(info)) || info.State != MEM_COMMIT || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)))
            return;
        uintptr_t end = reinterpret_cast<uintptr_t>(info.BaseAddress) + info.RegionSize;
        if (end > stackPointer + 0x10000)
            end = stackPointer + 0x10000;
        out.add("Return addresses found on the stack (raw scan, newest first):\n");
        int count = 0;
        for (uintptr_t p = stackPointer & ~static_cast<uintptr_t>(3); p + sizeof(uintptr_t) <= end && count < maxFrames; p += sizeof(uintptr_t))
        {
            uintptr_t value = 0;
            if (readDword(p, value) && looksLikeReturnAddress(value))
                addFrame(out, count++, value);
        }
    }

    // ---- the C++ exception behind 0xE06D7363 (x86 MSVC layout): the thrown type and, for a std::exception, its what()
    void demangleTypeName(char const *mangled, char *out, size_t size)
    {
        // ".?AVruntime_error@std@@" -> "std::runtime_error"
        char const *p = mangled;
        if (std::strncmp(p, ".?AV", 4) == 0 || std::strncmp(p, ".?AU", 4) == 0)
            p += 4;
        char parts[8][96];
        int count = 0;
        while (*p && !(p[0] == '@' && p[1] == '@') && count < 8)
        {
            size_t length = 0;
            while (p[length] && p[length] != '@' && length < 95)
                ++length;
            if (length == 0)
                break;
            std::memcpy(parts[count], p, length);
            parts[count][length] = 0;
            ++count;
            p += length;
            if (*p == '@')
                ++p;
        }
        out[0] = 0;
        for (int i = count - 1; i >= 0; --i)
        {
            std::strncat(out, parts[i], size - std::strlen(out) - 1);
            if (i > 0)
                std::strncat(out, "::", size - std::strlen(out) - 1);
        }
        if (!out[0])
            formatTo(out, size, "%s", mangled);
    }

    bool describeCppException(EXCEPTION_RECORD const &record, char *out, size_t size)
    {
        // x64 MSVC layout: every pointer of the exception data is a 32-bit RVA from the image base (ExceptionInformation[3])
        if (record.ExceptionCode != 0xE06D7363ul || record.NumberParameters < 4)
            return false;
        char typeName[200] = "?";
        char what[400] = "";
        bool ok = false;
        __try
        {
            unsigned char *const object = reinterpret_cast<unsigned char *>(record.ExceptionInformation[1]);
            unsigned char const *const throwInfo = reinterpret_cast<unsigned char const *>(record.ExceptionInformation[2]);
            unsigned char const *const imageBase = reinterpret_cast<unsigned char const *>(record.ExceptionInformation[3]);
            int const *const catchableArray = reinterpret_cast<int const *>(imageBase + reinterpret_cast<int const *>(throwInfo)[3]);
            int const typeCount = catchableArray[0];
            for (int i = 0; i < typeCount && i < 16; ++i)
            {
                int const *const catchable = reinterpret_cast<int const *>(imageBase + catchableArray[1 + i]);
                char const *const mangled = reinterpret_cast<char const *>(imageBase + catchable[1]) + 16;   // TypeDescriptor: vftable (8), spare (8), name
                if (i == 0)
                    demangleTypeName(mangled, typeName, sizeof(typeName));
                if (std::strcmp(mangled, ".?AVexception@std@@") == 0)
                {
                    int const displacement = catchable[2];      // PMD.mdisp (pdisp -1: no virtual base)
                    std::exception const *const e = reinterpret_cast<std::exception const *>(object + displacement);
                    std::snprintf(what, sizeof(what), "%s", e->what());
                }
            }
            ok = true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
        }
        if (what[0])
            formatTo(out, size, "C++ exception of type '%s', what(): '%s'", typeName, what);
        else if (ok)
            formatTo(out, size, "C++ exception of type '%s' (not derived from std::exception)", typeName);
        else
            formatTo(out, size, "C++ exception (the exception object could not be read)");
        return true;
    }

    void addRegisters(Buffer &out, CONTEXT const &c)
    {
        char t[11][24];
        out.add("Registers: RAX=%s RBX=%s RCX=%s RDX=%s\n           RSI=%s RDI=%s RBP=%s RSP=%s\n           RIP=%s R8=%s R9=%s EFLAGS=%08X\n", hexAddress(c.Rax, t[0], 24),
                hexAddress(c.Rbx, t[1], 24), hexAddress(c.Rcx, t[2], 24), hexAddress(c.Rdx, t[3], 24), hexAddress(c.Rsi, t[4], 24), hexAddress(c.Rdi, t[5], 24),
                hexAddress(c.Rbp, t[6], 24), hexAddress(c.Rsp, t[7], 24), hexAddress(c.Rip, t[8], 24), hexAddress(c.R8, t[9], 24), hexAddress(c.R9, t[10], 24),
                static_cast<unsigned>(c.EFlags));
    }

    // ------------------------------------------------------------------------------------------------------- the minidump
    struct Job
    {
        EXCEPTION_POINTERS *pointers;
        char const *kind;
        char detail[1024];
        DWORD exitCode;
        DWORD threadId;
        char report[65536];
    };
    Job g_job;
    volatile DWORD g_reportWorkerId = 0;   // the thread running reportWorker (a fault inside the report must not wait for itself)

    bool writeDumpFile(char const *path, EXCEPTION_POINTERS *pointers)
    {
        if (!loadDbgHelp() || !g_dbg.miniDumpWriteDump)
            return false;
        HANDLE const file = CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_ARCHIVE, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return false;
        MINIDUMP_EXCEPTION_INFORMATION exception;
        exception.ThreadId = g_job.threadId;
        exception.ExceptionPointers = pointers;
        exception.ClientPointers = FALSE;
        MINIDUMP_TYPE const type = static_cast<MINIDUMP_TYPE>(MiniDumpNormal | MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithThreadInfo | MiniDumpWithProcessThreadData);
        BOOL const ok = g_dbg.miniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), file, type, pointers ? &exception : nullptr, nullptr, nullptr);
        CloseHandle(file);
        return ok != FALSE;
    }

    bool platformWriteMiniDump(char const *fileName, _EXCEPTION_POINTERS *pointers) { return writeDumpFile(fileName, pointers); }
    char const *platformProgramName() { return g_programName; }

    // --------------------------------------------------------------------------------------------- the crash report (worker)
    DWORD WINAPI reportWorker(LPVOID)
    {
        Job &job = g_job;
        DWORD const started = GetTickCount();
        EXCEPTION_POINTERS *const pointers = job.pointers;
        Buffer out(job.report, sizeof(job.report));

        // dbghelp.dll is not thread safe and the sampling profiler (RuntimeProbe, a sampler thread) walks stacks with it.  Close the profiler's door (no further
        // sample), then wait for the walk in flight; the lock is kept until the process ends.  A crash inside the sampler thread itself holds the lock while it waits for this
        // worker, so the wait is bounded and the report goes on without the lock then.
        DbgHelpLock::closeForCrash();
        DbgHelpLock::tryEnter(5000);

        out.add("\n[crash] ==================== CRASH: %s ====================\n", job.kind);
        if (job.detail[0])
            out.add("%s\n", job.detail);
        char line[512];
        out.add("%s\n", CrashCapture::describeException(*pointers->ExceptionRecord, line, sizeof(line)));
        {
            char module[MAX_PATH];
            unsigned offset = 0;
            moduleOf(pointers->ExceptionRecord->ExceptionAddress, module, sizeof(module), offset);
            out.add("Faulting module: %s+0x%X, thread %lu, process %lu\n", module, offset, static_cast<unsigned long>(job.threadId), static_cast<unsigned long>(GetCurrentProcessId()));
        }
        if (pointers->ContextRecord)
        {
            addRegisters(out, *pointers->ContextRecord);
            HANDLE thread = OpenThread(THREAD_ALL_ACCESS, FALSE, job.threadId);
            uintptr_t const resume = addStack(out, *pointers->ContextRecord, thread ? thread : GetCurrentThread(), 48);
            if (thread)
                CloseHandle(thread);
            (void)resume;
            out.add("(symbols: the PDB public symbols and SwgClient_r.map next to the exe; a module without either shows module+offset only)\n");
        }
        emit(out.data);   // the stack is in the log before anything that could fail (the dump) runs

        Buffer tail(job.report, sizeof(job.report));
        if (ExceptionHandler::writeReports(pointers))
            tail.add("[crash] Crash reports written: %s %s\n", ExceptionHandler::getLastTextFileName()[0] ? ExceptionHandler::getLastTextFileName() : "(no text report)",
                     ExceptionHandler::getLastMiniDumpFileName()[0] ? ExceptionHandler::getLastMiniDumpFileName() : "(no minidump)");
        else
            tail.add("[crash] No crash report files could be written\n");
        tail.add("[crash] Process exit: terminating with exit code 0x%08lX (%lu) after %s (report took %lu ms)\n", static_cast<unsigned long>(job.exitCode), static_cast<unsigned long>(job.exitCode), job.kind,
                 static_cast<unsigned long>(GetTickCount() - started));
        emit(tail.data);
        return 0;
    }

    __declspec(noreturn) void die(DWORD exitCode)
    {
        if (g_realTerminateProcess)
            g_realTerminateProcess(GetCurrentProcess(), exitCode);
        else
            TerminateProcess(GetCurrentProcess(), exitCode);
        for (;;)
            Sleep(1000);
    }

    // Runs the report on its own thread (the faulting thread may be out of stack) and ends the process.
    __declspec(noreturn) void reportAndTerminate(EXCEPTION_POINTERS *pointers, char const *kind, char const *detail, DWORD exitCode)
    {
        if (InterlockedCompareExchange(&g_dying, 1, 0) != 0)
        {
            // the report worker itself faulted: what it got out is in the log; end now with the code of the FIRST crash
            if (g_reportWorkerId != 0 && GetCurrentThreadId() == g_reportWorkerId)
            {
                emit("[crash] The crash report itself faulted; terminating with the exit code of the first crash\n");
                die(g_job.exitCode);
            }
            // another thread is already dying: wait for it to end the process (with the first crash's exit code)
            Sleep(30000);
            die(g_job.exitCode ? g_job.exitCode : exitCode);
        }
        g_job.pointers = pointers;
        g_job.kind = kind;
        formatTo(g_job.detail, sizeof(g_job.detail), "%s", detail ? detail : "");
        g_job.exitCode = exitCode;
        g_job.threadId = GetCurrentThreadId();
        DWORD workerId = 0;
        HANDLE const worker = CreateThread(nullptr, 1u << 20, &reportWorker, nullptr, CREATE_SUSPENDED, &workerId);
        if (worker)
        {
            g_reportWorkerId = workerId;
            ResumeThread(worker);
        }
        if (worker)
        {
            WaitForSingleObject(worker, 90000);
            CloseHandle(worker);
        }
        else
            reportWorker(nullptr);
        die(exitCode);
    }

    // RtlCaptureContext on x86 reads EIP / ESP / EBP through the caller's EBP frame, which a frame pointer omitting Release build does not have (it would
    // return unrelated bytes as EIP).  The caller's EIP and ESP are known exactly from the return address and its location; EBP is not
    // (it is a general register here), so it is 0 and the stack is listed by the raw scan.
    __declspec(noinline) void captureCallerContext(CONTEXT &context)
    {
        std::memset(&context, 0, sizeof(context));
        // x64: the real context (RtlCaptureContext), one frame up: the context of the caller of this function, as on x86
        RtlCaptureContext(&context);
        DWORD64 imageBase = 0;
        RUNTIME_FUNCTION *const function = RtlLookupFunctionEntry(context.Rip, &imageBase, nullptr);
        if (function)
        {
            PVOID handlerData = nullptr;
            DWORD64 establisher = 0;
            RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, context.Rip, function, &context, &handlerData, &establisher, nullptr);
        }
    }

    // The CRT handlers have no EXCEPTION_POINTERS: build them here (code = the exit code, address = the caller of the handler).
    __declspec(noinline) __declspec(noreturn) void reportSynthetic(char const *kind, char const *detail, DWORD exitCode, void *callerAddress)
    {
        static CONTEXT context;
        static EXCEPTION_RECORD record;
        static EXCEPTION_POINTERS pointers;
        captureCallerContext(context);
        std::memset(&record, 0, sizeof(record));
        record.ExceptionCode = exitCode;
        record.ExceptionFlags = EXCEPTION_NONCONTINUABLE;
        record.ExceptionAddress = callerAddress;
        pointers.ExceptionRecord = &record;
        pointers.ContextRecord = &context;
        reportAndTerminate(&pointers, kind, detail, exitCode);
    }

    // ---------------------------------------------------------------------------------------------------------- handlers
    LONG WINAPI unhandledFilter(EXCEPTION_POINTERS *pointers)
    {
        char detail[1024];
        detail[0] = 0;
        if (describeCppException(*pointers->ExceptionRecord, detail, sizeof(detail)))
            reportAndTerminate(pointers, "unhandled C++ exception", detail, pointers->ExceptionRecord->ExceptionCode);
        reportAndTerminate(pointers, "unhandled exception", "", pointers->ExceptionRecord->ExceptionCode);
    }

    __declspec(noinline) void terminateHandler()
    {
        char detail[1024];
        std::snprintf(detail, sizeof(detail), "std::terminate called: no active exception (terminate() called directly or a noexcept violation)");
        if (std::exception_ptr const active = std::current_exception())
        {
            try
            {
                std::rethrow_exception(active);
            }
            catch (std::exception const &e)
            {
                std::snprintf(detail, sizeof(detail), "std::terminate called: uncaught C++ exception '%s'", e.what());
            }
            catch (...)
            {
                std::snprintf(detail, sizeof(detail), "std::terminate called: uncaught C++ exception of a type not derived from std::exception");
            }
        }
        reportSynthetic("std::terminate", detail, CrashCapture::kExitTerminate, _ReturnAddress());
    }

    __declspec(noinline) void __cdecl pureCallHandler()
    {
        reportSynthetic("pure virtual function call", "_purecall: a pure virtual function was called (object under construction or destruction)", CrashCapture::kExitPureCall,
                        _ReturnAddress());
    }

    __declspec(noinline) void __cdecl invalidParameterHandler(wchar_t const *expression, wchar_t const *function, wchar_t const *file, unsigned int line, uintptr_t)
    {
        char detail[1024];
        std::snprintf(detail, sizeof(detail), "CRT invalid parameter: %ls in %ls (%ls:%u)", expression ? expression : L"?", function ? function : L"?", file ? file : L"?", line);
        reportSynthetic("CRT invalid parameter", detail, CrashCapture::kExitInvalidParameter, _ReturnAddress());
    }

    __declspec(noinline) void __cdecl abortHandler(int)
    {
        reportSynthetic("abort()", "abort() / raise(SIGABRT) was called (a failed assertion, Fatal in the default build, or a library giving up)", CrashCapture::kExitAbort, _ReturnAddress());
    }

    // ------------------------------------------------------------------------------------------------------ exit tracing
    bool isThisProcess(HANDLE process)
    {
        if (process == GetCurrentProcess())
            return true;
        return GetProcessId(process) == GetCurrentProcessId();
    }

    __declspec(noinline) void logExit(char const *api, UINT code, void *caller, uintptr_t callerStack)
    {
        if (g_dying)
            return;
        char buffer[24576];
        Buffer out(buffer, sizeof(buffer));
        char module[MAX_PATH];
        unsigned offset = 0;
        moduleOf(caller, module, sizeof(module), offset);
        out.add("[crash] Process exit: %s(%u = 0x%08X) called from %s+0x%X on thread %lu\n", api, code, code, module, offset, static_cast<unsigned long>(GetCurrentThreadId()));
        if (code != 0)
        {
            // an abnormal exit: where from
            // the walk below calls dbghelp (StackWalk64 / SymFromAddr), which the sampling profiler's thread may be using at the same moment (a Fatal or an
            // abnormal exit inside a profiled region, the main loop slices are profiled by default): the same lock as the report worker.  Bounded (the exit must not hang)
            // and released afterwards; the door stays open (the process may still run its exit code).
            const bool dbghelpLocked = DbgHelpLock::tryEnter(5000);
            // the context of the code that called ExitProcess / TerminateProcess (not of logExit: its big uninitialised buffers hold stale return addresses)
            CONTEXT context;
            std::memset(&context, 0, sizeof(context));
            // x64: the real registers of the caller: capture here, then unwind out of logExit and out of the hook (the unwind data restores the callee-saved registers)
            (void)callerStack;
            RtlCaptureContext(&context);
            for (int up = 0; up < 2; ++up)
                unwindOneFrame(context);
            uintptr_t const resume = addStack(out, context, GetCurrentThread(), 24);
            (void)resume;
            if (dbghelpLocked)
                DbgHelpLock::leave();
        }
        emit(out.data);
    }

    VOID WINAPI hookedExitProcess(UINT code)
    {
        logExit("ExitProcess", code, _ReturnAddress(), reinterpret_cast<uintptr_t>(_AddressOfReturnAddress()) + sizeof(void *));
        g_realExitProcess(code);
    }

    BOOL WINAPI hookedTerminateProcess(HANDLE process, UINT code)
    {
        if (isThisProcess(process))
            logExit("TerminateProcess", code, _ReturnAddress(), reinterpret_cast<uintptr_t>(_AddressOfReturnAddress()) + sizeof(void *));
        return g_realTerminateProcess(process, code);
    }

    // Replaces the import entries of one module; no C++ objects here (the walk is guarded by SEH against damaged images).
    int patchModuleImports(HMODULE module)
    {
        int patched = 0;
        __try
        {
            BYTE *const base = reinterpret_cast<BYTE *>(module);
            IMAGE_DOS_HEADER const *const dos = reinterpret_cast<IMAGE_DOS_HEADER const *>(base);
            if (dos->e_magic != IMAGE_DOS_SIGNATURE)
                return 0;
            IMAGE_NT_HEADERS const *const nt = reinterpret_cast<IMAGE_NT_HEADERS const *>(base + dos->e_lfanew);
            if (nt->Signature != IMAGE_NT_SIGNATURE)
                return 0;
            IMAGE_DATA_DIRECTORY const &directory = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
            if (!directory.VirtualAddress)
                return 0;
            for (IMAGE_IMPORT_DESCRIPTOR const *descriptor = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR const *>(base + directory.VirtualAddress); descriptor->Name; ++descriptor)
            {
                if (!descriptor->FirstThunk)
                    continue;
                for (IMAGE_THUNK_DATA *thunk = reinterpret_cast<IMAGE_THUNK_DATA *>(base + descriptor->FirstThunk); thunk->u1.Function; ++thunk)
                {
                    void *const target = reinterpret_cast<void *>(thunk->u1.Function);
                    void *replacement = nullptr;
                    for (int i = 0; i < 2; ++i)
                    {
                        if (g_exitProcessAddresses[i] && target == g_exitProcessAddresses[i])
                            replacement = reinterpret_cast<void *>(&hookedExitProcess);
                        if (g_terminateProcessAddresses[i] && target == g_terminateProcessAddresses[i])
                            replacement = reinterpret_cast<void *>(&hookedTerminateProcess);
                    }
                    if (!replacement)
                        continue;
                    DWORD oldProtect = 0;
                    if (VirtualProtect(&thunk->u1.Function, sizeof(thunk->u1.Function), PAGE_READWRITE, &oldProtect))
                    {
                        thunk->u1.Function = reinterpret_cast<ULONG_PTR>(replacement);
                        VirtualProtect(&thunk->u1.Function, sizeof(thunk->u1.Function), oldProtect, &oldProtect);
                        ++patched;
                    }
                }
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return patched;
        }
        return patched;
    }

    void pathParts(char const *path, char *directory, size_t directorySize)
    {
        std::snprintf(directory, directorySize, "%s", path ? path : "");
        char *slash = nullptr;
        for (char *p = directory; *p; ++p)
            if (*p == '\\' || *p == '/')
                slash = p;
        if (slash)
            *slash = 0;
        else
            directory[0] = 0;
    }
}

// ============================================================================================================== public
char const *CrashCapture::exceptionName(unsigned long code)
{
    switch (code)
    {
    case 0xC0000005ul: return "EXCEPTION_ACCESS_VIOLATION";
    case 0xC0000006ul: return "EXCEPTION_IN_PAGE_ERROR";
    case 0xC000001Dul: return "EXCEPTION_ILLEGAL_INSTRUCTION";
    case 0xC0000025ul: return "EXCEPTION_NONCONTINUABLE_EXCEPTION";
    case 0xC000008Cul: return "EXCEPTION_ARRAY_BOUNDS_EXCEEDED";
    case 0xC000008Dul: return "EXCEPTION_FLT_DENORMAL_OPERAND";
    case 0xC000008Eul: return "EXCEPTION_FLT_DIVIDE_BY_ZERO";
    case 0xC000008Ful: return "EXCEPTION_FLT_INEXACT_RESULT";
    case 0xC0000090ul: return "EXCEPTION_FLT_INVALID_OPERATION";
    case 0xC0000091ul: return "EXCEPTION_FLT_OVERFLOW";
    case 0xC0000092ul: return "EXCEPTION_FLT_STACK_CHECK";
    case 0xC0000093ul: return "EXCEPTION_FLT_UNDERFLOW";
    case 0xC0000094ul: return "EXCEPTION_INT_DIVIDE_BY_ZERO";
    case 0xC0000095ul: return "EXCEPTION_INT_OVERFLOW";
    case 0xC0000096ul: return "EXCEPTION_PRIV_INSTRUCTION";
    case 0xC00000FDul: return "EXCEPTION_STACK_OVERFLOW";
    case 0xC0000374ul: return "STATUS_HEAP_CORRUPTION";
    case 0xC0000409ul: return "STATUS_STACK_BUFFER_OVERRUN";
    case 0xC0000417ul: return "STATUS_INVALID_CRUNTIME_PARAMETER";
    case 0x80000002ul: return "EXCEPTION_DATATYPE_MISALIGNMENT";
    case 0x80000003ul: return "EXCEPTION_BREAKPOINT";
    case 0x80000004ul: return "EXCEPTION_SINGLE_STEP";
    case 0xE06D7363ul: return "C++ exception (MSVC)";
    case kExitTerminate: return "std::terminate";
    case kExitPureCall: return "pure virtual call";
    case kExitInvalidParameter: return "CRT invalid parameter";
    case kExitAbort: return "abort";
    default: return "UNKNOWN";
    }
}

char *CrashCapture::describeException(_EXCEPTION_RECORD const &record, char *out, size_t size)
{
    unsigned long const code = record.ExceptionCode;
    char address[24];
    formatTo(out, size, "Exception 0x%08lX (%s) at 0x%s", code, exceptionName(code), hexAddress(reinterpret_cast<uintptr_t>(record.ExceptionAddress), address, sizeof(address)));
    if ((code == 0xC0000005ul || code == 0xC0000006ul) && record.NumberParameters >= 2)
    {
        char const *const kind = record.ExceptionInformation[0] == 0 ? "reading" : (record.ExceptionInformation[0] == 1 ? "writing" : "executing");
        size_t const used = std::strlen(out);
        formatTo(out + used, size - used, ", %s 0x%s", kind, hexAddress(static_cast<uintptr_t>(record.ExceptionInformation[1]), address, sizeof(address)));
    }
    return out;
}

void CrashCapture::logLine(char const *text)
{
    char buffer[2200];
    lstrcpynA(buffer, text ? text : "", static_cast<int>(sizeof(buffer) - 1));
    lstrcatA(buffer, "\n");
    emit(buffer);
}

void CrashCapture::noteExit(char const *where, int code)
{
    char buffer[512];
    formatTo(buffer, sizeof(buffer), "[crash] Process exit: %s, exit code %d\n", where, code);
    emit(buffer);
}

char const *CrashCapture::getLastTextReport() { return ExceptionHandler::getLastTextFileName(); }
char const *CrashCapture::getLastMiniDump() { return ExceptionHandler::getLastMiniDumpFileName(); }

void CrashCapture::install(Options const &options)
{
    std::snprintf(g_logPath, sizeof(g_logPath), "%s", options.logPath ? options.logPath : "");
    if (options.dumpDirectory)
        std::snprintf(g_dumpDirectory, sizeof(g_dumpDirectory), "%s", options.dumpDirectory);
    else
        pathParts(g_logPath, g_dumpDirectory, sizeof(g_dumpDirectory));

    char exePath[MAX_PATH * 2];
    DWORD const exeLength = GetModuleFileNameA(nullptr, exePath, sizeof(exePath));
    exePath[exeLength < sizeof(exePath) ? exeLength : sizeof(exePath) - 1] = 0;
    pathParts(exePath, g_exeDirectory, sizeof(g_exeDirectory));
    char const *base = exePath;
    for (char const *p = exePath; *p; ++p)
        if (*p == '\\' || *p == '/')
            base = p + 1;
    std::snprintf(g_programName, sizeof(g_programName), "%s", base);
    std::snprintf(g_exePath, sizeof(g_exePath), "%s", exePath);

    // the report files of the original ExceptionHandler, into the log's directory
    ExceptionHandler::Platform platform = { nullptr, nullptr, &platformWriteMiniDump, nullptr, &platformProgramName };
    ExceptionHandler::setPlatform(&platform);
    ExceptionHandler::setOutputDirectory(g_dumpDirectory);
    ExceptionHandler::setWriteMiniDumps(options.writeMiniDump);
    std::snprintf(g_extraLine1, sizeof(g_extraLine1), "Client log: %s\n", g_logPath);
    std::snprintf(g_extraLine2, sizeof(g_extraLine2), "Process id: %lu\n", static_cast<unsigned long>(GetCurrentProcessId()));
    CrashReportInformation::setLines(std::vector<std::string>(), std::vector<std::string>{ g_extraLine1, g_extraLine2 });

    // no CRT abort message box / Windows error reporting box: the handlers below log and end the process themselves
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    std::signal(SIGABRT, &abortHandler);
    std::set_terminate(&terminateHandler);
    _set_purecall_handler(&pureCallHandler);
    _set_invalid_parameter_handler(&invalidParameterHandler);
    g_ourFilter = &unhandledFilter;
    SetUnhandledExceptionFilter(g_ourFilter);
    g_installed = true;
}

void CrashCapture::reassertFilter()
{
    if (!g_installed)
        return;
    LPTOP_LEVEL_EXCEPTION_FILTER const previous = SetUnhandledExceptionFilter(g_ourFilter);
    static int s_reported = 0;   // called every frame: the first replacements are reported, the rest are quietly undone
    if (previous && previous != g_ourFilter && s_reported < 5)
    {
        ++s_reported;
        char module[MAX_PATH];
        unsigned offset = 0;
        moduleOf(reinterpret_cast<void const *>(previous), module, sizeof(module), offset);
        char buffer[512];
        std::snprintf(buffer, sizeof(buffer), "[crash] The unhandled exception filter had been replaced by a filter in %s+0x%X; the crash capture filter is installed again\n", module, offset);
        emit(buffer);
    }
}

int CrashCapture::hookProcessExit()
{
    if (!g_realExitProcess)
    {
        HMODULE const kernel32 = GetModuleHandleA("kernel32.dll");
        HMODULE const kernelBase = GetModuleHandleA("kernelbase.dll");
        g_exitProcessAddresses[0] = kernel32 ? reinterpret_cast<void *>(GetProcAddress(kernel32, "ExitProcess")) : nullptr;
        g_exitProcessAddresses[1] = kernelBase ? reinterpret_cast<void *>(GetProcAddress(kernelBase, "ExitProcess")) : nullptr;
        g_terminateProcessAddresses[0] = kernel32 ? reinterpret_cast<void *>(GetProcAddress(kernel32, "TerminateProcess")) : nullptr;
        g_terminateProcessAddresses[1] = kernelBase ? reinterpret_cast<void *>(GetProcAddress(kernelBase, "TerminateProcess")) : nullptr;
        g_realExitProcess = reinterpret_cast<ExitProcessFn>(g_exitProcessAddresses[0] ? g_exitProcessAddresses[0] : g_exitProcessAddresses[1]);
        g_realTerminateProcess = reinterpret_cast<TerminateProcessFn>(g_terminateProcessAddresses[0] ? g_terminateProcessAddresses[0] : g_terminateProcessAddresses[1]);
        if (!g_realExitProcess || !g_realTerminateProcess)
        {
            g_realExitProcess = nullptr;
            g_realTerminateProcess = nullptr;
            return 0;
        }
    }

    int patched = 0;
    // CreateToolhelp32Snapshot(TH32CS_SNAPMODULE) fails with ERROR_BAD_LENGTH when the module list changes while it is being copied, and the documentation says to
    // call it again.  On a loaded machine another thread of the process (the loader's workers, a plugin that is still loading) does that often enough that,
    // without a retry, the hook is occasionally not installed and the exit not traced.  The snapshot can also fail with another
    // error while modules load (ERROR_PARTIAL_COPY), so every failure is retried, and when the snapshot never succeeds the loader's own list is walked
    // (K32EnumProcessModules, kernel32 on Windows 7 and later, looked up so nothing new is linked).  The executable's own imports are patched first in any case:
    // they are the ones Fatal's TerminateProcess and the CRT's ExitProcess go through.  patchModuleImports is idempotent (a patched entry no longer matches).
    patched += patchModuleImports(GetModuleHandleA(nullptr));
    HANDLE snapshot = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 100; ++attempt)
    {
        snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, GetCurrentProcessId());
        if (snapshot != INVALID_HANDLE_VALUE)
            break;
        Sleep(1);
    }
    const auto isSystemModule = [](char const *name) {
        return _stricmp(name, "kernel32.dll") == 0 || _stricmp(name, "kernelbase.dll") == 0 || _stricmp(name, "ntdll.dll") == 0;
    };
    if (snapshot != INVALID_HANDLE_VALUE)
    {
        MODULEENTRY32 entry;
        entry.dwSize = sizeof(entry);
        for (BOOL more = Module32First(snapshot, &entry); more; more = Module32Next(snapshot, &entry))
        {
            if (isSystemModule(entry.szModule))
                continue;
            patched += patchModuleImports(entry.hModule);
        }
        CloseHandle(snapshot);
        return patched;
    }
    typedef BOOL(WINAPI * EnumProcessModulesFn)(HANDLE, HMODULE *, DWORD, LPDWORD);
    HMODULE const kernel32 = GetModuleHandleA("kernel32.dll");
    EnumProcessModulesFn const enumModules = kernel32 ? reinterpret_cast<EnumProcessModulesFn>(reinterpret_cast<void *>(GetProcAddress(kernel32, "K32EnumProcessModules"))) : nullptr;
    HMODULE modules[1024];
    DWORD needed = 0;
    if (!enumModules || !enumModules(GetCurrentProcess(), modules, sizeof(modules), &needed))
        return patched;
    DWORD const count = (needed < sizeof(modules) ? needed : static_cast<DWORD>(sizeof(modules))) / sizeof(HMODULE);
    for (DWORD i = 0; i < count; ++i)
    {
        char path[MAX_PATH];
        if (!GetModuleFileNameA(modules[i], path, MAX_PATH))
            continue;
        char const *const slash = std::strrchr(path, '\\');
        if (isSystemModule(slash ? slash + 1 : path))
            continue;
        patched += patchModuleImports(modules[i]);
    }
    return patched;
}

// Seams for the tests of the two paths no crash test reaches (tests/w64d_03): the linker map parser and the RtlVirtualUnwind fallback walker.
size_t CrashCapture::Testing::parseMap(char const *text, size_t length, MapFunction *out, size_t maxOut)
{
    size_t lines = 1;
    for (size_t i = 0; i < length; ++i)
        if (text[i] == '\n')
            ++lines;
    std::vector<MapEntry> entries(lines);
    size_t const count = parseMapEntries(text, length, entries.data());
    size_t written = 0;
    for (size_t i = 0; i < count && written < maxOut; ++i, ++written)
    {
        out[written].rva = entries[i].rva;
        size_t const n = entries[i].nameLength < sizeof(out[written].name) - 1 ? entries[i].nameLength : sizeof(out[written].name) - 1;
        std::memcpy(out[written].name, text + entries[i].nameOffset, n);
        out[written].name[n] = 0;
    }
    return count;
}

int CrashCapture::Testing::unwindWithFallback(unsigned long long *pcs, int maxFrames)
{
    CONTEXT context;
    RtlCaptureContext(&context);
    int count = 0;
    while (count < maxFrames)
    {
        pcs[count++] = context.Rip;
        if (!unwindOneFrame(context))
            break;
    }
    return count;
}
