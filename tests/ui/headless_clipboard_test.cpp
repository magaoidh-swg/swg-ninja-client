// Headless UI clipboard regression. Mock OpenClipboard before invoking any
// UI code so even a broken guard cannot read or overwrite the real clipboard.
#include "UIClipboard.h"
#include <windows.h>
#include <cstring>

namespace
{
    int clipboardCalls = 0;
    BOOL WINAPI fakeOpenClipboard(HWND) { ++clipboardCalls; return FALSE; }

    bool patchOpenClipboard()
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
                const char *name = reinterpret_cast<const char *>(reinterpret_cast<const IMAGE_IMPORT_BY_NAME *>(base + names->u1.AddressOfData)->Name);
                if (std::strcmp(name, "OpenClipboard") != 0) continue;
                DWORD old = 0;
                if (!VirtualProtect(&iat->u1.Function, sizeof(void *), PAGE_READWRITE, &old)) return false;
                iat->u1.Function = reinterpret_cast<ULONG_PTR>(&fakeOpenClipboard);
                VirtualProtect(&iat->u1.Function, sizeof(void *), old, &old);
                return true;
            }
        }
        return false;
    }
}

int main()
{
    if (!patchOpenClipboard()) return 1;
    UIClipboard::SetTestStorage(nullptr);
    SetEnvironmentVariableA("SWG_RECON_TEST_HEADLESS", "1");
    UIClipboard &clipboard = UIClipboard::gUIClipboard();
    const UIString expected = u"one \u03bb two";
    clipboard.SetText(expected);
    UIString actual;
    clipboard.GetText(actual);
    if (actual != expected || clipboardCalls != 0) return 2;
    clipboard.SetText(UIString());
    clipboard.GetText(actual);
    if (!actual.empty() || clipboardCalls != 0) return 3;
    // Explicit fixture storage retains precedence even in automated mode.
    UIString fixture;
    UIClipboard::SetTestStorage(&fixture);
    clipboard.SetText(expected);
    clipboard.GetText(actual);
    if (actual != expected || fixture != expected || clipboardCalls != 0) return 4;
    UIClipboard::SetTestStorage(nullptr);
    SetEnvironmentVariableA("SWG_RECON_TEST_HEADLESS", nullptr);
    clipboard.SetText(expected);
    clipboard.GetText(actual);
    return clipboardCalls == 2 ? 0 : 5;
}
