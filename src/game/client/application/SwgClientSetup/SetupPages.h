// SetupPages.h -- the six property pages of SwgClientSetup (Information, Graphics, Sound, Game, Advanced, Debug).
//
// Every page writes its controls straight into Options (or the registry) whenever a control changes (the original's ON_BN_CLICKED /
// ON_CBN_SELCHANGE handlers), so the main dialog's OK only has to call Options::save(). The labels are set from the string table on
// OnInitDialog and OnSetActive (DDX_Text of CStrings loaded with LoadString), like the original.
#ifndef SWG_CLIENT_SETUP_SETUP_PAGES_H
#define SWG_CLIENT_SETUP_SETUP_PAGES_H

#include "SetupUi.h"

#include <string>

class SetupPage : public SetupDialog
{
public:
    explicit SetupPage(int templateId) : SetupDialog(templateId) {}
    bool createPage(HWND parent);              // the CPropertySheet creates a page on its first activation
    virtual void onSetActive() {}              // CPropertyPage::OnSetActive overrides (vtable slot 89)
    virtual void onKillActive() {}             // CPropertyPage::OnKillActive overrides (vtable slot 90)

protected:
    void onOK() override {}                    // Enter / Escape inside a page belong to the sheet's parent
    void onCancel() override {}
};

class PageInformation : public SetupPage      // vtable, IDD 106
{
public:
    PageInformation();
    void onSetActive() override;

protected:
    BOOL onInitDialog() override;
    bool onCommand(WORD id, WORD code, HWND control) override;

private:
    void update();
    void onCopyToClipboard();
};

class PageGraphics : public SetupPage         // vtable, IDD 107
{
public:
    PageGraphics();
    void onSetActive() override;
    void onKillActive() override;

protected:
    BOOL onInitDialog() override;
    bool onCommand(WORD id, WORD code, HWND control) override;

private:
    void setLabels();
    void apply();
};

class PageSound : public SetupPage            // vtable, IDD 108
{
public:
    PageSound();
    void onSetActive() override;

protected:
    BOOL onInitDialog() override;
    bool onCommand(WORD id, WORD code, HWND control) override;

private:
    void setLabels();
    void apply();
};

class PageGame : public SetupPage             // vtable, IDD 1059
{
public:
    PageGame();
    void onSetActive() override;

protected:
    BOOL onInitDialog() override;
    bool onCommand(WORD id, WORD code, HWND control) override;

private:
    void setLabels();
    void apply();
    void onJoystickChanged();
    void onEnableJoystick();
    void onLanguageChanged();
    bool m_languageChanged;                    // +0x200
    std::wstring m_defaultLocale;              // +0x1F8
    std::wstring m_fontLocale;                 // +0x1FC
};

class PageAdvanced : public SetupPage         // vtable, IDD 109
{
public:
    PageAdvanced();
    void onSetActive() override;

protected:
    BOOL onInitDialog() override;
    bool onCommand(WORD id, WORD code, HWND control) override;

private:
    void update();
    void apply();
};

class PageDebug : public SetupPage            // vtable, IDD 110
{
public:
    PageDebug();
    void onSetActive() override;

protected:
    BOOL onInitDialog() override;
    bool onCommand(WORD id, WORD code, HWND control) override;

private:
    void setLabels();
    void updateValues();
};

#endif
