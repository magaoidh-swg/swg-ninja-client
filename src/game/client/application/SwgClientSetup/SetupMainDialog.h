// SetupMainDialog.h -- SwgClientSetupDlg (vtable, IDD 105): the options editor window.
//
// The original embeds a child CPropertySheet (+0x8C8) with the six pages (Information, Graphics, Sound, Game, Advanced, Debug, in that
// order; the tab texts are strings 1083, 1080, 1086, 1077, 1069, 1073) above the OK and "Reset in-game options" buttons.  x64 with the Vulkan choice:
// a seventh page, "Visual quality", after Graphics.
#ifndef SWG_CLIENT_SETUP_SETUP_MAIN_DIALOG_H
#define SWG_CLIENT_SETUP_SETUP_MAIN_DIALOG_H

#include "SetupPages.h"
#include "SetupUi.h"

class SwgClientSetupDlg : public SetupDialog
{
public:
    SwgClientSetupDlg();
    ~SwgClientSetupDlg() override;

    // the tabs in order (public so a test can check the order without a window)
    static int pageCount();
    static std::wstring tabText(int index);
    SetupPage *page(int index);

protected:
    BOOL onInitDialog() override;
    bool onCommand(WORD id, WORD code, HWND control) override;
    INT_PTR onMessage(UINT message, WPARAM wParam, LPARAM lParam, bool &handled) override;

private:
    void onPaint();
    void onResetOptions();
    void activatePage(int index);

    HICON m_icon;                              // +0x74
    HWND m_tab;
    int m_activePage;
    PageInformation m_pageInformation;         // +0x78
    PageGraphics m_pageGraphics;               // +0x174
#ifdef SWG_SETUP_VULKAN_CHOICE
    PageVisualQuality m_pageVisualQuality;     // no original counterpart: the tab after Graphics
#endif
    PageSound m_pageSound;                     // +0x3B8
    PageAdvanced m_pageAdvanced;               // +0x4FC
    PageGame m_pageGame;                       // +0x618
    PageDebug m_pageDebug;                     // +0x81C
};

#endif
