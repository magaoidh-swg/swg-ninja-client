// SetupMainDialog.cpp -- see SetupMainDialog.h.
#include "SetupMainDialog.h"

#include "SetupStrings.h"
#include "resource.h"
#ifdef SWG_SETUP_VULKAN_CHOICE
#include "VisualQuality.h"
#endif

#include <commctrl.h>
#include <cstdio>

namespace
{
#ifdef SWG_SETUP_VULKAN_CHOICE
    // Information, Graphics, Visual quality (0: its text is VisualQuality::tabText()), Sound, Game, Advanced, Debug
    const int s_pageCount = 7;
    const unsigned s_tabTexts[s_pageCount] = { 1083, 1080, 0, 1086, 1077, 1069, 1073 };
#else
    const int s_pageCount = 6;
    const unsigned s_tabTexts[s_pageCount] = { 1083, 1080, 1086, 1077, 1069, 1073 };
#endif
}

SwgClientSetupDlg::SwgClientSetupDlg() : SetupDialog(IDD_SWGCLIENTSETUP_DIALOG), m_icon(nullptr), m_tab(nullptr), m_activePage(-1)
{
    m_icon = LoadIconW(SetupStrings::getResourceModule(), MAKEINTRESOURCEW(IDR_MAINFRAME));
}

SwgClientSetupDlg::~SwgClientSetupDlg()
{
}

int SwgClientSetupDlg::pageCount()
{
    return s_pageCount;
}

std::wstring SwgClientSetupDlg::tabText(int index)
{
    if (index < 0 || index >= s_pageCount)
        return std::wstring();
#ifdef SWG_SETUP_VULKAN_CHOICE
    if (s_tabTexts[index] == 0)
        return VisualQuality::tabText();
#endif
    return SetupStrings::load(s_tabTexts[index]);
}

SetupPage *SwgClientSetupDlg::page(int index)
{
#ifdef SWG_SETUP_VULKAN_CHOICE
    // the Visual quality page after Graphics
    if (index == 2)
        return &m_pageVisualQuality;
    if (index > 2)
        --index;
#endif
    switch (index)
    {
    case 0:
        return &m_pageInformation;
    case 1:
        return &m_pageGraphics;
    case 2:
        return &m_pageSound;
    case 3:
        return &m_pageGame;
    case 4:
        return &m_pageAdvanced;
    case 5:
        return &m_pageDebug;
    default:
        return nullptr;
    }
}

// DoDataExchange binds the reset button
BOOL SwgClientSetupDlg::onInitDialog()
{
    SetupUi::setMainWindow(m_hwnd);   // CWinApp::m_pMainWnd = &dlg (set by InitInstance before DoModal)
    SendMessageW(m_hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(m_icon));
    SendMessageW(m_hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(m_icon));

    // the sheet occupies the client area above the buttons
    RECT client;
    GetClientRect(m_hwnd, &client);
    RECT okRect;
    GetWindowRect(item(IDOK), &okRect);
    MapWindowPoints(nullptr, m_hwnd, reinterpret_cast<POINT *>(&okRect), 2);
    RECT margin = { 4, 4, 0, 0 };
    MapDialogRect(m_hwnd, &margin);
    m_tab = CreateWindowExW(0, WC_TABCONTROLW, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS, margin.left, margin.top,
                            client.right - 2 * margin.left, okRect.top - 2 * margin.top, m_hwnd, nullptr, SetupStrings::getResourceModule(), nullptr);
    SendMessageW(m_tab, WM_SETFONT, SendMessageW(m_hwnd, WM_GETFONT, 0, 0), FALSE);
    SetWindowLongPtrW(m_hwnd, GWL_EXSTYLE, GetWindowLongPtrW(m_hwnd, GWL_EXSTYLE) | WS_EX_CONTROLPARENT);

    for (int i = 0; i < s_pageCount; ++i)
    {
        const std::wstring text = tabText(i);
        TCITEMW tab = {};
        tab.mask = TCIF_TEXT;
        tab.pszText = const_cast<wchar_t *>(text.c_str());
        SendMessageW(m_tab, TCM_INSERTITEMW, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(&tab));
    }
    SetDlgItemTextW(m_hwnd, IDC_BUTTON_RESET, SetupStrings::load(1089).c_str());
    activatePage(0);
    return TRUE;
}

void SwgClientSetupDlg::activatePage(int index)
{
    if (index == m_activePage)
        return;
    if (SetupPage *old = page(m_activePage))
    {
        old->onKillActive();
        ShowWindow(old->getHwnd(), SW_HIDE);
    }
    SetupPage *next = page(index);
    if (!next)
        return;
    if (!next->getHwnd())
    {
        next->createPage(m_hwnd);   // OnInitDialog of the page
        RECT area;
        GetWindowRect(m_tab, &area);
        MapWindowPoints(nullptr, m_hwnd, reinterpret_cast<POINT *>(&area), 2);
        SendMessageW(m_tab, TCM_ADJUSTRECT, FALSE, reinterpret_cast<LPARAM>(&area));
        SetWindowPos(next->getHwnd(), HWND_TOP, area.left, area.top, area.right - area.left, area.bottom - area.top, 0);
    }
    m_activePage = index;
    next->onSetActive();
    ShowWindow(next->getHwnd(), SW_SHOW);
    SendMessageW(m_tab, TCM_SETCURSEL, static_cast<WPARAM>(index), 0);
}

bool SwgClientSetupDlg::onCommand(WORD id, WORD code, HWND control)
{
    if (id == IDC_BUTTON_RESET && code == BN_CLICKED)
    {
        onResetOptions();
        return true;
    }
    return SetupDialog::onCommand(id, code, control);
}

INT_PTR SwgClientSetupDlg::onMessage(UINT message, WPARAM, LPARAM lParam, bool &handled)
{
    handled = false;
    switch (message)
    {
    case WM_NOTIFY:
    {
        const NMHDR *header = reinterpret_cast<const NMHDR *>(lParam);
        if (header->hwndFrom == m_tab && header->code == TCN_SELCHANGE)
        {
            activatePage(static_cast<int>(SendMessageW(m_tab, TCM_GETCURSEL, 0, 0)));
            handled = true;
        }
        return 0;
    }
    case WM_PAINT:
        if (IsIconic(m_hwnd))
        {
            onPaint();
            handled = true;
        }
        return 0;
    case WM_QUERYDRAGICON:
        handled = true;
        SetWindowLongPtrW(m_hwnd, DWLP_MSGRESULT, reinterpret_cast<LONG_PTR>(m_icon));
        return TRUE;
    default:
        return 0;
    }
}

void SwgClientSetupDlg::onPaint()
{
    PAINTSTRUCT paint;
    const HDC dc = BeginPaint(m_hwnd, &paint);
    SendMessageW(m_hwnd, WM_ICONERASEBKGND, reinterpret_cast<WPARAM>(dc), 0);
    const int iconWidth = GetSystemMetrics(SM_CXICON);
    const int iconHeight = GetSystemMetrics(SM_CYICON);
    RECT rect;
    GetClientRect(m_hwnd, &rect);
    DrawIcon(dc, (rect.right - rect.left - iconWidth + 1) / 2, (rect.bottom - rect.top - iconHeight + 1) / 2, m_icon);
    EndPaint(m_hwnd, &paint);
}

void SwgClientSetupDlg::onResetOptions()
{
    std::remove("local_machine_options.iff");
    const std::wstring text = SetupStrings::load(90);
    MessageBoxW(m_hwnd, text.c_str(), SetupUi::getApplicationTitle().c_str(), MB_OK);
}
