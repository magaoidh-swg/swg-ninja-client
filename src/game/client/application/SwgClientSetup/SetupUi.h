// SetupUi.h -- the window layer of the SwgClientSetup reconstruction.
//
// The original builds its UI with MFC 8.0 (statically linked): CDialog, CPropertySheet/CPropertyPage, DDX. MFC is not available in the
// portable toolchain (no atlmfc) and is library code, so the reconstruction drives the same dialog templates (SwgClientSetup.rc, rebuilt
// from the original's resources) with plain Win32: SetupDialog replaces CDialog (modal and modeless), SetupPage replaces CPropertyPage and
// the main dialog hosts the pages in a tab control the way the original's child CPropertySheet does (pages are created on first activation,
// OnSetActive / OnKillActive are called on tab changes). Each handler carries the address of the original handler it reproduces.
#ifndef SWG_CLIENT_SETUP_SETUP_UI_H
#define SWG_CLIENT_SETUP_SETUP_UI_H

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <string>

namespace SetupUi
{
    void setMainWindow(HWND window);
    HWND getMainWindow();
    std::wstring getApplicationTitle();   // CWinApp::m_pszAppName: the executable name without extension (no AFX_IDS_APP_TITLE string)
    int messageBox(const std::wstring &text, UINT type);   // AfxMessageBox
    void setItemText(HWND dialog, int id, const std::wstring &text);   // DDX_Text, save direction
    bool copyTextToClipboard(const wchar_t *text);
    int getRadio(HWND dialog, int firstId);                 // DDX_Radio, load direction (-1 when none checked)
    void setRadio(HWND dialog, int firstId, int index);    // DDX_Radio, save direction
}

// CDialog replacement
class SetupDialog
{
public:
    explicit SetupDialog(int templateId);
    virtual ~SetupDialog();
    SetupDialog(const SetupDialog &) = delete;
    SetupDialog &operator=(const SetupDialog &) = delete;

    virtual INT_PTR doModal(HWND parent);
    bool createModeless(HWND parent);
    void destroy();
    HWND getHwnd() const { return m_hwnd; }
    int getTemplateId() const { return m_templateId; }
    void endDialog(INT_PTR result);

protected:
    virtual BOOL onInitDialog() { return TRUE; }
    virtual bool onCommand(WORD id, WORD code, HWND control);   // true when handled
    virtual void onOK();       // CDialog::OnOK: EndDialog(IDOK)
    virtual void onCancel();   // CDialog::OnCancel: EndDialog(IDCANCEL)
    virtual INT_PTR onMessage(UINT message, WPARAM wParam, LPARAM lParam, bool &handled);

    HWND item(int id) const { return GetDlgItem(m_hwnd, id); }
    void setText(int id, const std::wstring &text) const { SetupUi::setItemText(m_hwnd, id, text); }
    bool isChecked(int id) const { return IsDlgButtonChecked(m_hwnd, id) == BST_CHECKED; }
    void setChecked(int id, bool checked) const { CheckDlgButton(m_hwnd, id, checked ? BST_CHECKED : BST_UNCHECKED); }

    HWND m_hwnd;
    bool m_modal;

private:
    static INT_PTR CALLBACK dialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    int m_templateId;
};

#endif
