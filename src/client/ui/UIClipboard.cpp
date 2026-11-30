// UIClipboard.cpp -- see UIClipboard.h.
#include "UIClipboard.h"
#include "AutomatedDesktop.h"

#include "UIOutputStream.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstring>

namespace
{
    UIClipboard *s_instance = nullptr;
    UIString *s_testStorage = nullptr;
    UIString s_headlessStorage;
}

UIClipboard &UIClipboard::gUIClipboard()
{
    if (!s_instance)
        s_instance = new UIClipboard;
    return *s_instance;
}

void UIClipboard::SetTestStorage(UIString *storage) { s_testStorage = storage; }

void UIClipboard::SetText(const UIString &text)
{
    if (s_testStorage)
    {
        *s_testStorage = text;
        return;
    }
    if (AutomatedDesktop::isHeadless())
    {
        s_headlessStorage = text;
        return;
    }
    if (!OpenClipboard(nullptr))
        return;
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, (text.size() + 1) * sizeof(char16_t));
    if (memory)
    {
        void *locked = GlobalLock(memory);
        if (!locked)
        {
            GlobalFree(memory);
        }
        else
        {
            std::memcpy(locked, text.c_str(), (text.size() + 1) * sizeof(char16_t));
            GlobalUnlock(memory);
            EmptyClipboard();
            if (SetClipboardData(CF_UNICODETEXT, memory) == nullptr)
            {
                char message[256];
                std::snprintf(message, sizeof(message), "Clipboard fail: error: %d\n", static_cast<int>(GetLastError()));
                OutputDebugStringA(message);
            }
        }
    }
    CloseClipboard();
}

void UIClipboard::GetText(UIString &out) const
{
    if (s_testStorage)
    {
        out = *s_testStorage;
        return;
    }
    if (AutomatedDesktop::isHeadless())
    {
        out = s_headlessStorage;
        return;
    }
    if (!OpenClipboard(nullptr))
    {
        *GetUIOutputStream() << "UIClipboard OpenFailed GetLastError " << static_cast<int>(GetLastError()) << "\n";
        out.clear();
        return;
    }
    const HANDLE data = GetClipboardData(CF_UNICODETEXT);
    if (data)
    {
        out = UIString(static_cast<const char16_t *>(data));
    }
    else
    {
        *GetUIOutputStream() << "UIClipboard ReturnedNull GetLastError " << static_cast<int>(GetLastError()) << "\n";
        out.clear();
    }
    CloseClipboard();
}

void UIClipboard::EraseText() { mText.clear(); }
