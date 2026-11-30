// SetupDialogs.cpp -- see SetupDialogs.h.
#include "SetupDialogs.h"

#include "ClientRegistry.h"
#include "Options.h"
#include "SetupStrings.h"
#include "SetupText.h"
#include "resource.h"

#include <commctrl.h>
#include <shellapi.h>

namespace
{
    bool getIncludeStationId() { return Options::getIncludeStationId(); }
    void setIncludeStationId(bool value) { Options::setIncludeStationId(value); }
    bool getAllowCustomerContact() { return Options::getAllowCustomerContact(); }
    void setAllowCustomerContact(bool value) { Options::setAllowCustomerContact(value); }

    // string ids shared by the wizard pages
    const unsigned IDS_CANCEL = 71;
    const unsigned IDS_NEXT = 72;
    const unsigned IDS_FINISH = 73;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// WizardDialog

WizardDialog::WizardDialog(int templateId, const Texts &texts, Getter getter, Setter setter)
    : SetupDialog(templateId), m_texts(texts), m_getter(getter), m_setter(setter), m_radio(-1)
{
}

// shared by DialogMinidump, DialogStationId, DialogHardwareInformation and DialogContact
BOOL WizardDialog::onInitDialog()
{
    m_radio = m_getter() ? 0 : 1;
    // DoDataExchange, save direction
    SetupUi::setRadio(m_hwnd, IDC_RADIO_YES, m_radio);
    setText(m_texts.explanationId, SetupStrings::load(m_texts.explanation));
    setText(m_texts.questionId, SetupStrings::load(m_texts.question));
    setText(IDC_RADIO_YES, SetupStrings::load(m_texts.yes));
    setText(IDC_RADIO_NO, SetupStrings::load(m_texts.no));
    setText(IDC_BUTTON_CANCEL, SetupStrings::load(IDS_CANCEL));
    setText(IDC_BUTTON_NEXT, SetupStrings::load(IDS_NEXT));
    return TRUE;
}

bool WizardDialog::onCommand(WORD id, WORD code, HWND control)
{
    if (id == IDC_BUTTON_NEXT && code == BN_CLICKED)
    {
        onNext();
        return true;
    }
    if (id == IDC_BUTTON_CANCEL && code == BN_CLICKED)
    {
        onCancel();   // CDialog::OnCancel
        return true;
    }
    return SetupDialog::onCommand(id, code, control);
}

void WizardDialog::onOK()
{
    // the Enter key reaches CDialog::OnOK (IDOK is not a button of these templates): the dialog ends with IDOK without storing the choice
    m_radio = SetupUi::getRadio(m_hwnd, IDC_RADIO_YES);
    endDialog(IDOK);
}

// shared by DialogMinidump, DialogStationId, DialogHardwareInformation and DialogContact
void WizardDialog::onNext()
{
    m_radio = SetupUi::getRadio(m_hwnd, IDC_RADIO_YES);
    m_setter(m_radio == 0);
    endDialog(IDOK);
}

DialogMinidump::DialogMinidump()
    : WizardDialog(IDD_DIALOG_MINIDUMP, Texts{ IDC_STATIC_MINIDUMP_TEXT, IDC_STATIC_MINIDUMP_QUESTION, 52, 53, 54, 55 }, ClientRegistry::getSendCrashLogs,
                   ClientRegistry::setSendCrashLogs)
{
}

DialogStationId::DialogStationId()
    : WizardDialog(IDD_DIALOG_STATIONID, Texts{ IDC_STATIC_STATIONID_TEXT, IDC_STATIC_STATIONID_QUESTION, 56, 57, 58, 59 }, getIncludeStationId, setIncludeStationId)
{
}

DialogHardwareInformation::DialogHardwareInformation()
    : WizardDialog(IDD_DIALOG_HARDWAREINFORMATION, Texts{ IDC_STATIC_HARDWARE_TEXT, IDC_STATIC_HARDWARE_QUESTION, 81, 82, 83, 84 },
                   ClientRegistry::getSendHardwareInformation, ClientRegistry::setSendHardwareInformation)
{
}

DialogContact::DialogContact()
    : WizardDialog(IDD_DIALOG_CONTACT, Texts{ IDC_STATIC_CONTACT_TEXT, IDC_STATIC_CONTACT_QUESTION, 85, 86, 87, 88 }, getAllowCustomerContact,
                   setAllowCustomerContact)
{
}

DialogFinish::DialogFinish() : SetupDialog(IDD_DIALOG_FINISH)
{
}

BOOL DialogFinish::onInitDialog()
{
    setText(IDC_STATIC_FINISH_TEXT, SetupStrings::load(61));
    setText(IDC_BUTTON_NEXT, SetupStrings::load(IDS_FINISH));
    return TRUE;
}

bool DialogFinish::onCommand(WORD id, WORD code, HWND control)
{
    if (id == IDC_BUTTON_NEXT && code == BN_CLICKED)
    {
        onOK();   // the virtual OnOK
        return true;
    }
    return SetupDialog::onCommand(id, code, control);
}

void runCrashLogWizard()
{
    const bool sendCrashLogs = ClientRegistry::getSendCrashLogs();
    const bool includeStationId = Options::getIncludeStationId();
    const bool sendHardwareInformation = ClientRegistry::getSendHardwareInformation();
    const bool allowCustomerContact = Options::getAllowCustomerContact();
    const HWND owner = nullptr;   // the original constructs every page with a NULL parent

    DialogMinidump minidump;
    bool cancelled = minidump.doModal(owner) == IDCANCEL;
    if (!cancelled)
    {
        if (ClientRegistry::getSendCrashLogs())
        {
            DialogStationId stationId;
            cancelled = stationId.doModal(owner) == IDCANCEL;
            if (!cancelled)
            {
                if (!Options::getIncludeStationId())
                {
                    ClientRegistry::setSendHardwareInformation(false);
                    Options::setAllowCustomerContact(false);
                }
                else
                {
                    DialogHardwareInformation hardware;
                    cancelled = hardware.doModal(owner) == IDCANCEL;
                    if (!cancelled)
                    {
                        DialogContact contact;
                        cancelled = contact.doModal(owner) == IDCANCEL;
                    }
                }
                if (!cancelled)
                {
                    DialogFinish finish;
                    finish.doModal(owner);
                }
            }
        }
        else
        {
            Options::setIncludeStationId(false);
            ClientRegistry::setSendHardwareInformation(false);
            Options::setAllowCustomerContact(false);
        }
    }
    if (cancelled)
    {
        ClientRegistry::setSendCrashLogs(sendCrashLogs);
        Options::setIncludeStationId(includeStationId);
        ClientRegistry::setSendHardwareInformation(sendHardwareInformation);
        Options::setAllowCustomerContact(allowCustomerContact);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// MessageBox2

MessageBox2::MessageBox2(const std::wstring &message) : SetupDialog(IDD_MESSAGEBOX2), m_message(message), m_okText(L"Okay"), m_cancelText(L"Cancel")
{
}

void MessageBox2::setOkText(const std::wstring &text)
{
    m_okText = text;
}

void MessageBox2::setCancelText(const std::wstring &text)
{
    m_cancelText = text;
}

void MessageBox2::setWebPage(const std::wstring &buttonText, const std::wstring &url)
{
    m_webText = buttonText;
    m_url = url;
}

void MessageBox2::setDoNotShowAgain(const std::wstring &checkText, const std::wstring &valueName)
{
    m_checkText = checkText;
    m_valueName = valueName;
}

INT_PTR MessageBox2::doModal(HWND parent)
{
    if (!m_valueName.empty())
    {
        HKEY key = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, ClientRegistry::getMessageBoxKeyName(), 0, 0x2001f, &key) != ERROR_SUCCESS)
            key = nullptr;
        DWORD value = 0;
        DWORD type = 0;
        DWORD size = sizeof(value);
        const bool found = key && RegQueryValueExW(key, m_valueName.c_str(), nullptr, &type, reinterpret_cast<BYTE *>(&value), &size) == ERROR_SUCCESS && type == REG_DWORD;
        if (key)
            RegCloseKey(key);
        if (found)
            return IDOK;
    }
    return SetupDialog::doModal(parent);
}

BOOL MessageBox2::onInitDialog()
{
    setText(IDC_STATIC_MESSAGE, m_message);   // DoDataExchange
    struct
    {
        int id;
        const std::wstring *text;
    } buttons[] = { { IDOK, &m_okText }, { IDCANCEL, &m_cancelText }, { IDC_BUTTON_WEBPAGE, &m_webText }, { IDC_CHECK_DONT_ASK, &m_checkText } };
    for (const auto &button : buttons)
    {
        if (button.text->empty())
            SetWindowPos(item(button.id), nullptr, 0, 0, 0, 0, SWP_HIDEWINDOW);
        else
            setText(button.id, *button.text);
    }
    return TRUE;
}

bool MessageBox2::onCommand(WORD id, WORD code, HWND control)
{
    if (id == IDC_BUTTON_WEBPAGE && code == BN_CLICKED)
    {
        onWebPage();
        return true;
    }
    return SetupDialog::onCommand(id, code, control);
}

void MessageBox2::onOK()
{
    const bool doNotShowAgain = isChecked(IDC_CHECK_DONT_ASK);
    endDialog(IDOK);
    if (!m_valueName.empty() && doNotShowAgain)
    {
        HKEY key = nullptr;
        DWORD disposition = 0;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, ClientRegistry::getMessageBoxKeyName(), 0, nullptr, 0, 0x2001f, nullptr, &key, &disposition) == ERROR_SUCCESS)
        {
            const DWORD one = 1;
            RegSetValueExW(key, m_valueName.c_str(), 0, REG_DWORD, reinterpret_cast<const BYTE *>(&one), sizeof(one));
            RegCloseKey(key);
        }
    }
}

