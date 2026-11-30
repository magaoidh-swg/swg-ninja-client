// Test-harness support: keeps test binaries from opening modal
// error dialogs on the desktop. Debug CRT assertions ("Debug Assertion Failed!" with
// Abort/Retry/Ignore), abort() message boxes, invalid-parameter reports and Windows error boxes
// are written to stderr instead, and the process fails at once. ctest then records the message
// in its log rather than hanging until the timeout or depending on a click.
// Linked as an object into the test targets (swg_attach_no_error_dialogs in tests/CMakeLists.txt), so each module
// (exe and test DLL, each with its own static CRT) installs it before main().
//
// user32 MessageBoxA / MessageBoxW / MessageBoxExA / MessageBoxExW are redirected, for the whole process, to a stub that prints the
// caption and text to stderr and exits with code 3. The redirection patches the function entry, so it also covers a C runtime that
// reports its runtime errors through __crtMessageBoxA: that function looks MessageBoxA up with GetProcAddress, so no import-table
// patch would catch it.

#include <windows.h>

#include <crtdbg.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <initializer_list>

namespace
{
    void __cdecl invalidParameter(wchar_t const *expression, wchar_t const *function, wchar_t const *file, unsigned int line, uintptr_t)
    {
        fwprintf(stderr, L"CRT invalid parameter: %ls in %ls (%ls:%u)\n",
            expression ? expression : L"?", function ? function : L"?", file ? file : L"?", line);
        std::fflush(stderr);
        std::_Exit(3);
    }

    int WINAPI messageBoxStubA(HWND, LPCSTR text, LPCSTR caption, UINT)
    {
        std::fprintf(stderr, "MessageBox blocked in a test process: [%s] %s\n", caption ? caption : "", text ? text : "");
        std::fflush(stderr);
        std::_Exit(3);
    }
    int WINAPI messageBoxStubW(HWND, LPCWSTR text, LPCWSTR caption, UINT)
    {
        std::fwprintf(stderr, L"MessageBox blocked in a test process: [%ls] %ls\n", caption ? caption : L"", text ? text : L"");
        std::fflush(stderr);
        std::_Exit(3);
    }
    int WINAPI messageBoxExStubA(HWND window, LPCSTR text, LPCSTR caption, UINT type, WORD) { return messageBoxStubA(window, text, caption, type); }
    int WINAPI messageBoxExStubW(HWND window, LPCWSTR text, LPCWSTR caption, UINT type, WORD) { return messageBoxStubW(window, text, caption, type); }

    // keeps user32 a static import of every test module, so it is loaded (and redirected) before any test code runs (its value is not used:
    // it is set by a dynamic initialiser that runs after this file's init_seg(lib) object)
    void *volatile s_user32Anchor = reinterpret_cast<void *>(&::MessageBoxA);

    // a 5-byte jmp stub over the entry of the user32 function; the original is never called again. A module that finds the
    // entry already redirected (the exe and a test DLL each run this) leaves it alone.
    void redirect(HMODULE user32, const char *name, const void *stub)
    {
        unsigned char *entry = reinterpret_cast<unsigned char *>(::GetProcAddress(user32, name));
        if (!entry || entry[0] == 0xE9)
            return;
        DWORD old = 0;
        if (!::VirtualProtect(entry, 5, PAGE_EXECUTE_READWRITE, &old))
            return;
        const intptr_t displacement = reinterpret_cast<intptr_t>(stub) - reinterpret_cast<intptr_t>(entry + 5);
        entry[0] = 0xE9;
        std::memcpy(entry + 1, &displacement, 4);
        DWORD ignored = 0;
        ::VirtualProtect(entry, 5, old, &ignored);
        ::FlushInstructionCache(::GetCurrentProcess(), entry, 5);
    }

    void redirectMessageBoxes()
    {
        HMODULE user32 = ::GetModuleHandleA("user32.dll");
        if (!user32)
            return;
        redirect(user32, "MessageBoxA", reinterpret_cast<const void *>(&messageBoxStubA));
        redirect(user32, "MessageBoxW", reinterpret_cast<const void *>(&messageBoxStubW));
        redirect(user32, "MessageBoxExA", reinterpret_cast<const void *>(&messageBoxExStubA));
        redirect(user32, "MessageBoxExW", reinterpret_cast<const void *>(&messageBoxExStubW));
    }

    struct NoErrorDialogs
    {
        NoErrorDialogs()
        {
            ::SetErrorMode(::GetErrorMode() | SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
            _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
            _set_invalid_parameter_handler(invalidParameter);
            redirectMessageBoxes();
            for (int type : {_CRT_WARN, _CRT_ERROR, _CRT_ASSERT})
            {
                _CrtSetReportMode(type, _CRTDBG_MODE_FILE | _CRTDBG_MODE_DEBUG);
                _CrtSetReportFile(type, _CRTDBG_FILE_STDERR);
            }
        }
    };

#pragma warning(disable : 4073) // initializers put in library initialization area
#pragma init_seg(lib)
    NoErrorDialogs const s_noErrorDialogs;
}
