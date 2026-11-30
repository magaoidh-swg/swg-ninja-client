// No desktop/window/input test: patch the executable's imports before calling
// Os so even a broken guard cannot launch a browser or touch the clipboard.
#include "Os.h"
#include <windows.h>
#include <shellapi.h>
#include <cstring>

namespace
{
    int shellCalls = 0, clipboardCalls = 0;
    HINSTANCE WINAPI fakeShell(HWND, LPCSTR, LPCSTR, LPCSTR, LPCSTR, int)
    {
        ++shellCalls;
        return reinterpret_cast<HINSTANCE>(33);
    }
    BOOL WINAPI fakeOpenClipboard(HWND) { ++clipboardCalls; return FALSE; }

    bool patchImport(const char *name, void *replacement)
    {
        unsigned char *base = reinterpret_cast<unsigned char *>(GetModuleHandleA(nullptr));
        const IMAGE_DOS_HEADER *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
        const IMAGE_NT_HEADERS *nt = reinterpret_cast<const IMAGE_NT_HEADERS *>(base + dos->e_lfanew);
        const IMAGE_DATA_DIRECTORY &dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
        if (!dir.VirtualAddress) return false;
        for (const IMAGE_IMPORT_DESCRIPTOR *imp = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR *>(base + dir.VirtualAddress); imp->Name; ++imp)
        {
            const IMAGE_THUNK_DATA *names = reinterpret_cast<const IMAGE_THUNK_DATA *>(base + (imp->OriginalFirstThunk ? imp->OriginalFirstThunk : imp->FirstThunk));
            IMAGE_THUNK_DATA *iat = reinterpret_cast<IMAGE_THUNK_DATA *>(base + imp->FirstThunk);
            for (; names->u1.AddressOfData; ++names, ++iat)
            {
                if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
                const char *importName = reinterpret_cast<const char *>(reinterpret_cast<const IMAGE_IMPORT_BY_NAME *>(base + names->u1.AddressOfData)->Name);
                if (std::strcmp(importName, name) != 0) continue;
                DWORD old = 0;
                if (!VirtualProtect(&iat->u1.Function, sizeof(void *), PAGE_READWRITE, &old)) return false;
                iat->u1.Function = reinterpret_cast<ULONG_PTR>(replacement);
                VirtualProtect(&iat->u1.Function, sizeof(void *), old, &old);
                return true;
            }
        }
        return false;
    }
}

int main()
{
    if (!patchImport("ShellExecuteA", reinterpret_cast<void *>(&fakeShell)) ||
        !patchImport("OpenClipboard", reinterpret_cast<void *>(&fakeOpenClipboard))) return 1;
    SetEnvironmentVariableA("SWG_RECON_TEST_HEADLESS", "1");
    if (Os::openURL("example.invalid") || Os::copyTextToClipboard("test") || shellCalls || clipboardCalls) return 2;
    SetEnvironmentVariableA("SWG_RECON_TEST_HEADLESS", nullptr);
    if (!Os::openURL("example.invalid") || Os::copyTextToClipboard("test")) return 3;
    return shellCalls == 1 && clipboardCalls == 1 ? 0 : 4;
}