void MessageBox2::onWebPage()
{
    if (!m_url.empty())
        ShellExecuteW(nullptr, L"open", m_url.c_str(), L"", L"c:\\", SW_SHOWNORMAL);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// DialogProgress

DialogProgress::DialogProgress()
    : SetupDialog(IDD_DIALOG_PROGRESS), m_captionId(0x421), m_lower(0), m_upper(100), m_step(10), m_cancelled(false), m_parentDisabled(false), m_parent(nullptr)
{
}

DialogProgress::~DialogProgress()
{
    if (m_hwnd)
    {
        reEnableParent();
        destroy();
    }
}

void DialogProgress::reEnableParent()
{
    if (m_parentDisabled && m_parent)
        EnableWindow(m_parent, TRUE);
    m_parentDisabled = false;
}

bool DialogProgress::create(HWND parent)
{
    m_parent = parent;   // CWnd::GetSafeOwner(NULL): the main window when there is one
    if (m_parent && IsWindowEnabled(m_parent))
    {
        EnableWindow(m_parent, FALSE);
        m_parentDisabled = true;
    }
    const bool created = createModeless(parent);
    if (!created)
        reEnableParent();
    else
        ShowWindow(m_hwnd, SW_SHOW);
    return created;
}

// DoDataExchange binds IDC_PROGRESS and IDCANCEL
BOOL DialogProgress::onInitDialog()
{
    SetWindowTextW(m_hwnd, SetupStrings::load(static_cast<unsigned>(m_captionId)).c_str());
    setText(IDCANCEL, SetupStrings::load(71));
    SendDlgItemMessageW(m_hwnd, IDC_PROGRESS, PBM_SETRANGE, 0, MAKELPARAM(m_lower, m_upper));
    SendDlgItemMessageW(m_hwnd, IDC_PROGRESS, PBM_SETSTEP, static_cast<WPARAM>(m_step), 0);
    SendDlgItemMessageW(m_hwnd, IDC_PROGRESS, PBM_SETPOS, static_cast<WPARAM>(m_lower), 0);
    return TRUE;
}

void DialogProgress::onCancel()
{
    m_cancelled = true;
}

void DialogProgress::setRange(int lower, int upper)
{
    m_lower = lower;
    m_upper = upper;
    SendDlgItemMessageW(m_hwnd, IDC_PROGRESS, PBM_SETRANGE, 0, MAKELPARAM(lower, upper));
}

void DialogProgress::setStep(int step)
{
    m_step = step;
    SendDlgItemMessageW(m_hwnd, IDC_PROGRESS, PBM_SETSTEP, static_cast<WPARAM>(step), 0);
}

void DialogProgress::pumpMessages()
{
    MSG message;
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
    {
        if (!m_hwnd || !IsDialogMessageW(m_hwnd, &message))
        {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
}

void DialogProgress::updatePercent(int position)
{
    const int range = m_upper - m_lower;
    int percent = range != 0 ? (position - m_lower) * 100 / range : 0;
    if (percent != 100)
        percent %= 100;
    const std::wstring text = SetupText::format(L"%d%c", percent, L'%');
    wchar_t current[64];
    GetDlgItemTextW(m_hwnd, IDC_STATIC_PERCENT, current, 64);
    if (text != current)
        SetDlgItemTextW(m_hwnd, IDC_STATIC_PERCENT, text.c_str());
}

int DialogProgress::setPos(int position)
{
    pumpMessages();
    const int previous = static_cast<int>(SendDlgItemMessageW(m_hwnd, IDC_PROGRESS, PBM_SETPOS, static_cast<WPARAM>(position), 0));
    updatePercent(position);
    return previous;
}

int DialogProgress::stepIt()
{
    pumpMessages();
    const int previous = static_cast<int>(SendDlgItemMessageW(m_hwnd, IDC_PROGRESS, PBM_STEPIT, 0, 0));
    updatePercent(previous + m_step);
    return previous;
}

void DialogProgress::setStatus(const std::wstring &text)
{
    setText(IDC_STATIC_PROGRESS_TEXT, text);
}

bool DialogProgress::checkCancelButton()
{
    pumpMessages();
    const bool cancelled = m_cancelled;
    m_cancelled = false;
    return cancelled;
}

void DialogProgress::beginProgress(int count)
{
    create(SetupUi::getMainWindow());
    setRange(0, count);
    setStep(1);
    setPos(0);
}

void DialogProgress::setProgressText(const std::wstring &text)
{
    setStatus(text);
}

bool DialogProgress::stepAndCheckCancel()
{
    stepIt();
    return checkCancelButton();
}

void DialogProgress::endProgress()
{
    reEnableParent();
    destroy();
}

void DialogProgress::showCrashMessage(const std::wstring &text)
{
    SetupUi::messageBox(text, MB_ICONINFORMATION);
}
