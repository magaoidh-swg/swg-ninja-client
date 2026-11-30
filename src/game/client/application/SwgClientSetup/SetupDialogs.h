// SetupDialogs.h -- the stand-alone dialogs of SwgClientSetup: the crash-log wizard (DialogMinidump, DialogStationId,
// DialogHardwareInformation, DialogContact, DialogFinish), MessageBox2 and DialogProgress.
//
// The survey templates IDD_DIALOG_FEEDBACK (113) / IDD_DIALOG_QUESTION (115) and the strings constructed by static initialisers
// ("Header", "Question", "Button", ...) are left over from a removed survey feature: no code of the original uses
// them, so they have no class here either.
#ifndef SWG_CLIENT_SETUP_SETUP_DIALOGS_H
#define SWG_CLIENT_SETUP_SETUP_DIALOGS_H

#include "Reporting.h"
#include "SetupUi.h"

#include <string>

// The four radio-button pages of the wizard share one layout: an explanation, a question, two radio buttons (IDC_RADIO_YES / IDC_RADIO_NO),
// Cancel and Next. Next stores (radio == 0) through the page's setter and ends with IDOK; Cancel ends with IDCANCEL.
class WizardDialog : public SetupDialog
{
public:
    struct Texts
    {
        int explanationId;    // control
        int questionId;       // control
        unsigned explanation; // string ids
        unsigned question;
        unsigned yes;
        unsigned no;
    };
    typedef bool (*Getter)();
    typedef void (*Setter)(bool);

    WizardDialog(int templateId, const Texts &texts, Getter getter, Setter setter);

protected:
    BOOL onInitDialog() override;
    bool onCommand(WORD id, WORD code, HWND control) override;
    void onOK() override;

private:
    void onNext();
    Texts m_texts;
    Getter m_getter;
    Setter m_setter;
    int m_radio;   // +0x74, -1 until OnInitDialog
};

class DialogMinidump : public WizardDialog            // vtable, IDD 112
{
public:
    DialogMinidump();
};

class DialogStationId : public WizardDialog           // vtable, IDD 1062
{
public:
    DialogStationId();
};

class DialogHardwareInformation : public WizardDialog // vtable, IDD 1071
{
public:
    DialogHardwareInformation();
};

class DialogContact : public WizardDialog             // vtable, IDD 1067
{
public:
    DialogContact();
};

class DialogFinish : public SetupDialog               // vtable, IDD 1075
{
public:
    DialogFinish();

protected:
    BOOL onInitDialog() override;
    bool onCommand(WORD id, WORD code, HWND control) override;
};

// "Configure" of the Debug page and the first launcher run: the crash-log / hardware-survey / contact wizard
void runCrashLogWizard();

// A message box with up to three buttons (Continue / Quit / Go to web page) and an optional "do not show again" check box whose state is
// kept as a DWORD value under ClientRegistry::getMessageBoxKeyName().
class MessageBox2 : public SetupDialog                // vtable, IDD 114
{
public:
    explicit MessageBox2(const std::wstring &message);
    void setOkText(const std::wstring &text);
    void setCancelText(const std::wstring &text);
    void setWebPage(const std::wstring &buttonText, const std::wstring &url);
    void setDoNotShowAgain(const std::wstring &checkText, const std::wstring &valueName);
    INT_PTR doModal(HWND parent) override;

protected:
    BOOL onInitDialog() override;
    bool onCommand(WORD id, WORD code, HWND control) override;
    void onOK() override;

private:
    void onWebPage();
    std::wstring m_message;     // +0x1C4
    std::wstring m_okText;      // +0x1C8 "Okay"
    std::wstring m_cancelText;  // +0x1CC "Cancel"
    std::wstring m_webText;     // +0x1D0
    std::wstring m_url;         // +0x1D4
    std::wstring m_checkText;   // +0x1D8
    std::wstring m_valueName;   // +0x1DC
};

// Modeless progress window used while crash dumps are sent (IDD 1055)
class DialogProgress : public SetupDialog, public Reporting::CrashUi
{
public:
    DialogProgress();
    ~DialogProgress() override;

    bool create(HWND parent);
    void setRange(int lower, int upper);
    void setStep(int step);
    int setPos(int position);
    int stepIt();
    void setStatus(const std::wstring &text);
    bool checkCancelButton();

    // Reporting::CrashUi
    void beginProgress(int count) override;
    void setProgressText(const std::wstring &text) override;
    bool stepAndCheckCancel() override;
    void endProgress() override;
    void showCrashMessage(const std::wstring &text) override;

protected:
    BOOL onInitDialog() override;
    void onCancel() override;

private:
    void pumpMessages();
    void updatePercent(int position);
    void reEnableParent();
    int m_captionId;     // +0xC8 (0x421 = "Transmitting diagnostic files...")
    int m_lower;         // +0xCC
    int m_upper;         // +0xD0
    int m_step;          // +0xD4
    bool m_cancelled;    // +0xD8
    bool m_parentDisabled;   // +0xDC
    HWND m_parent;       // +0x68
};

#endif
