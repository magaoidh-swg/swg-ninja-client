// SetupUi.cpp -- see SetupUi.h.
#include "SetupUi.h"

#include "SetupStrings.h"

#include <cwchar>
#include <vector>

namespace
{
    HWND s_mainWindow = nullptr;
}

namespace SetupUi
{

void setMainWindow(HWND window)
{
    s_mainWindow = window;
}

HWND getMainWindow()
{
    return s_mainWindow;
}

std::wstring getApplicationTitle()
{
    wchar_t path[MAX_PATH];
    const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH)
        return L"SwgClientSetup";
    std::wstring name = path;
    const size_t slash = name.find_last_of(L"\\/");
    if (slash != std::wstring::npos)
        name = name.substr(slash + 1);
    const size_t dot = name.find_last_of(L'.');
    if (dot != std::wstring::npos)
        name = name.substr(0, dot);
    return name;
}

int messageBox(const std::wstring &text, UINT type)
{
    HWND owner = s_mainWindow;
    if (owner && !IsWindowEnabled(owner))
        owner = nullptr;
    return MessageBoxW(owner, text.c_str(), getApplicationTitle().c_str(), type | MB_TASKMODAL);
}

void setItemText(HWND dialog, int id, const std::wstring &text)
{
    SetDlgItemTextW(dialog, id, text.c_str());
}

bool copyTextToClipboard(const wchar_t *text)
{
    if (!OpenClipboard(s_mainWindow) || !EmptyClipboard())
        return false;
    size_t characters = 1;
    for (const wchar_t *p = text; *p; ++p)
    {
        if (*p == L'\n')
            ++characters;
        ++characters;
    }
    const HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, characters * sizeof(wchar_t));
    if (!memory)
    {
        CloseClipboard();
        return false;
    }
    wchar_t *out = static_cast<wchar_t *>(GlobalLock(memory));
    for (; *text; ++text)
    {
        if (*text == L'\n')
            *out++ = L'\r';
        *out++ = *text;
    }
    // the original does not write the terminating NUL (GMEM_MOVEABLE memory is not zeroed); the reconstruction terminates the text
    *out = 0;
    if (!GlobalUnlock(memory) && GetLastError() == NO_ERROR)
    {
        if (SetClipboardData(CF_UNICODETEXT, memory))
            return CloseClipboard() != FALSE;
    }
    else
        GlobalFree(memory);
    return false;
}

int getRadio(HWND dialog, int firstId)
{
    int index = 0;
    for (HWND control = GetDlgItem(dialog, firstId); control; ++index)
    {
        if (SendMessageW(control, BM_GETCHECK, 0, 0) == BST_CHECKED)
            return index;
        control = GetNextDlgGroupItem(dialog, control, FALSE);
        if (!control || control == GetDlgItem(dialog, firstId))
            break;
    }
    return -1;
}

void setRadio(HWND dialog, int firstId, int index)
{
    int i = 0;
    for (HWND control = GetDlgItem(dialog, firstId); control; ++i)
    {
        SendMessageW(control, BM_SETCHECK, i == index ? BST_CHECKED : BST_UNCHECKED, 0);
        control = GetNextDlgGroupItem(dialog, control, FALSE);
        if (!control || control == GetDlgItem(dialog, firstId))
            break;
    }
}

}

SetupDialog::SetupDialog(int templateId) : m_hwnd(nullptr), m_modal(false), m_templateId(templateId)
{
}

SetupDialog::~SetupDialog()
{
    if (m_hwnd && !m_modal)
        DestroyWindow(m_hwnd);
}

INT_PTR SetupDialog::doModal(HWND parent)
{
    m_modal = true;
    return DialogBoxParamW(SetupStrings::getResourceModule(), MAKEINTRESOURCEW(m_templateId), parent, dialogProc, reinterpret_cast<LPARAM>(this));
}

bool SetupDialog::createModeless(HWND parent)
{
    m_modal = false;
    return CreateDialogParamW(SetupStrings::getResourceModule(), MAKEINTRESOURCEW(m_templateId), parent, dialogProc, reinterpret_cast<LPARAM>(this)) != nullptr;
}

void SetupDialog::destroy()
{
    if (m_hwnd)
    {
        DestroyWindow(m_hwnd);
        m_hwnd = nullptr;
    }
}

void SetupDialog::endDialog(INT_PTR result)
{
    if (m_modal)
        EndDialog(m_hwnd, result);
    else
        destroy();
}

bool SetupDialog::onCommand(WORD id, WORD, HWND)
{
    if (id == IDOK)
    {
        onOK();
        return true;
    }
    if (id == IDCANCEL)
    {
        onCancel();
        return true;
    }
    return false;
}

void SetupDialog::onOK()
{
    endDialog(IDOK);
}

void SetupDialog::onCancel()
{
    endDialog(IDCANCEL);
}

INT_PTR SetupDialog::onMessage(UINT, WPARAM, LPARAM, bool &handled)
{
    handled = false;
    return 0;
}

INT_PTR CALLBACK SetupDialog::dialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    SetupDialog *self = nullptr;
    if (message == WM_INITDIALOG)
    {
        self = reinterpret_cast<SetupDialog *>(lParam);
        SetWindowLongPtrW(window, DWLP_USER, reinterpret_cast<LONG_PTR>(self));
        self->m_hwnd = window;
        return self->onInitDialog();
    }
    self = reinterpret_cast<SetupDialog *>(GetWindowLongPtrW(window, DWLP_USER));
    if (!self)
        return FALSE;
    bool handled = false;
    const INT_PTR result = self->onMessage(message, wParam, lParam, handled);
    if (handled)
        return result;
    switch (message)
    {
    case WM_COMMAND:
        return self->onCommand(LOWORD(wParam), HIWORD(wParam), reinterpret_cast<HWND>(lParam)) ? TRUE : FALSE;
    case WM_NCDESTROY:
        self->m_hwnd = nullptr;
        SetWindowLongPtrW(window, DWLP_USER, 0);
        return FALSE;
    default:
        return FALSE;
    }
}
